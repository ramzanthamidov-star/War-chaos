// War Chaos Launcher — front door: epic CC0 background music, auto-updater,
// and the PLAY button that spawns the game client beside itself.
//
// The launcher is deliberately free of any game simulation / rendering /
// physics code — it only downloads, extracts and launches the client.
// Music and updater are portable; process launch is guarded per platform.
#include <version.h>  // CMake-generated — see src/shared/version.h.in
#include <raylib.h>
#include <raymath.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#if !defined(_WIN32)
    #include <unistd.h>
    #include <fcntl.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <sys/stat.h>
    #include <spawn.h>
    #if defined(__APPLE__)
        #include <mach-o/dyld.h>
    #endif
#endif
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <system_error>
#include <thread>
#include <atomic>
#include <chrono>

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #define NOUSER
    #define NOGDI
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <process.h>
    #include <io.h>
    #include <fcntl.h>
#endif

#if defined(_WIN32)
static int RunHiddenWindows(const std::string& cmd, std::string* capture);
#endif
static int RunQuiet(const std::string& cmd);

struct Ember
{
    float x, y, speed, wobble, size, life, maxLife;
    unsigned char heat;
};

struct Mote { float x, y, r, drift, phase; };

// Directory containing the running launcher executable.
static std::string BinDir()
{
#if defined(_WIN32)
    char path[4096];
    DWORD n = GetModuleFileNameA(nullptr, path, static_cast<DWORD>(sizeof(path)));
    if (n == 0 || n == sizeof(path)) return ".";
    path[n] = '\0';
    std::string full = path;
    size_t slash = full.find_last_of("\\/");
    return slash == std::string::npos ? std::string(".") : full.substr(0, slash);
#else
    char path[4096];
    uint32_t size = static_cast<uint32_t>(sizeof(path));
    if (_NSGetExecutablePath(path, &size) != 0) return ".";
    std::string full = path;
    size_t slash = full.find_last_of('/');
    return slash == std::string::npos ? std::string(".") : full.substr(0, slash);
#endif
}

#if defined(__APPLE__)
// The executable lives at War Chaos Launcher.app/Contents/MacOS; the install
// operation must move the bundle two levels above that, not a nonexistent
// ".app" inside MacOS. Canonicalize so AppTranslocation (quarantined downloads)
// and symlink cases resolve to the real on-disk location.
static std::string MacAppBundlePath(const std::string& executableDir)
{
    std::error_code ec;
    std::filesystem::path bundle = std::filesystem::weakly_canonical(
        std::filesystem::path(executableDir).parent_path().parent_path(), ec);
    if (ec) bundle = std::filesystem::path(executableDir).parent_path().parent_path();
    if (bundle.extension() == ".app") return bundle.string();
    return "";
}
#endif

#if defined(_WIN32)
// Windows has no shared /Applications folder. Use the standard per-user
// Programs location instead: it does not need administrator rights and is
// where Microsoft Store style per-user apps conventionally live.
static std::string WindowsInstallDir()
{
    const char* localAppData = std::getenv("LOCALAPPDATA");
    if (!localAppData || !*localAppData) return "";
    return std::string(localAppData) + "\\Programs\\War Chaos";
}

static std::string NormalizeWindowsPath(std::string path)
{
    std::replace(path.begin(), path.end(), '/', '\\');
    std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    while (path.size() > 1 && path.back() == '\\') path.pop_back();
    return path;
}

static bool SameWindowsPath(const std::string& a, const std::string& b)
{
    return NormalizeWindowsPath(a) == NormalizeWindowsPath(b);
}

// Copy only the launcher/client payload. Windows users often extract zip
// files directly into Downloads, so recursively copying the whole executable
// directory could copy unrelated personal files into Programs.
static bool CopyInstallTree(const std::string& sourceDir, const std::string& destDir, std::string& error)
{
    namespace fs = std::filesystem;
    fs::path sourceRoot(sourceDir);
    fs::path destRoot(destDir);
    std::error_code ec;
    fs::create_directories(destRoot, ec);
    if (ec)
    {
        error = "Could not create the Programs folder.";
        return false;
    }

    auto pathExists = [](const fs::path& path)
    {
        std::error_code existsEc;
        return fs::exists(path, existsEc);
    };
    auto copyOne = [&](const fs::path& source, const fs::path& target)
    {
        std::error_code copyEc;
        fs::create_directories(target.parent_path(), copyEc);
        if (copyEc) return false;
        // Copy through a temporary sibling and rename over the target. A direct
        // overwrite_existing truncates the file in place — the inode survives,
        // and on macOS the kernel then refuses to exec the updated binary
        // (instant SIGKILL) because the vnode still carries the old content's
        // validation state. The rename gives the target path a fresh inode.
        fs::path temp = target;
        temp += ".tmp-copy";
        fs::remove(temp, copyEc);
        copyEc.clear();
        if (!fs::copy_file(source, temp, fs::copy_options::overwrite_existing, copyEc) || copyEc)
            return false;
        fs::remove(target, copyEc);
        copyEc.clear();
        fs::rename(temp, target, copyEc);
        if (copyEc)
        {
            fs::remove(temp);
            return false;
        }
        return true;
    };

    const char* payloadFiles[] = {
        "WarChaosLauncher.exe", "WarChaos.exe", "raylib.dll", "libwinpthread-1.dll",
        ".launcher-version", ".war-chaos-save"
    };
    for (const char* name : payloadFiles)
    {
        fs::path source = sourceRoot / name;
        if (pathExists(source) && !copyOne(source, destRoot / name))
        {
            error = "Could not copy every launcher file. Close any running copy, then try again.";
            return false;
        }
    }

    const char* payloadDirs[] = {"audio", "assets"};
    for (const char* name : payloadDirs)
    {
        fs::path source = sourceRoot / name;
        if (!pathExists(source)) continue;
        fs::recursive_directory_iterator it(source, ec);
        fs::recursive_directory_iterator end;
        if (ec)
        {
            error = "Could not read the downloaded game files.";
            return false;
        }
        for (; it != end; it.increment(ec))
        {
            if (ec) break;
            fs::path relative = it->path().lexically_relative(source);
            fs::path target = destRoot / name / relative;
            std::error_code typeEc;
            if (it->is_directory(typeEc))
            {
                fs::create_directories(target, typeEc);
            }
            else if (it->is_regular_file(typeEc) && !copyOne(it->path(), target))
            {
                typeEc = std::make_error_code(std::errc::permission_denied);
            }
            if (typeEc)
            {
                error = "Could not copy every game file. Close any running copy, then try again.";
                return false;
            }
        }
        if (ec)
        {
            error = "Could not scan the downloaded game files.";
            return false;
        }
    }
    return true;
}

// Put the copied launcher in the Start Menu as well. The Programs directory
// is the real install location; the shortcut is what makes it discoverable
// like a normally installed Windows app. Failure is non-fatal because the
// copied app itself is already usable.
static void CreateWindowsStartMenuShortcut(const std::string& exePath, const std::string& workingDir)
{
    const char* roamingAppData = std::getenv("APPDATA");
    if (!roamingAppData || !*roamingAppData) return;
    namespace fs = std::filesystem;
    fs::path shortcutDir = fs::path(roamingAppData) / "Microsoft" / "Windows" / "Start Menu" / "Programs";
    std::error_code ec;
    fs::create_directories(shortcutDir, ec);
    if (ec) return;
    std::string shortcutPath = (shortcutDir / "War Chaos.lnk").string();

    auto psQuote = [](const std::string& value)
    {
        std::string quoted = "'";
        for (char c : value)
        {
            if (c == '\'') quoted += "''";
            else quoted += c;
        }
        quoted += "'";
        return quoted;
    };
    std::string script = "$ws=New-Object -ComObject WScript.Shell;"
        "$sc=$ws.CreateShortcut(" + psQuote(shortcutPath) + ");"
        "$sc.TargetPath=" + psQuote(exePath) + ";"
        "$sc.WorkingDirectory=" + psQuote(workingDir) + ";"
        "$sc.IconLocation=" + psQuote(exePath + ",0") + ";"
        "$sc.Save()";
    std::string cmd = "powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + script + "\"";
    RunQuiet(cmd);
}
#endif

// Run a shell command, capture stdout.
static std::string CurlCapture(const std::string& cmd)
{
    std::string out;
#if defined(_WIN32)
    RunHiddenWindows(cmd, &out);
    return out;
#else
    FILE* f = popen(cmd.c_str(), "r");
    if (!f) return out;
    char buf[1024];
    while (fgets(buf, sizeof(buf), f)) out += buf;
    pclose(f);
    return out;
#endif
}

// Quote one shell argument. Windows filenames cannot contain double quotes;
// POSIX paths are single-quoted with the standard '\'' escape.
static std::string ShellQuote(const std::string& value)
{
#if defined(_WIN32)
    return "\"" + value + "\"";
#else
    std::string quoted = "'";
    for (char c : value)
    {
        if (c == '\'') quoted += "'\\''";
        else quoted += c;
    }
    quoted += "'";
    return quoted;
#endif
}

#if defined(_WIN32)
// system()/_popen() route through cmd.exe, which pops a visible console
// window now that the launcher is a GUI-subsystem process. These wrappers
// use CreateProcess with CREATE_NO_WINDOW instead — curl/tar/powershell
// stay invisible to the user. Returns the child exit code, -1 on failure.
static int RunHiddenWindows(const std::string& cmd, std::string* capture)
{
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (capture)
    {
        if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return -1;
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    if (capture)
    {
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    }
    PROCESS_INFORMATION pi = {};
    std::string full = "cmd.exe /c " + cmd;
    std::vector<char> mutableCmd(full.begin(), full.end());
    mutableCmd.push_back('\0');
    BOOL ok = CreateProcessA(nullptr, mutableCmd.data(), nullptr, nullptr, capture ? TRUE : FALSE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok)
    {
        if (hRead) CloseHandle(hRead);
        if (hWrite) CloseHandle(hWrite);
        return -1;
    }
    if (hWrite) CloseHandle(hWrite);   // the pipe write end belongs to the child now
    if (capture && hRead)
    {
        char buf[2048];
        DWORD got = 0;
        while (ReadFile(hRead, buf, sizeof(buf), &got, nullptr) && got > 0)
            capture->append(buf, got);
        CloseHandle(hRead);
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(exitCode);
}
#endif

// Run a shell command with no visible window, waiting for completion.
// Same contract as system(): return 0 means success.
static int RunQuiet(const std::string& cmd)
{
#if defined(_WIN32)
    return RunHiddenWindows(cmd, nullptr);
#else
    return std::system(cmd.c_str());
#endif
}

// Update URLs come back over the network, so keep them to plain HTTPS URL
// characters before embedding them in shell commands.
static bool IsSafeHttpUrl(const std::string& url)
{
    if (url.rfind("https://", 0) != 0 || url.size() <= 8 || url.size() > 2048) return false;
    const std::string extra = "-._~:/?#[]@!%&=+,";
    for (unsigned char c : url)
    {
        if (!std::isalnum(c) && extra.find(static_cast<char>(c)) == std::string::npos) return false;
    }
    return true;
}

// Content-Length of a URL via curl HEAD (follows redirects). -1 if unknown.
static long long ContentLength(const std::string& url)
{
    std::string cmd = "curl -sIL " + ShellQuote(url);
#if defined(_WIN32)
    cmd += " 2>NUL";
#else
    cmd += " 2>/dev/null";
#endif
    std::string head = CurlCapture(cmd);
    long long length = -1;
    size_t at = 0;
    while (true)
    {
        size_t nl = head.find('\n', at);
        std::string line = (nl == std::string::npos) ? head.substr(at) : head.substr(at, nl - at);
        // case-insensitive "content-length:"
        std::string lower = line;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower.rfind("http/", 0) == 0) length = -1;
        size_t key = lower.find("content-length:");
        if (key != std::string::npos)
        {
            std::string val = line.substr(key + 15);
            // trim
            size_t s = val.find_first_not_of(" \t\r\n");
            size_t e = val.find_last_not_of(" \t\r\n");
            if (s != std::string::npos && e != std::string::npos)
                length = std::strtoll(val.substr(s, e - s + 1).c_str(), nullptr, 10);
        }
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    return length;
}

#if defined(_WIN32)
// Windows keeps loaded modules locked: a running game (or this launcher
// itself) holds WarChaos.exe and the shared DLLs open, and neither tar nor
// Expand-Archive can overwrite them — the extraction then "succeeds" with
// the payload silently stale. Renaming a locked file IS permitted though,
// so the incumbents move aside first and the fresh copies land cleanly.
// The .wcold leftovers sweep up on a later launcher start once unlocked.
static const char* kLockableModules[] = {"WarChaos.exe", "raylib.dll", "libwinpthread-1.dll"};

static void SweepStaleModuleCopies(const std::string& dest)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(fs::path(dest), ec))
    {
        std::string name = entry.path().filename().string();
        if (name.find(".wcold") != std::string::npos) fs::remove(entry.path(), ec);
    }
}

static bool MoveLockedModulesAside(const std::string& dest, std::vector<std::pair<std::string, std::string>>& moved)
{
    moved.clear();
    namespace fs = std::filesystem;
    std::string stamp = std::to_string(static_cast<long long>(std::time(nullptr)));
    for (const char* module : kLockableModules)
    {
        fs::path live = fs::path(dest) / module;
        std::error_code ec;
        if (!fs::exists(live, ec)) continue;
        fs::path aside = fs::path(dest) / (std::string(module) + ".wcold" + stamp);
        fs::rename(live, aside, ec);
        if (ec)
        {
            // Genuinely immovable — put back whatever already moved so the
            // install directory is never left without its modules.
            for (const auto& pair : moved)
            {
                std::error_code undoEc;
                fs::rename(pair.second, fs::path(dest) / pair.first, undoEc);
            }
            moved.clear();
            return false;
        }
        moved.emplace_back(module, aside.string());
    }
    return true;
}

static void RestoreLockedModules(const std::string& dest, const std::vector<std::pair<std::string, std::string>>& moved)
{
    namespace fs = std::filesystem;
    for (const auto& pair : moved)
    {
        std::error_code ec;
        fs::path live = fs::path(dest) / pair.first;
        fs::remove(live, ec);   // drop any partial extraction product
        fs::rename(pair.second, live, ec);
    }
}
#endif

// Extract a zip into dest using the system unzip.
static bool ExtractZip(const std::string& zip, const std::string& dest)
{
#if defined(_WIN32)
    std::vector<std::pair<std::string, std::string>> movedAside;
    bool modulesAside = MoveLockedModulesAside(dest, movedAside);
    auto extractionComplete = [&dest, &movedAside]() -> bool
    {
        // Success only counts when every module the zip was supposed to
        // refresh actually exists — otherwise put the incumbents back.
        namespace fs = std::filesystem;
        for (const auto& pair : movedAside)
        {
            std::error_code ec;
            if (!fs::exists(fs::path(dest) / pair.first, ec)) return false;
        }
        return true;
    };
    std::string tarCmd = "tar -xf " + ShellQuote(zip) + " -C " + ShellQuote(dest);
    if (modulesAside && RunQuiet(tarCmd) == 0 && extractionComplete()) return true;
    auto psQuote = [](const std::string& value)
    {
        std::string quoted = "'";
        for (char c : value)
        {
            if (c == '\'') quoted += "''";
            else quoted += c;
        }
        quoted += "'";
        return quoted;
    };
    std::string cmd = "powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"Expand-Archive -LiteralPath "
        + psQuote(zip) + " -DestinationPath " + psQuote(dest) + " -Force\"";
    if (modulesAside && RunQuiet(cmd) == 0 && extractionComplete()) return true;
    if (modulesAside) RestoreLockedModules(dest, movedAside);
    return false;
#else
    std::string cmd = "unzip -o -q " + ShellQuote(zip) + " -d " + ShellQuote(dest) + " 2>/dev/null";
    return system(cmd.c_str()) == 0;
#endif
}

static void RemoveFile(const std::string& path)
{
#if defined(_WIN32)
    DeleteFileA(path.c_str());
#else
    remove(path.c_str());
#endif
}

static bool FileExists(const std::string& path)
{
#if defined(_WIN32)
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st{};
    return stat(path.c_str(), &st) == 0;
#endif
}

// Small right-facing tank used by the drag installer. It is launcher UI art,
// not one of the game's 3D vehicle models.
static void DrawLauncherTankIcon(Rectangle bounds, bool firing)
{
    const float x = bounds.x;
    const float y = bounds.y;
    const float w = bounds.width;
    const float h = bounds.height;

    DrawRectangleRounded({x + w*0.13f, y + h*0.57f, w*0.65f, h*0.22f}, 0.45f, 8, {30, 34, 28, 255});
    DrawRectangleRoundedLines({x + w*0.13f, y + h*0.57f, w*0.65f, h*0.22f}, 0.45f, 8, {92, 98, 82, 255});
    for (int i = 0; i < 4; ++i)
    {
        float cx = x + w*(0.23f + i*0.14f);
        DrawCircle(static_cast<int>(cx), static_cast<int>(y + h*0.68f), w*0.045f, {82, 88, 74, 255});
    }

    DrawRectangleRounded({x + w*0.18f, y + h*0.45f, w*0.55f, h*0.18f}, 0.18f, 6, {78, 88, 52, 255});
    DrawRectangleRounded({x + w*0.30f, y + h*0.30f, w*0.28f, h*0.20f}, 0.22f, 6, {92, 102, 60, 255});
    DrawLineEx({x + w*0.55f, y + h*0.39f}, {x + w*0.91f, y + h*0.32f}, w*0.055f, {58, 62, 48, 255});
    DrawCircle(static_cast<int>(x + w*0.40f), static_cast<int>(y + h*0.32f), static_cast<int>(w*0.035f), {120, 128, 78, 255});

    if (firing)
    {
        Vector2 muzzle = {x + w*0.93f, y + h*0.32f};
        DrawTriangle({muzzle.x, muzzle.y - h*0.07f}, {muzzle.x, muzzle.y + h*0.07f},
                     {muzzle.x + w*0.16f, muzzle.y}, {255, 150, 32, 230});
        DrawTriangle({muzzle.x, muzzle.y - h*0.035f}, {muzzle.x, muzzle.y + h*0.035f},
                     {muzzle.x + w*0.09f, muzzle.y}, {255, 225, 110, 245});
    }
}

static std::string JsonString(const std::string& json, const std::string& key)
{
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos);          // opening quote of the value
    if (pos == std::string::npos) return "";
    size_t end = json.find('"', pos + 1); // closing quote
    if (end == std::string::npos) return "";
    return json.substr(pos + 1, end - pos - 1);
}

// Version embedded in this launcher binary, generated from the CMake project
// version so client and launcher can never drift apart again. version.json
// carries the latest available launcher version independently.
constexpr const char* kLauncherVersion = WC_VERSION_STRING;

static bool WriteTextFile(const std::string& path, const std::string& content)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file << content;
    return static_cast<bool>(file);
}

static unsigned long long CurrentProcessId()
{
#if defined(_WIN32)
    return static_cast<unsigned long long>(GetCurrentProcessId());
#else
    return static_cast<unsigned long long>(getpid());
#endif
}

// Numeric component comparison for simple versions such as 0.2.0. If the
// numeric components are identical, use lexical order as a deterministic
// tie-breaker for suffixes such as -hotfix.1.
static int CompareVersions(const std::string& a, const std::string& b)
{
    auto numbers = [](const std::string& version)
    {
        std::vector<unsigned long long> parts;
        unsigned long long value = 0;
        bool inNumber = false;
        for (char c : version)
        {
            if (c >= '0' && c <= '9')
            {
                value = value * 10 + static_cast<unsigned long long>(c - '0');
                inNumber = true;
            }
            else if (inNumber)
            {
                parts.push_back(value);
                value = 0;
                inNumber = false;
            }
        }
        if (inNumber) parts.push_back(value);
        return parts;
    };
    std::vector<unsigned long long> av = numbers(a);
    std::vector<unsigned long long> bv = numbers(b);
    size_t count = std::max(av.size(), bv.size());
    for (size_t i = 0; i < count; ++i)
    {
        unsigned long long x = i < av.size() ? av[i] : 0;
        unsigned long long y = i < bv.size() ? bv[i] : 0;
        if (x < y) return -1;
        if (x > y) return 1;
    }
    if (a == b) return 0;
    return a < b ? -1 : 1;
}

static bool IsNewerVersion(const std::string& remote, const std::string& current)
{
    return !remote.empty() && CompareVersions(remote, current) > 0;
}

#if defined(__APPLE__)
// Start a detached shell helper which waits for this process to exit, merges
// the newly extracted .app over the current bundle, relaunches it and removes
// its temporary files. ditto merges rather than deletes first, so the already
// installed game binary and assets survive a launcher-only update.
static bool SpawnLauncherSelfUpdate(const std::string& binDir, const std::string& stageDir,
                                    const std::string& zipPath, bool continueGameUpdate,
                                    std::string& error)
{
    namespace fs = std::filesystem;
    std::string bundlePath = MacAppBundlePath(binDir);
    if (bundlePath.empty())
    {
        error = "launcher is not inside a macOS app bundle";
        return false;
    }
    fs::path stagedApp = fs::path(stageDir) / "War Chaos Launcher.app";
    fs::path stagedExe = stagedApp / "Contents" / "MacOS" / "WarChaosLauncher";
    std::error_code ec;
    if (!fs::exists(stagedExe, ec))
    {
        error = "launcher update payload is incomplete";
        return false;
    }

    unsigned long long pid = CurrentProcessId();
    fs::path scriptPath = fs::temp_directory_path() / ("warchaos-launcher-selfupdate-" + std::to_string(pid) + ".sh");
    std::string script;
    script += "#!/bin/sh\n";
    script += "pid=" + std::to_string(pid) + "\n";
    script += "src=" + ShellQuote(stagedApp.string()) + "\n";
    script += "dest=" + ShellQuote(bundlePath) + "\n";
    script += "zip=" + ShellQuote(zipPath) + "\n";
    script += "stage=" + ShellQuote(stageDir) + "\n";
    script += "script=" + ShellQuote(scriptPath.string()) + "\n";
    script += "while kill -0 \"$pid\" 2>/dev/null; do sleep 0.1; done\n";
    script += "sleep 0.2\n";
    script += "rc=1\n";
    script += "if [ -d \"$src\" ] && [ -d \"$dest\" ]; then\n";
    script += "  /usr/bin/ditto \"$src\" \"$dest\" 2>/dev/null\n";
    script += "  rc=$?\n";
    script += "fi\n";
    script += "rm -f \"$zip\" 2>/dev/null\n";
    script += "if [ \"$rc\" -eq 0 ]; then\n";
    if (continueGameUpdate) script += "  /usr/bin/open \"$dest\" --args --update-game 2>/dev/null\n";
    else script += "  /usr/bin/open \"$dest\" 2>/dev/null\n";
    script += "else\n";
    // The merge does not delete the old bundle first, so relaunching the old
    // copy is better than leaving the user with no launcher if copying fails.
    script += "  /usr/bin/open \"$dest\" 2>/dev/null\n";
    script += "fi\n";
    script += "case \"$stage\" in /var/folders/*|/tmp/*|/private/tmp/*) rm -rf \"$stage\" ;; esac\n";
    script += "( sleep 1; rm -f \"$script\" ) >/dev/null 2>&1 &\n";

    if (!WriteTextFile(scriptPath.string(), script))
    {
        error = "could not write the launcher update helper";
        return false;
    }
    chmod(scriptPath.string().c_str(), 0755);
    std::string cmd = "sh " + ShellQuote(scriptPath.string()) + " >/dev/null 2>&1 &";
    if (std::system(cmd.c_str()) != 0)
    {
        error = "could not start the launcher update helper";
        return false;
    }
    return true;
}
#elif defined(_WIN32)
static std::string BatchPath(std::string path)
{
    std::replace(path.begin(), path.end(), '/', '\\');
    return path;
}

// Start a detached batch helper which waits for this process to exit, copies
// the extracted launcher files over the current installation, relaunches it
// and cleans the staging directory. The copy is additive, so WarChaos.exe and
// the game assets already present in the install directory are preserved.
static bool SpawnLauncherSelfUpdate(const std::string& binDir, const std::string& stageDir,
                                    const std::string& zipPath, bool continueGameUpdate,
                                    std::string& error)
{
    namespace fs = std::filesystem;
    fs::path stagedExe = fs::path(stageDir) / "WarChaosLauncher.exe";
    std::error_code ec;
    if (!fs::exists(stagedExe, ec))
    {
        error = "launcher update payload is incomplete";
        return false;
    }

    unsigned long long pid = CurrentProcessId();
    std::string targetDir = BatchPath(binDir);
    std::string targetExe = BatchPath((fs::path(binDir) / "WarChaosLauncher.exe").string());
    std::string sourceDir = BatchPath(stageDir);
    std::string zip = BatchPath(zipPath);
    fs::path scriptPath = fs::temp_directory_path() / ("warchaos-launcher-selfupdate-" + std::to_string(pid) + ".bat");
    std::string script;
    auto line = [&](const std::string& value) { script += value + "\r\n"; };

    line("@echo off");
    line("setlocal");
    line("set \"PID=" + std::to_string(pid) + "\"");
    line("set \"SRC=" + sourceDir + "\"");
    line("set \"TARGETDIR=" + targetDir + "\"");
    line("set \"TARGETEXE=" + targetExe + "\"");
    line("set \"ZIP=" + zip + "\"");
    line("powershell -NoProfile -NonInteractive -Command \"while (Get-Process -Id %PID% -ErrorAction SilentlyContinue) { Start-Sleep -Milliseconds 200 }\" >NUL 2>NUL");
    line("timeout /t 1 /nobreak >NUL 2>NUL");
    line("if not exist \"%SRC%\\WarChaosLauncher.exe\" goto failed");
    line("copy /Y \"%SRC%\\WarChaosLauncher.exe\" \"%TARGETEXE%\" >NUL 2>NUL");
    line("if errorlevel 1 goto failed");
    line("if exist \"%SRC%\\raylib.dll\" copy /Y \"%SRC%\\raylib.dll\" \"%TARGETDIR%\\raylib.dll\" >NUL 2>NUL");
    line("if exist \"%SRC%\\libwinpthread-1.dll\" copy /Y \"%SRC%\\libwinpthread-1.dll\" \"%TARGETDIR%\\libwinpthread-1.dll\" >NUL 2>NUL");
    line("if exist \"%SRC%\\audio\" xcopy \"%SRC%\\audio\" \"%TARGETDIR%\\audio\\\" /E /I /Y >NUL 2>NUL");
    line(std::string("start \"\" \"%TARGETEXE%\"") + (continueGameUpdate ? " --update-game" : ""));
    line("goto cleanup");
    line(":failed");
    line("if exist \"%TARGETEXE%\" start \"\" \"%TARGETEXE%\"");
    line(":cleanup");
    line("if exist \"%ZIP%\" del /f /q \"%ZIP%\" >NUL 2>NUL");
    line("if exist \"%SRC%\" rmdir /s /q \"%SRC%\" >NUL 2>NUL");
    line("(goto) 2>nul & del /f /q \"%~f0\"");

    if (!WriteTextFile(scriptPath.string(), script))
    {
        error = "could not write the launcher update helper";
        return false;
    }
    std::string cmd = "start \"\" /min cmd /c " + ShellQuote(BatchPath(scriptPath.string()));
    if (RunQuiet(cmd) != 0)
    {
        error = "could not start the launcher update helper";
        return false;
    }
    return true;
}
#else
static bool SpawnLauncherSelfUpdate(const std::string&, const std::string&, const std::string&, bool, std::string& error)
{
    error = "launcher self-update is not supported on this platform";
    return false;
}
#endif



// ============================ authentication ============================
// The launcher is the front door, so the account gate lives here rather
// than in gameplay: no valid device-bound session, no PLAY. Credentials
// go to the same Supabase backend the game client uses, and the session
// cookie is shared — the client picks it up and never asks again.

static const char* kLauncherSupabaseUrl = "https://dcllqzgkkgrqeixirwkg.supabase.co";
static const char* kLauncherSupabaseKey = "sb_publishable_Xr0o5pinXAQTOslpxlB2hA_hDXQpFIt";

static std::string LauncherHome()
{
#if defined(_WIN32)
    const char* home = getenv("USERPROFILE");
    if (!home) home = getenv("HOMEDRIVE");
    return home ? std::string(home) : std::string(".");
#else
    const char* home = getenv("HOME");
    return home ? std::string(home) : std::string(".");
#endif
}

// Same fingerprint recipe as the game client — the cookie must validate in both.
static std::string LauncherDeviceFingerprint()
{
    std::string raw;
#if defined(_WIN32)
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
    {
        char buf[256];
        DWORD size = sizeof(buf);
        if (RegQueryValueExA(key, "MachineGuid", nullptr, nullptr, reinterpret_cast<LPBYTE>(buf), &size) == ERROR_SUCCESS)
            raw = buf;
        RegCloseKey(key);
    }
#elif defined(__APPLE__)
    raw = CurlCapture("ioreg -rd1 -c IOPlatformExpertDevice 2>/dev/null | awk -F'\"' '/IOPlatformUUID/{print $4}'");
#else
    std::ifstream mid("/etc/machine-id");
    if (mid) mid >> raw;
#endif
    while (!raw.empty() && (raw.back() == '\n' || raw.back() == '\r' || raw.back() == ' ')) raw.pop_back();
    if (raw.empty()) raw = "home:" + LauncherHome();
    unsigned long long hash = 1469598103934665603ull;
    for (unsigned char c : raw) { hash ^= c; hash *= 1099511628211ull; }
    char out[24];
    snprintf(out, sizeof(out), "%016llx", hash);
    return out;
}

// Minimal JSON string-field extractor — enough for flat Supabase auth responses.
static std::string AuthJsonString(const std::string& body, const std::string& key)
{
    std::string needle = "\"" + key + "\"";
    size_t at = body.find(needle);
    if (at == std::string::npos) return "";
    at = body.find(':', at + needle.size());
    if (at == std::string::npos) return "";
    at = body.find('"', at + 1);
    if (at == std::string::npos) return "";
    size_t end = at + 1;
    while (end < body.size())
    {
        if (body[end] == '"' && body[end - 1] != '\\') break;
        ++end;
    }
    if (end >= body.size()) return "";
    return body.substr(at + 1, end - at - 1);
}

// Escape a string for embedding in a JSON document. Without this a password
// containing a quote or backslash corrupts the payload before it leaves the
// machine — the server then reports a JSON parse error for correct credentials.
static std::string JsonEscape(const std::string& value)
{
    std::string out;
    out.reserve(value.size() + 8);
    for (char c : value)
    {
        switch (c)
        {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20)
                {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                }
                else out += c;
        }
    }
    return out;
}

// POST JSON through a temporary file instead of embedding the body in the curl
// command line — the exact pattern the game client already uses. cmd.exe quote
// handling mangles inline JSON ("invalid JSON character" server errors on
// Windows for correct credentials); a --data-binary file payload skips shell
// quoting entirely and keeps passwords out of process listings.
static std::string LauncherAuthPost(const std::string& path, const std::string& jsonBody, const std::string& bearer = "")
{
    static std::atomic<unsigned long long> tempCounter{0};
    unsigned long long stamp = static_cast<unsigned long long>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    std::filesystem::path tempPath = std::filesystem::temp_directory_path()
        / ("warchaos-launcher-" + std::to_string(stamp) + "-" + std::to_string(tempCounter++) + ".json");
    {
        std::ofstream file(tempPath, std::ios::binary | std::ios::trunc);
        if (!file) return "";
        file << jsonBody;
    }

    std::string url = std::string(kLauncherSupabaseUrl) + path;
    std::string cmd = "curl -s --connect-timeout 6 --max-time 15 -X POST " + ShellQuote(url) +
        " -H \"apikey: " + kLauncherSupabaseKey + "\"" +
        " -H \"Content-Type: application/json\"";
    if (!bearer.empty()) cmd += " -H \"Authorization: Bearer " + bearer + "\"";
    cmd += " --data-binary @" + ShellQuote(tempPath.string());
#if defined(_WIN32)
    cmd += " 2>NUL";
#else
    cmd += " 2>/dev/null";
#endif
    std::string response = CurlCapture(cmd);
    std::error_code ec;
    std::filesystem::remove(tempPath, ec);
    return response;
}

static void LauncherWriteCookie(const std::string& refreshToken)
{
    std::ofstream file(LauncherHome() + "/.war-chaos-session", std::ios::trunc);
    if (file) file << "WC2 " << LauncherDeviceFingerprint() << "\n" << refreshToken << "\n";
}

// Returns the refresh token only when the cookie was minted on this device —
// a copied cookie from another machine is rejected, binding sessions to hardware.
static std::string LauncherReadCookie()
{
    std::ifstream file(LauncherHome() + "/.war-chaos-session");
    if (!file) return "";
    std::string first, token;
    std::getline(file, first);
    std::getline(file, token);
    if (first.rfind("WC2 ", 0) != 0) return "";
    if (first.substr(4) != LauncherDeviceFingerprint()) return "";
    while (!token.empty() && (token.back() == '\n' || token.back() == '\r' || token.back() == ' ')) token.pop_back();
    return token;
}

static void LauncherDeleteCookie()
{
    RemoveFile(LauncherHome() + "/.war-chaos-session");
}

// ===========================================================================
// Launcher internationalisation — same interception pattern as the game
// client: every DrawText/MeasureText below this point routes through the
// translation layer via macros, so the dictionary is the single point of
// growth. The UI font is embedded in the binary (Latin+Cyrillic subset of
// DejaVu Sans) because the launcher runs before any game files exist.
//
// The language choice persists in ~/.war-chaos-language next to the session
// cookie; the game client reads the same file, so the picker here controls
// both programs and a pilot never re-picks per binary.
// ===========================================================================
#include "embedded_font.h"

enum LauncherLang { LLANG_EN = 0, LLANG_RU = 1, LLANG_ES = 2, LLANG_COUNT = 3 };

static std::atomic<int> g_launcherLang{-1};  // -1 until first load

static std::string LauncherLanguagePath()
{
    return LauncherHome() + "/.war-chaos-language";
}

static int LauncherLangLoad()
{
    std::ifstream file(LauncherLanguagePath());
    int value = 0;
    if (file >> value) return (value >= 0 && value < LLANG_COUNT) ? value : 0;
    // No saved choice — follow the operating system's language so a Russian
    // Windows install opens in Russian on the very first run.
#if defined(_WIN32)
    LANGID ui = GetUserDefaultUILanguage();
    if ((ui & 0xFF) == LANG_RUSSIAN) return LLANG_RU;
    if ((ui & 0xFF) == LANG_SPANISH) return LLANG_ES;
#else
    const char* locale = getenv("LC_ALL");
    if (!locale || !*locale) locale = getenv("LC_MESSAGES");
    if (!locale || !*locale) locale = getenv("LANG");
    if (locale)
    {
        if (strncmp(locale, "ru", 2) == 0) return LLANG_RU;
        if (strncmp(locale, "es", 2) == 0) return LLANG_ES;
    }
#endif
    return 0;
}

static void LauncherLangSave(int lang)
{
    std::ofstream file(LauncherLanguagePath(), std::ios::trunc);
    if (file) file << lang << "\n";
}

static int LauncherLang()
{
    int current = g_launcherLang.load();
    if (current < 0)
    {
        current = LauncherLangLoad();
        g_launcherLang.store(current);
    }
    return current;
}

static void LauncherLangCycle()
{
    int next = (LauncherLang() + 1) % LLANG_COUNT;
    g_launcherLang.store(next);
    LauncherLangSave(next);
}

static const char* LauncherLangName(int lang)
{
    switch (lang)
    {
        case LLANG_RU: return "Русский";
        case LLANG_ES: return "Español";
        default: return "English";
    }
}

// Translation table: exact English string -> [ru, es]. Anything missing falls
// back to English — partial coverage degrades gracefully.
struct LauncherTrEntry { const char* en; const char* ru; const char* es; };
static const LauncherTrEntry kLauncherTr[] = {
    // ---- auth screens ----
    {"ENLIST — CREATE YOUR ACCOUNT", "ВСТУПИТЬ В РЯДЫ — СОЗДАТЬ АККАУНТ", "ALISTARSE — CREAR CUENTA"},
    {"WAR CHAOS — PILOT SIGN-IN", "WAR CHAOS — ВХОД ДЛЯ ПИЛОТОВ", "WAR CHAOS — ACCESO DE PILOTO"},
    {"one account for every machine in the hangar", "один аккаунт для всех машин в ангаре", "una cuenta para cada máquina del hangar"},
    {"your squadron is waiting, pilot", "ваша эскадрилья ждёт, пилот", "tu escuadrón te espera, piloto"},
    {"restoring your session…", "восстановление сессии…", "restaurando tu sesión…"},
    {"CALLSIGN", "ПОЗЫВНОЙ", "INDICATIVO"},
    {"EMAIL", "ЭЛ. ПОЧТА", "CORREO"},
    {"PASSWORD", "ПАРОЛЬ", "CONTRASEÑA"},
    {"CALLSIGN OR EMAIL", "ПОЗЫВНОЙ ИЛИ ПОЧТА", "INDICATIVO O CORREO"},
    {"CONTACTING HQ…", "СВЯЗЬ СО ШТАБОМ…", "CONTACTANDO BASE…"},
    {"CREATE ACCOUNT", "СОЗДАТЬ АККАУНТ", "CREAR CUENTA"},
    {"SIGN IN", "ВОЙТИ", "ENTRAR"},
    {"already enlisted?  sign in", "уже записаны?  войти", "¿ya alistado?  entra"},
    {"new pilot?  create an account", "новый пилот?  создать аккаунт", "¿piloto nuevo?  crea una cuenta"},
    {"forgot password?", "забыли пароль?", "¿olvidaste la contraseña?"},
    {"type your registration email in the first field, then click here", "введите почту регистрации в первое поле, затем нажмите сюда", "escribe tu correo de registro en el primer campo y pulsa aquí"},
    // ---- auth errors and notices ----
    {"enter your callsign/email and password", "введите позывной/почту и пароль", "introduce tu indicativo/correo y contraseña"},
    {"no response from server — check your connection", "нет ответа от сервера — проверьте соединение", "sin respuesta del servidor — revisa tu conexión"},
    {"login failed — wrong credentials?", "вход не удался — неверные данные?", "acceso fallido — ¿datos incorrectos?"},
    {"callsign required (max 24 chars)", "нужен позывной (макс. 24 символа)", "indicativo requerido (máx. 24 caracteres)"},
    {"callsign: letters, numbers, _ or - only", "позывной: только буквы, цифры, _ или -", "indicativo: solo letras, números, _ o -"},
    {"a valid email is required", "нужна действительная эл. почта", "se requiere un correo válido"},
    {"password needs at least 6 characters", "пароль должен быть не короче 6 символов", "la contraseña necesita al menos 6 caracteres"},
    {"account created — confirm the email, then sign in", "аккаунт создан — подтвердите почту и войдите", "cuenta creada — confirma el correo y entra"},
    {"registration failed — email already used?", "регистрация не удалась — почта уже занята?", "registro fallido — ¿correo ya usado?"},
    {"enter the email you registered with", "введите почту, с которой регистрировались", "introduce el correo con el que te registraste"},
    {"if that email is registered, a reset link is on its way", "если почта зарегистрирована, ссылка сброса уже в пути", "si ese correo está registrado, el enlace va en camino"},
    {"session expired — sign in again", "сессия истекла — войдите снова", "sesión expirada — entra de nuevo"},
    {"offline — sign in when connected", "нет сети — войдите при подключении", "sin conexión — entra cuando la tengas"},
    // ---- updater states ----
    {"checking for updates…", "проверка обновлений…", "buscando actualizaciones…"},
    {"contacting update server…", "связь с сервером обновлений…", "contactando servidor de actualizaciones…"},
    {"downloading launcher update…", "загрузка обновления лаунчера…", "descargando actualización del lanzador…"},
    {"downloading game client…", "загрузка игрового клиента…", "descargando cliente de juego…"},
    {"launcher and game updates available", "доступны обновления лаунчера и игры", "actualizaciones de lanzador y juego disponibles"},
    {"ready", "готово", "listo"},
    {"up to date", "обновлено", "al día"},
    {"Extracting files...", "Распаковка файлов...", "Extrayendo archivos..."},
    {"launcher update ready — restarting…", "обновление лаунчера готово — перезапуск…", "actualización lista — reiniciando…"},
    {"installing…", "установка…", "instalando…"},
    {"download failed", "загрузка не удалась", "descarga fallida"},
    {"extraction failed", "распаковка не удалась", "extracción fallida"},
    {"could not reach version server", "не удалось связаться с сервером версий", "no se pudo contactar el servidor de versiones"},
    {"update server returned an invalid client URL", "сервер обновлений вернул неверный URL клиента", "el servidor devolvió una URL de cliente inválida"},
    {"update server returned an invalid launcher URL", "сервер обновлений вернул неверный URL лаунчера", "el servidor devolvió una URL de lanzador inválida"},
    {"could not create launcher update staging folder", "не удалось создать папку обновления лаунчера", "no se pudo crear la carpeta de actualización"},
    {"could not write the launcher update helper", "не удалось записать помощник обновления", "no se pudo escribir el asistente de actualización"},
    {"could not start the launcher update helper", "не удалось запустить помощник обновления", "no se pudo iniciar el asistente de actualización"},
    {"launcher update payload is incomplete", "пакет обновления лаунчера неполон", "el paquete de actualización está incompleto"},
    {"launcher self-update is not supported on this platform", "самообновление лаунчера не поддерживается здесь", "la autoactualización no es compatible aquí"},
    {"launcher is not inside a macOS app bundle", "лаунчер не внутри app-бандла macOS", "el lanzador no está en un bundle de macOS"},
    {"Could not copy every game file. Close any running copy, then try again.", "Не удалось скопировать все файлы игры. Закройте запущенную копию и повторите.", "No se pudieron copiar todos los archivos. Cierra el juego e inténtalo de nuevo."},
    {"Could not copy every launcher file. Close any running copy, then try again.", "Не удалось скопировать все файлы лаунчера. Закройте запущенную копию и повторите.", "No se pudieron copiar los archivos del lanzador. Ciérralo e inténtalo de nuevo."},
    {"Could not create the Programs folder.", "Не удалось создать папку Programs.", "No se pudo crear la carpeta de programas."},
    {"Could not read the downloaded game files.", "Не удалось прочитать загруженные файлы игры.", "No se pudieron leer los archivos descargados."},
    {"Could not scan the downloaded game files.", "Не удалось проверить загруженные файлы игры.", "No se pudieron examinar los archivos descargados."},
    // ---- main UI ----
    {"UPDATE", "ОБНОВИТЬ", "ACTUALIZAR"},
    {"download and install the available update", "загрузить и установить доступное обновление", "descargar e instalar la actualización disponible"},
    {"Launcher update ready", "Обновление лаунчера готово", "Actualización del lanzador lista"},
    {"restarting into the updated launcher…", "перезапуск обновлённого лаунчера…", "reiniciando en el lanzador actualizado…"},
    {"check your connection and restart the launcher", "проверьте соединение и перезапустите лаунчер", "revisa tu conexión y reinicia el lanzador"},
    {"INSTALL WAR CHAOS", "УСТАНОВИТЬ WAR CHAOS", "INSTALAR WAR CHAOS"},
    {"DRAG ME", "ТЯНИ МЕНЯ", "ARRÁSTRAME"},
    {"APPLICATIONS", "ПРОГРАММЫ", "APLICACIONES"},
    {"APPS", "ПРИЛОЖЕНИЯ", "APPS"},
    {"folder", "папка", "carpeta"},
    {"Programs", "Программы", "Programas"},
    {"installs to your user Programs folder", "устанавливается в вашу папку Programs", "se instala en tu carpeta de programas"},
    {"or click PLAY to run from current location", "или нажмите ИГРАТЬ для запуска отсюда", "o pulsa JUGAR para ejecutar desde aquí"},
    {"MUTE (M)", "ТИШЕ (M)", "SILENCIO (M)"},
    {"UNMUTE (M)", "ЗВУК (M)", "SONIDO (M)"},
    {"music:  ↑↓ volume   M mute", "музыка:  ↑↓ громкость   M тише", "música:  ↑↓ volumen   M silencio"},
    {"P L A Y", "И Г Р А Т Ь", "J U G A R"},
    {"none", "нет", "ninguna"},
    // ---- server-generated auth errors (Supabase/gotrue) ----
    {"Invalid login credentials", "Неверный логин или пароль", "Credenciales de acceso inválidas"},
    {"Email not confirmed", "Почта не подтверждена", "Correo no confirmado"},
    {"User already registered", "Пользователь уже зарегистрирован", "Usuario ya registrado"},
    {"Password should be at least 6 characters", "Пароль должен быть не короче 6 символов", "La contraseña necesita al menos 6 caracteres"},
    {"Unable to validate email address: invalid format", "Неверный формат почты", "Formato de correo inválido"},
    {"Email rate limit exceeded", "Слишком много писем — подождите", "Límite de correos excedido"},
    // ---- composite/dynamic parts ----
    {"New Launcher v", "Новый лаунчер v", "Nuevo lanzador v"},
    {" available", " доступен", " disponible"},
    {"Update v", "Обновление v", "Actualización v"},
    {" ready", " готово", " lista"},
    {"Drag the firing tank into the red ", "Перетащите стреляющий танк в красную папку ", "Arrastra el tanque a la carpeta roja "},
    {" folder", "", ""},
    {"INSTALLED TO ", "УСТАНОВЛЕНО В ", "INSTALADO EN "},
    {"Launching from ", "Запуск из ", "Iniciando desde "},
    {"installs to ", "устанавливается в ", "se instala en "},
    {"downloading %s... %.0f%%", "загрузка %s... %.0f%%", "descargando %s... %.0f%%"},
    {"update failed: %s", "обновление не удалось: %s", "actualización fallida: %s"},
    {"installed v%s    latest v%s    %s", "установлена v%s    последняя v%s    %s", "instalada v%s    última v%s    %s"},
    // ---- footer and main screen ----
    {"War Chaos Launcher", "Лаунчер War Chaos", "Lanzador de War Chaos"},
    {"War Chaos Launcher  —  click PLAY  or press ENTER", "Лаунчер War Chaos  —  нажмите ИГРАТЬ или ENTER", "Lanzador de War Chaos  —  pulsa JUGAR o ENTER"},
    {"War Chaos Launcher  —  click UPDATE  or press ENTER", "Лаунчер War Chaos  —  нажмите ОБНОВИТЬ или ENTER", "Lanzador de War Chaos  —  pulsa ACTUALIZAR o ENTER"},
    {"STEEL  ACROSS  NORMANDY", "СТАЛЬ  НАД  НОРМАНДИЕЙ", "ACERO  SOBRE  NORMANDÍA"},
    {"VOL %d%%", "ГРОМК. %d%%", "VOL %d%%"},
};

static const char* LauncherTranslate(const char* english)
{
    int lang = LauncherLang();
    if (lang == LLANG_EN || !english) return english;
    for (const LauncherTrEntry& entry : kLauncherTr)
    {
        if (strcmp(entry.en, english) == 0)
            return lang == LLANG_RU ? entry.ru : entry.es;
    }
    return english;
}

// TL() for dynamic/concatenated strings — call sites pass the English literal
// and translation happens inline before composition.
static inline const char* TL(const char* english) { return LauncherTranslate(english); }

// Embedded UI font, loaded once. LoadFontFromMemory keeps the launcher free of
// asset files — critical on first run before the game download exists.
static Font g_launcherFont = {};
static bool g_launcherFontTried = false;

static Font LauncherUiFont()
{
    if (!g_launcherFontTried)
    {
        g_launcherFontTried = true;
        std::vector<int> codepoints;
        for (int c = 32; c <= 126; ++c) codepoints.push_back(c);
        for (int c = 160; c <= 255; ++c) codepoints.push_back(c);
        for (int c = 0x0100; c <= 0x017F; ++c) codepoints.push_back(c);
        for (int c = 0x0400; c <= 0x04FF; ++c) codepoints.push_back(c);
        int extras[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x2022, 0x00AB, 0x00BB, 0x2192, 0x2191, 0x2193};
        for (int c : extras) codepoints.push_back(c);
        Font font = LoadFontFromMemory(".ttf", kEmbeddedUiFont, static_cast<int>(kEmbeddedUiFontSize),
                                       32, codepoints.data(), static_cast<int>(codepoints.size()));
        if (font.texture.id != 0)
        {
            SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
            g_launcherFont = font;
        }
    }
    return g_launcherFont;
}

static void LauncherDrawTextImpl(const char* text, int posX, int posY, int fontSize, Color color)
{
    const char* drawn = LauncherTranslate(text);
    Font font = LauncherUiFont();
    if (font.texture.id != 0)
    {
        float scale = static_cast<float>(fontSize) / 32.0f;
        DrawTextEx(font, drawn, {static_cast<float>(posX), static_cast<float>(posY)}, 32.0f * scale, 1.0f, color);
    }
    else
    {
        (DrawText)(drawn, posX, posY, fontSize, color);
    }
}

static int LauncherMeasureTextImpl(const char* text, int fontSize)
{
    const char* measured = LauncherTranslate(text);
    Font font = LauncherUiFont();
    if (font.texture.id != 0)
    {
        float scale = static_cast<float>(fontSize) / 32.0f;
        Vector2 size = MeasureTextEx(font, measured, 32.0f * scale, 1.0f);
        return static_cast<int>(size.x + 0.5f);
    }
    return (MeasureText)(measured, fontSize);
}

// Interception macros — every DrawText/MeasureText below this point in the
// file routes through the translation layer. Real raylib calls inside the
// implementation above are shielded by the parentheses.
#define DrawText LauncherDrawTextImpl
#define MeasureText LauncherMeasureTextImpl

// Language picker chip — drawn in the top-right corner of every screen.
// Returns true when clicked (caller does nothing special; the cycle already
// happened and persistence is written).
static bool LauncherLangPicker(int w)
{
    const char* label = LauncherLangName(LauncherLang());
    int fontSize = 14;
    int lw = MeasureText(label, fontSize) + 24;
    Rectangle rect = {static_cast<float>(w - lw - 14), 12.0f, static_cast<float>(lw), 28.0f};
    bool hover = CheckCollisionPointRec(GetMousePosition(), rect);
    DrawRectangleRounded(rect, 0.25f, 6, hover ? Color{52, 60, 72, 230} : Color{26, 30, 38, 200});
    DrawRectangleRoundedLines(rect, 0.25f, 6, hover ? Color{150, 170, 190, 230} : Color{90, 100, 112, 180});
    DrawText(label, static_cast<int>(rect.x) + 12, static_cast<int>(rect.y) + 7, fontSize, {226, 220, 205, 255});
    if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        LauncherLangCycle();
        return true;
    }
    return false;
}

// Blocking auth workers — always run on a background thread.
struct LauncherAuthResult
{
    std::atomic<bool> done{false};
    std::atomic<bool> ok{false};
    std::string error;
    std::string refreshToken;
    std::string callsign;
};

static void LauncherAuthLogin(const std::string& identity, const std::string& password, LauncherAuthResult* out)
{
    if (identity.empty() || password.empty()) { out->error = "enter your callsign/email and password"; out->done = true; return; }
    // Legacy accounts derive their mailbox from the callsign exactly the way
    // the game client does — lowercased, @warchaos.com. A mismatch here means
    // correct credentials are rejected, so keep the derivation identical.
    std::string email;
    for (char c : identity) email += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (identity.find('@') == std::string::npos) email += "@warchaos.com";
    std::string body = "{\"email\":\"" + JsonEscape(email) + "\",\"password\":\"" + JsonEscape(password) + "\"}";
    std::string resp = LauncherAuthPost("/auth/v1/token?grant_type=password", body);
    if (resp.empty()) { out->error = "no response from server — check your connection"; out->done = true; return; }
    std::string refresh = AuthJsonString(resp, "refresh_token");
    if (refresh.empty())
    {
        std::string msg = AuthJsonString(resp, "error_description");
        if (msg.empty()) msg = AuthJsonString(resp, "msg");
        out->error = msg.empty() ? "login failed — wrong credentials?" : msg;
        out->done = true;
        return;
    }
    out->refreshToken = refresh;
    // Best-effort callsign recovery for the greeting line.
    std::string access = AuthJsonString(resp, "access_token");
    if (!access.empty())
    {
        std::string user = CurlCapture("curl -s --connect-timeout 6 --max-time 15 " + ShellQuote(std::string(kLauncherSupabaseUrl) + "/auth/v1/user") +
            " -H \"apikey: " + kLauncherSupabaseKey + "\" -H \"Authorization: Bearer " + access + "\""
#if defined(_WIN32)
            + " 2>NUL"
#else
            + " 2>/dev/null"
#endif
        );
        std::string cs = AuthJsonString(user, "callsign");
        if (cs.empty()) cs = identity;
        out->callsign = cs;
    }
    out->ok = true;
    out->done = true;
}

static void LauncherAuthSignup(const std::string& callsign, const std::string& email, const std::string& password, LauncherAuthResult* out)
{
    if (callsign.empty() || callsign.size() > 24) { out->error = "callsign required (max 24 chars)"; out->done = true; return; }
    for (char c : callsign)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') { out->error = "callsign: letters, numbers, _ or - only"; out->done = true; return; }
    if (email.find('@') == std::string::npos || email.size() < 5) { out->error = "a valid email is required"; out->done = true; return; }
    if (password.size() < 6) { out->error = "password needs at least 6 characters"; out->done = true; return; }
    std::string body = "{\"email\":\"" + JsonEscape(email) + "\",\"password\":\"" + JsonEscape(password) +
        "\",\"data\":{\"callsign\":\"" + JsonEscape(callsign) + "\"}}";
    std::string resp = LauncherAuthPost("/auth/v1/signup", body);
    if (resp.empty()) { out->error = "no response from server — check your connection"; out->done = true; return; }
    std::string refresh = AuthJsonString(resp, "refresh_token");
    if (refresh.empty())
    {
        // Supabase with confirm-email enabled returns no session — tell the pilot clearly.
        std::string msg = AuthJsonString(resp, "error_description");
        if (msg.empty()) msg = AuthJsonString(resp, "msg");
        if (msg.empty() && resp.find("\"user\"") != std::string::npos)
            msg = "account created — confirm the email, then sign in";
        out->error = msg.empty() ? "registration failed — email already used?" : msg;
        out->done = true;
        return;
    }
    out->refreshToken = refresh;
    out->callsign = callsign;
    out->ok = true;
    out->done = true;
}

// Sends Supabase's password-reset email. Only real-mailbox accounts can use
// this — legacy callsign-derived @warchaos.com addresses receive nothing.
static void LauncherAuthRecover(const std::string& email, LauncherAuthResult* out)
{
    if (email.find('@') == std::string::npos)
    {
        out->error = "enter the email you registered with";
        out->done = true;
        return;
    }
    std::string body = "{\"email\":\"" + JsonEscape(email) + "\"}";
    std::string resp = LauncherAuthPost("/auth/v1/recover", body);
    // Supabase answers {} whether or not the address exists — treat a clean
    // response as success and never leak which emails are registered.
    out->ok = true;
    out->error = "if that email is registered, a reset link is on its way";
    out->done = true;
}

static void LauncherAuthRefresh(const std::string& token, LauncherAuthResult* out)
{
    std::string body = "{\"refresh_token\":\"" + token + "\"}";
    std::string resp = LauncherAuthPost("/auth/v1/token?grant_type=refresh_token", body);
    if (resp.empty()) { out->error = "offline — sign in when connected"; out->done = true; return; }
    std::string refresh = AuthJsonString(resp, "refresh_token");
    if (refresh.empty()) { out->error = "session expired — sign in again"; out->done = true; return; }
    out->refreshToken = refresh;
    std::string access = AuthJsonString(resp, "access_token");
    if (!access.empty())
    {
        std::string user = CurlCapture("curl -s --connect-timeout 6 --max-time 15 " + ShellQuote(std::string(kLauncherSupabaseUrl) + "/auth/v1/user") +
            " -H \"apikey: " + kLauncherSupabaseKey + "\" -H \"Authorization: Bearer " + access + "\""
#if defined(_WIN32)
            + " 2>NUL"
#else
            + " 2>/dev/null"
#endif
        );
        out->callsign = AuthJsonString(user, "callsign");
    }
    out->ok = true;
    out->done = true;
}

int main(int argc, char** argv)
{
    bool continueGameUpdate = false;
    bool selfTest = false;
    std::string screenshotPath;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--update-game") continueGameUpdate = true;
        if (std::string(argv[i]) == "--self-test") selfTest = true;
        if (std::string(argv[i]).rfind("--screenshot=", 0) == 0) { selfTest = true; screenshotPath = std::string(argv[i]).substr(13); }
    }

    unsigned int launcherWindowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE;
    if (selfTest) launcherWindowFlags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(launcherWindowFlags);
    InitWindow(1024, 640, "War Chaos Launcher");
    SetTargetFPS(60);
    InitAudioDevice();

    const std::string binDir = BinDir();
#if defined(_WIN32)
    // Last update's renamed-aside module copies are unlocked by now — sweep.
    SweepStaleModuleCopies(binDir);
    const std::string clientKey = "windows";
    const std::string launcherUrlKey = "launcher_win_url";
    const std::string gameExe = binDir + "/WarChaos.exe";
#else
    const std::string clientKey = "mac";
    const std::string launcherUrlKey = "launcher_mac_url";
    const std::string gameExe = binDir + "/WarChaos";
#endif
    const std::string musicPath = binDir + "/audio/war-theme.ogg";

    // ---------- background music (CC0 orchestral score) ----------
    Music music = {};
    bool musicLoaded = false;
    float musicVolume = 0.6f;
    bool musicMuted = false;
    if (FileExists(musicPath))
    {
        music = LoadMusicStream(musicPath.c_str());
        SetMusicVolume(music, musicVolume);
        PlayMusicStream(music);
        musicLoaded = true;
    }

    // ---------- ember / smoke background (existing visual identity) ----------
    std::vector<Ember> embers;
    for (int i = 0; i < 130; ++i)
    {
        Ember e;
        e.x = static_cast<float>(GetRandomValue(0, 1024));
        e.y = static_cast<float>(GetRandomValue(0, 640));
        e.speed = static_cast<float>(GetRandomValue(8, 42));
        e.wobble = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
        e.size = static_cast<float>(GetRandomValue(10, 30)) / 10.0f;
        e.life = e.maxLife = static_cast<float>(GetRandomValue(40, 140)) / 10.0f;
        e.heat = static_cast<unsigned char>(GetRandomValue(120, 255));
        embers.push_back(e);
    }
    std::vector<Mote> motes;
    for (int i = 0; i < 22; ++i)
        motes.push_back({static_cast<float>(GetRandomValue(0, 1024)),
                         static_cast<float>(GetRandomValue(0, 640)),
                         static_cast<float>(GetRandomValue(60, 180)),
                         static_cast<float>(GetRandomValue(2, 9)),
                         static_cast<float>(GetRandomValue(0, 628)) / 100.0f});

    // ---------- auto-updater state ----------
    enum class AppState { Checking, UpdateAvailable, Downloading, Extracting, Installing, SelfUpdating, Ready, Failed };
    enum class DownloadKind { None, Game, Launcher };

    // ---------- authentication gate ----------
    enum class AuthState { Checking, Login, Signup, Working, Done };
    AuthState authState = AuthState::Checking;
    LauncherAuthResult authResult;
    std::thread authThread;
    std::string authIdentity, authPassword, authEmail, authCallsign;
    int authFocus = 0;          // which text field is active
    std::string authStatusMsg;
    std::string pilotCallsign;

    // First-run flow: a valid device-bound cookie means a returning pilot —
    // refresh it silently. Anything else means the login screen. If the
    // cookie exists but fails validation the file is removed so a copied
    // cookie can never mint sessions on a different machine.
    {
        std::string cookie = LauncherReadCookie();
        if (!cookie.empty())
        {
            authState = AuthState::Checking;
            std::string token = cookie;
            authThread = std::thread([token, &authResult]() { LauncherAuthRefresh(token, &authResult); });
        }
        else
        {
            LauncherDeleteCookie();
            authState = AuthState::Login;
        }
    }
    AppState state = AppState::Checking;
    std::string updateStatus = "checking for updates…";
    float downloadProgress = 0.0f;   // smoothed 0..1
    float targetProgress = 0.0f;     // instantaneous 0..1
    float animTime = 0.0f;

    std::string versionJson;
    std::string clientUrl;
    std::string launcherUrl;
    std::string versionStr = "0.5.0";
    std::string installed;
    std::string remoteLauncherVersion;
    bool gameUpdateAvailable = false;
    bool launcherUpdateAvailable = false;
    DownloadKind downloadKind = DownloadKind::None;
    std::string activeDownloadUrl;
    std::string launcherStageDir;
    long long downloadedBytes = 0;
    std::thread dlThread;
    std::atomic<bool> dlComplete{false};
    std::atomic<bool> dlSuccess{false};
    std::thread extractThread;
    std::atomic<bool> extractComplete{false};
    std::atomic<bool> extractSuccess{false};
    bool extractStarted = false;
    std::string dlOut = binDir + "/.wc-client-download.zip";
    long long dlTotal = -1;
    bool dlStarted = false;
    bool updateFailed = false;
    std::string updateError;
    bool installPrompted = false;
    bool dragDragging = false;
    bool dragCompleted = false;
    Vector2 dragPos = {0, 0};
    Vector2 dragStart = {0, 0};
    std::string installError;
    float installedExitTimer = -1.0f;
    float selfUpdateExitTimer = -1.0f;

    auto startDownload = [&](DownloadKind kind)
    {
        downloadKind = kind;
        activeDownloadUrl = (kind == DownloadKind::Launcher) ? launcherUrl : clientUrl;
        dlOut = binDir + ((kind == DownloadKind::Launcher) ? "/.wc-launcher-download.zip" : "/.wc-client-download.zip");
        if (kind == DownloadKind::Launcher)
        {
            unsigned long long stamp = static_cast<unsigned long long>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count());
            launcherStageDir = (std::filesystem::temp_directory_path()
                / ("warchaos-launcher-update-" + std::to_string(CurrentProcessId()) + "-" + std::to_string(stamp))).string();
        }
        state = AppState::Downloading;
        updateStatus = (kind == DownloadKind::Launcher) ? "downloading launcher update…" : "downloading game client…";
        dlStarted = false;
        dlComplete = false;
        dlSuccess = false;
        extractStarted = false;
        extractComplete = false;
        extractSuccess = false;
        dlTotal = -1;
        downloadedBytes = 0;
        downloadProgress = 0.0f;
        targetProgress = 0.0f;
    };

    auto beginUpdate = [&]()
    {
        // A launcher update must win because the current process has to exit
        // before its executable can be replaced. The helper relaunches with
        // --update-game when a client update still needs to continue.
        if (launcherUpdateAvailable) startDownload(DownloadKind::Launcher);
        else if (gameUpdateAvailable) startDownload(DownloadKind::Game);
    };

    auto beginCheck = [&]()
    {
        state = AppState::Checking;
        updateStatus = "contacting update server…";
        // Read version.json from the GitHub Pages release mirror, with the
        // raw main-branch copy as a second source. Pages can lag a push by
        // several minutes; when both answer, the newer version wins.
        const long long stamp = static_cast<long long>(time(nullptr));
        auto fetchVersionJson = [&](const char* base)
        {
            std::string versionUrl = std::string(base) + "?t=" + std::to_string(stamp);
            std::string versionCmd = "curl -fsL --connect-timeout 4 --max-time 10 " + ShellQuote(versionUrl);
#if defined(_WIN32)
            versionCmd += " 2>NUL";
#else
            versionCmd += " 2>/dev/null";
#endif
            return CurlCapture(versionCmd);
        };
        std::string pagesJson = fetchVersionJson("https://ramzanthamidov-star.github.io/War-chaos/version.json");
        std::string rawJson = fetchVersionJson("https://raw.githubusercontent.com/ramzanthamidov-star/War-chaos/main/version.json");
        std::string pagesVersion = JsonString(pagesJson, "version");
        std::string rawVersion = JsonString(rawJson, "version");
        if (!pagesJson.empty() && !rawJson.empty() && !pagesVersion.empty() && !rawVersion.empty())
            versionJson = IsNewerVersion(rawVersion, pagesVersion) ? rawJson : pagesJson;
        else
            versionJson = !rawJson.empty() ? rawJson : pagesJson;
        if (versionJson.empty())
        {
            updateFailed = true;
            updateError = "could not reach version server";
            state = AppState::Failed;
            return;
        }
        versionStr = JsonString(versionJson, "version");
        if (versionStr.empty()) versionStr = "1.0.0";
        remoteLauncherVersion = JsonString(versionJson, "launcher_version");
        clientUrl = JsonString(versionJson, clientKey);
        launcherUrl = JsonString(versionJson, launcherUrlKey);

        {
            std::ifstream vf(binDir + "/.launcher-version");
            if (vf) std::getline(vf, installed);
        }
        gameUpdateAvailable = !FileExists(gameExe) || installed.empty() || IsNewerVersion(versionStr, installed);
        launcherUpdateAvailable = IsNewerVersion(remoteLauncherVersion, kLauncherVersion);

        if (gameUpdateAvailable && !IsSafeHttpUrl(clientUrl))
        {
            updateFailed = true;
            updateError = "update server returned an invalid client URL";
            state = AppState::Failed;
            return;
        }
        if (launcherUpdateAvailable && !IsSafeHttpUrl(launcherUrl))
        {
            updateFailed = true;
            updateError = "update server returned an invalid launcher URL";
            state = AppState::Failed;
            return;
        }

        if (launcherUpdateAvailable || gameUpdateAvailable)
        {
            state = AppState::UpdateAvailable;
            if (launcherUpdateAvailable && gameUpdateAvailable) updateStatus = "launcher and game updates available";
            else if (launcherUpdateAvailable) updateStatus = std::string(TL("New Launcher v")) + remoteLauncherVersion + TL(" available");
            else updateStatus = std::string(TL("Update v")) + versionStr + TL(" ready");
            // Updates are mandatory and automatic: the button remains as a
            // retry path, but the normal path starts without waiting for input.
            beginUpdate();
        }
        else
        {
            state = AppState::Ready;
            updateStatus = "ready";
        }
    };

    if (!selfTest) beginCheck();
    else
    {
        state = AppState::Ready;
        updateStatus = "ready";
    }
    if (continueGameUpdate && state == AppState::UpdateAvailable && gameUpdateAvailable && !launcherUpdateAvailable)
        startDownload(DownloadKind::Game);

    float time = 0.0f;
    int launcherFrame = 0;
    while (!WindowShouldClose())
    {
        ++launcherFrame;
        // Reap any exited child processes (e.g. the game client) so the
        // launcher never accumulates zombie entries.
#if !defined(_WIN32)
        while (waitpid(-1, nullptr, WNOHANG) > 0) {}
#endif
        float dt = std::min(GetFrameTime(), 0.05f);
        time += dt;
        animTime += dt;
        int w = GetScreenWidth(), h = GetScreenHeight();

        // Keep background music pumped regardless of update state.
        if (musicLoaded) UpdateMusicStream(music);

        // ---------- authentication gate ----------
        // PLAY stays locked until the pilot is authenticated: the account is
        // the key to the front door. Updates are deliberately exempt — a
        // locked-out pilot must still receive fixes, or a bad build could
        // strand them outside forever.
        if (authState != AuthState::Done && state == AppState::Ready)
        {
            Vector2 mouse = GetMousePosition();

            // Collect finished auth threads.
            if ((authState == AuthState::Checking || authState == AuthState::Working) && authResult.done.load())
            {
                if (authThread.joinable()) authThread.join();
                // Recovery "success" carries no session — it must never open
                // the door. Only a real refresh token authenticates the pilot.
                if (authResult.ok.load() && authResult.refreshToken.empty())
                {
                    authStatusMsg = authResult.error;
                    authState = AuthState::Login;
                    authResult.done = false;
                    authResult.ok = false;
                    authResult.error.clear();
                }
                else if (authResult.ok.load())
                {
                    LauncherWriteCookie(authResult.refreshToken);
                    pilotCallsign = authResult.callsign;
                    authState = AuthState::Done;
                }
                else
                {
                    bool wasChecking = (authState == AuthState::Checking);
                    if (wasChecking) LauncherDeleteCookie();   // stale/copied cookie — destroy it
                    authStatusMsg = authResult.error;
                    authState = AuthState::Login;
                    authResult.done = false;
                    authResult.ok = false;
                    authResult.error.clear();
                }
            }

            // Text input for the focused field.
            if (authState == AuthState::Login || authState == AuthState::Signup)
            {
                int ch = GetCharPressed();
                while (ch > 0)
                {
                    if (ch >= 32 && ch < 127)
                    {
                        std::string* target = nullptr;
                        if (authState == AuthState::Login) target = authFocus == 0 ? &authIdentity : &authPassword;
                        else target = authFocus == 0 ? &authCallsign : (authFocus == 1 ? &authEmail : &authPassword);
                        if (target->size() < 64) *target += static_cast<char>(ch);
                    }
                    ch = GetCharPressed();
                }
                std::string* target = nullptr;
                if (authState == AuthState::Login) target = authFocus == 0 ? &authIdentity : &authPassword;
                else target = authFocus == 0 ? &authCallsign : (authFocus == 1 ? &authEmail : &authPassword);
                if (IsKeyPressed(KEY_BACKSPACE) && !target->empty()) target->pop_back();
                if (IsKeyPressed(KEY_TAB))
                {
                    int maxFocus = authState == AuthState::Signup ? 2 : 1;
                    authFocus = (authFocus + 1) % (maxFocus + 1);
                }
            }

            // Field geometry shared by draw + hit-testing.
            const float panelW = 460.0f;
            const float panelX = w * 0.5f - panelW * 0.5f;
            float fieldY = h * 0.34f;
            auto fieldRect = [&](int idx) { return Rectangle{panelX, fieldY + idx * 74.0f, panelW, 44.0f}; };
            int fieldCount = authState == AuthState::Signup ? 3 : 2;

            if ((authState == AuthState::Login || authState == AuthState::Signup) &&
                IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                authFocus = -1;
                for (int i = 0; i < fieldCount; ++i)
                    if (CheckCollisionPointRec(mouse, fieldRect(i))) authFocus = i;
            }

            // Submit buttons.
            Rectangle submitBtn = {panelX, fieldY + fieldCount * 74.0f + 8.0f, panelW, 52.0f};
            Rectangle swapBtn = {panelX, submitBtn.y + 64.0f, panelW, 30.0f};
            Rectangle forgotBtn = {panelX, swapBtn.y + 34.0f, panelW, 26.0f};
            bool submitHover = CheckCollisionPointRec(mouse, submitBtn);
            bool swapHover = CheckCollisionPointRec(mouse, swapBtn);
            bool forgotHover = CheckCollisionPointRec(mouse, forgotBtn);
            bool submitClicked = (submitHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ENTER);
            bool swapClicked = swapHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            bool forgotClicked = forgotHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
                && authState == AuthState::Login;

            if ((authState == AuthState::Login || authState == AuthState::Signup) && submitClicked)
            {
                authState = AuthState::Working;
                authStatusMsg.clear();
                authResult.done = false;
                authResult.ok = false;
                authResult.error.clear();
                authResult.refreshToken.clear();
                authResult.callsign.clear();
                LauncherAuthResult* res = &authResult;
                if (authThread.joinable()) authThread.join();
                if (fieldCount == 2)
                {
                    std::string id = authIdentity, pw = authPassword;
                    authThread = std::thread([id, pw, res]() { LauncherAuthLogin(id, pw, res); });
                }
                else
                {
                    std::string cs = authCallsign, em = authEmail, pw = authPassword;
                    authThread = std::thread([cs, em, pw, res]() { LauncherAuthSignup(cs, em, pw, res); });
                }
            }
            else if (authState == AuthState::Login && swapClicked)
            {
                authState = AuthState::Signup;
                authFocus = 0;
                authStatusMsg.clear();
            }
            else if (authState == AuthState::Signup && swapClicked)
            {
                authState = AuthState::Login;
                authFocus = 0;
                authStatusMsg.clear();
            }
            else if (forgotClicked)
            {
                if (authIdentity.find('@') == std::string::npos)
                {
                    authStatusMsg = "type your registration email in the first field, then click here";
                }
                else
                {
                    authState = AuthState::Working;
                    authStatusMsg.clear();
                    authResult.done = false;
                    authResult.ok = false;
                    authResult.error.clear();
                    LauncherAuthResult* res = &authResult;
                    std::string em = authIdentity;
                    if (authThread.joinable()) authThread.join();
                    authThread = std::thread([em, res]() { LauncherAuthRecover(em, res); });
                }
            }

            // ---------- draw auth screens ----------
            BeginDrawing();
            ClearBackground(BLACK);
            bool signup = (authState == AuthState::Signup);
            // Distinct palettes: steel-blue login, bronze signup.
            Color topCol = signup ? Color{26, 14, 8, 255} : Color{8, 12, 20, 255};
            Color botCol = signup ? Color{52, 30, 12, 255} : Color{16, 28, 46, 255};
            Color accent = signup ? Color{230, 160, 70, 255} : Color{110, 170, 235, 255};
            DrawRectangleGradientV(0, 0, w, h, topCol, botCol);
            for (Ember& e : embers)
            {
                e.y -= e.speed * dt;
                e.x += sinf(time * 1.7f + e.wobble * 6.0f) * 12.0f * dt;
                if (e.y < -8.0f) { e.y = static_cast<float>(h) + 6.0f; e.x = static_cast<float>(GetRandomValue(0, w)); }
                unsigned char glow = static_cast<unsigned char>(40 + e.heat / 3);
                DrawCircle(static_cast<int>(e.x), static_cast<int>(e.y), e.size, {accent.r, accent.g, accent.b, glow});
            }

            const char* title = signup ? "ENLIST — CREATE YOUR ACCOUNT" : "WAR CHAOS — PILOT SIGN-IN";
            DrawText(title, w / 2 - MeasureText(title, 30) / 2, static_cast<int>(h * 0.16f), 30, accent);
            const char* sub = signup ? "one account for every machine in the hangar"
                                     : "your squadron is waiting, pilot";
            DrawText(sub, w / 2 - MeasureText(sub, 15) / 2, static_cast<int>(h * 0.16f) + 42, 15, {180, 175, 165, 220});

            if (authState == AuthState::Checking)
            {
                const char* checking = "restoring your session…";
                DrawText(checking, w / 2 - MeasureText(checking, 18) / 2, static_cast<int>(h * 0.45f), 18, {200, 195, 180, 230});
                float pulse = 0.5f + sinf(time * 5.0f) * 0.5f;
                DrawCircle(w / 2, static_cast<int>(h * 0.55f), 8.0f + pulse * 4.0f, {accent.r, accent.g, accent.b, 140});
            }
            else
            {
                const char* labels[3] = {"CALLSIGN", "EMAIL", "PASSWORD"};
                if (!signup) { labels[0] = "CALLSIGN OR EMAIL"; labels[1] = "PASSWORD"; }
                std::string* values[3] = {&authCallsign, &authEmail, &authPassword};
                if (!signup) { values[0] = &authIdentity; values[1] = &authPassword; }
                for (int i = 0; i < fieldCount; ++i)
                {
                    Rectangle fr = fieldRect(i);
                    bool focused = (authFocus == i);
                    bool mask = signup ? (i == 2) : (i == 1);
                    DrawRectangleRec(fr, focused ? Color{38, 40, 46, 255} : Color{22, 24, 30, 255});
                    DrawRectangleLinesEx(fr, focused ? 2.0f : 1.0f, focused ? accent : Color{90, 92, 100, 255});
                    std::string shown = mask ? std::string(values[i]->size(), '*') : *values[i];
                    if (shown.empty() && !focused)
                        DrawText(labels[i], static_cast<int>(fr.x) + 12, static_cast<int>(fr.y) + 13, 16, {120, 118, 112, 200});
                    else
                    {
                        DrawText(shown.c_str(), static_cast<int>(fr.x) + 12, static_cast<int>(fr.y) + 13, 16, {232, 226, 210, 255});
                        if (focused && fmodf(time, 1.0f) < 0.55f)
                        {
                            int tw = MeasureText(shown.c_str(), 16);
                            DrawText("_", static_cast<int>(fr.x) + 12 + tw, static_cast<int>(fr.y) + 13, 16, accent);
                        }
                    }
                }

                bool busy = (authState == AuthState::Working);
                DrawRectangleRec(submitBtn, busy ? Color{50, 50, 54, 255} : (submitHover ? Color{58, 52, 40, 255} : Color{34, 32, 30, 255}));
                DrawRectangleLinesEx(submitBtn, 2.0f, busy ? Color{90, 90, 94, 255} : accent);
                const char* submitText = busy ? "CONTACTING HQ…" : (signup ? "CREATE ACCOUNT" : "SIGN IN");
                DrawText(submitText, static_cast<int>(submitBtn.x + submitBtn.width / 2 - MeasureText(submitText, 20) / 2),
                         static_cast<int>(submitBtn.y) + 15, 20, busy ? Color{140, 140, 144, 255} : Color{232, 226, 210, 255});

                const char* swapText = signup ? "already enlisted?  sign in" : "new pilot?  create an account";
                DrawText(swapText, static_cast<int>(swapBtn.x + swapBtn.width / 2 - MeasureText(swapText, 15) / 2),
                         static_cast<int>(swapBtn.y) + 7, 15, swapHover ? accent : Color{150, 146, 138, 220});

                if (!signup)
                {
                    const char* forgotText = "forgot password?";
                    DrawText(forgotText, static_cast<int>(forgotBtn.x + forgotBtn.width / 2 - MeasureText(forgotText, 13) / 2),
                             static_cast<int>(forgotBtn.y) + 5, 13, forgotHover ? accent : Color{120, 116, 110, 200});
                }

                if (!authStatusMsg.empty())
                    DrawText(authStatusMsg.c_str(), w / 2 - MeasureText(authStatusMsg.c_str(), 15) / 2,
                             static_cast<int>(swapBtn.y) + 44, 15, {235, 120, 100, 255});
            }

            LauncherLangPicker(w);
            EndDrawing();
            if (!screenshotPath.empty() && launcherFrame == 3) TakeScreenshot(screenshotPath.c_str());
            if (selfTest && launcherFrame >= 4) break;
            continue;
        }


        // ---------- auto-updater drive ----------
        // Start the background download once total size is known.
        if (state == AppState::Downloading && !dlStarted)
        {
            dlTotal = ContentLength(activeDownloadUrl);
            dlStarted = true;
            dlComplete = false;
            dlSuccess = false;
            RemoveFile(dlOut);
            std::string curlCmd = "curl -sL -o " + ShellQuote(dlOut) + " " + ShellQuote(activeDownloadUrl);
            dlThread = std::thread([curlCmd, &dlComplete, &dlSuccess]()
            {
                int rc = RunQuiet(curlCmd);
                dlSuccess = (rc == 0);
                dlComplete = true;
            });
        }

        // Poll the on-disk download size every frame and smooth it toward the target.
        if (state == AppState::Downloading && dlStarted)
        {
            long long have = 0;
            if (!dlComplete.load())
            {
                std::error_code ec;
                uintmax_t bytes = std::filesystem::file_size(dlOut, ec);
                if (!ec) have = static_cast<long long>(bytes);
            }
            else if (FileExists(dlOut))
            {
                std::error_code ec;
                uintmax_t bytes = std::filesystem::file_size(dlOut, ec);
                if (!ec) have = static_cast<long long>(bytes);
            }
            downloadedBytes = have;
            if (dlTotal > 0)
            {
                targetProgress = static_cast<float>(have) / static_cast<float>(dlTotal);
            }
            else if (!dlComplete.load())
            {
                // No content-length: gentle pulse, never full until the thread finishes.
                targetProgress = 0.30f + 0.40f * std::fabs(std::sinf(animTime * 2.0f));
            }
            if (dlComplete.load() && dlSuccess.load() && FileExists(dlOut)) targetProgress = 1.0f;
            targetProgress = std::clamp(targetProgress, 0.0f, 1.0f);
            const float speed = 8.0f;
            downloadProgress = Lerp(downloadProgress, targetProgress, std::min(dt * speed, 1.0f));
            downloadProgress = std::clamp(downloadProgress, 0.0f, 1.0f);
            if (dlComplete.load() && dlSuccess.load() && downloadProgress > 0.995f) downloadProgress = 1.0f;
            const char* downloadLabel = downloadKind == DownloadKind::Launcher ? "launcher update" : "game client";
            updateStatus = TextFormat(TL("downloading %s... %.0f%%"), downloadLabel, downloadProgress * 100.0f);
        }

        // Download thread finished: transition to extraction.
        if (state == AppState::Downloading && dlComplete.load())
        {
            bool downloadFileReady = dlSuccess.load() && FileExists(dlOut);
            if (!downloadFileReady || downloadProgress >= 1.0f)
            {
                if (dlThread.joinable()) dlThread.join();
                if (downloadFileReady)
                {
                    state = AppState::Extracting;
                    updateStatus = "Extracting files...";
                }
                else
                {
                    updateFailed = true;
                    updateError = "download failed";
                    state = AppState::Failed;
                }
            }
        }

        // Extracting: game payloads unpack beside the launcher; launcher
        // payloads unpack to a private staging directory for the self-update helper.
        if (state == AppState::Extracting && !extractStarted)
        {
            extractStarted = true;
            extractComplete = false;
            extractSuccess = false;
            bool canExtract = true;
            if (downloadKind == DownloadKind::Launcher)
            {
                std::error_code ec;
                std::filesystem::create_directories(launcherStageDir, ec);
                if (ec) canExtract = false;
            }
            if (!canExtract)
            {
                updateFailed = true;
                updateError = "could not create launcher update staging folder";
                state = AppState::Failed;
                extractComplete = true;
            }
            else
            {
                extractThread = std::thread([dlOut, binDir, launcherStageDir, downloadKind, &extractComplete, &extractSuccess]()
                {
                    extractSuccess = downloadKind == DownloadKind::Launcher
                        ? ExtractZip(dlOut, launcherStageDir)
                        : ExtractZip(dlOut, binDir);
                    extractComplete = true;
                });
            }
        }
        if (state == AppState::Extracting && extractComplete.load())
        {
            if (extractThread.joinable()) extractThread.join();
            if (extractSuccess.load())
            {
                if (downloadKind == DownloadKind::Launcher)
                {
                    std::string selfUpdateError;
                    if (SpawnLauncherSelfUpdate(binDir, launcherStageDir, dlOut, gameUpdateAvailable, selfUpdateError))
                    {
                        state = AppState::SelfUpdating;
                        updateStatus = "launcher update ready — restarting…";
                        selfUpdateExitTimer = 0.9f;
                    }
                    else
                    {
                        updateFailed = true;
                        updateError = selfUpdateError.empty() ? "could not start launcher self-update" : selfUpdateError;
                        state = AppState::Failed;
                    }
                }
                else
                {
#if !defined(_WIN32)
                    chmod(gameExe.c_str(), 0755);
#endif
                    std::ofstream vf(binDir + "/.launcher-version");
                    if (vf) vf << versionStr << "\n";
                    RemoveFile(dlOut);
                    gameUpdateAvailable = false;
                    state = AppState::Installing;
                    updateStatus = "installing…";
                }
            }
            else if (!updateFailed)
            {
                updateFailed = true;
                updateError = "extraction failed";
                state = AppState::Failed;
            }
        }

        // ---------- embers ----------
        for (Ember& e : embers)
        {
            e.y -= e.speed * dt;
            e.x += sinf(time * 1.7f + e.wobble * 6.0f) * 12.0f * dt;
            e.life -= dt;
            if (e.y < -10.0f || e.life <= 0.0f)
            {
                e.x = static_cast<float>(GetRandomValue(0, w));
                e.y = static_cast<float>(h) + 8.0f;
                e.life = e.maxLife;
                e.heat = static_cast<unsigned char>(GetRandomValue(120, 255));
            }
        }

        // ---------- install prompt (drag the tank into the red app folder) ----------
        if (state == AppState::Installing && !installPrompted)
        {
            installPrompted = true;
#if defined(__APPLE__)
            std::string bundlePath = MacAppBundlePath(binDir);
            bool alreadyInApplications = false;
            if (!bundlePath.empty())
            {
                std::error_code ec;
                auto bundleCanon = std::filesystem::weakly_canonical(bundlePath, ec);
                auto appsCanon = std::filesystem::weakly_canonical(std::filesystem::path("/Applications"), ec);
                if (!ec) alreadyInApplications = (bundleCanon.parent_path() == appsCanon);
            }
            if (bundlePath.empty() || alreadyInApplications)
            {
                state = AppState::Ready;
                updateStatus = "ready";
            }
            else
            {
                updateStatus = "drag the tank into Applications";
            }
#elif defined(_WIN32)
            std::string installDir = WindowsInstallDir();
            if (installDir.empty() || SameWindowsPath(binDir, installDir))
            {
                state = AppState::Ready;
                updateStatus = "ready";
            }
            else
            {
                updateStatus = "drag the tank into Apps";
            }
#else
            state = AppState::Ready;
            updateStatus = "ready";
#endif
        }

        // ---------- input ----------
        Vector2 mouse = GetMousePosition();
        bool launching = false;

        // Drag-to-applications input (Installing state).
        if (state == AppState::Installing)
        {
            if (!dragDragging && !dragCompleted && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                Rectangle tankRect = {w * 0.25f - 45.0f, h * 0.55f - 45.0f, 90.0f, 90.0f};
                if (CheckCollisionPointRec(mouse, tankRect))
                {
                    dragDragging = true;
                    dragStart = mouse;
                    dragPos = mouse;
                    installError.clear();
                }
            }
            if (dragDragging)
            {
                dragPos = mouse;
                if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
                {
                    Rectangle appRect = {w * 0.75f - 55.0f, h * 0.55f - 55.0f, 110.0f, 110.0f};
                    if (CheckCollisionPointRec(mouse, appRect))
                    {
#if defined(__APPLE__)
                        std::string bundlePath = MacAppBundlePath(binDir);
                        if (!bundlePath.empty())
                        {
                            std::string destPath = "/Applications/" + std::filesystem::path(bundlePath).filename().string();
                            if (!FileExists(destPath))
                            {
                                // Moving the bundle is a rename on the same volume, so even a
                                // bundle containing the downloaded client installs immediately.
                                std::string mvCmd = "mv -n " + ShellQuote(bundlePath) + " " + ShellQuote(destPath);
                                if (std::system(mvCmd.c_str()) != 0)
                                {
                                    installError = "Could not move the app to /Applications. Check folder permissions, then try again.";
                                }
                                else if (FileExists(destPath))
                                {
                                    dragCompleted = true;
                                    updateStatus = "installed — launching from Applications";
                                    std::string openCmd = "open " + ShellQuote(destPath);
                                    if (std::system(openCmd.c_str()) != 0)
                                    {
                                        installError = "App installed, but macOS could not open it. Launch it from /Applications manually.";
                                    }
                                    installedExitTimer = 1.4f;
                                }
                                else
                                {
                                    installError = "Could not move the app to /Applications. Check folder permissions, then try again.";
                                }
                            }
                            else
                            {
                                dragCompleted = true;
                                updateStatus = "installed — launching from Applications";
                                std::string openCmd = "open " + ShellQuote(destPath);
                                if (std::system(openCmd.c_str()) != 0)
                                {
                                    installError = "App already installed, but macOS could not open it. Launch it from /Applications manually.";
                                }
                                installedExitTimer = 1.4f;
                            }
                        }
                        else
                        {
                            installError = "This launcher is not inside a macOS .app bundle.";
                        }
#elif defined(_WIN32)
                        std::string destPath = WindowsInstallDir();
                        if (destPath.empty())
                        {
                            installError = "Windows did not provide a per-user Programs folder.";
                        }
                        else
                        {
                            std::string copyError;
                            bool copied = CopyInstallTree(binDir, destPath, copyError);
                            std::string installedExe = destPath + "\\WarChaosLauncher.exe";
                            if (copied && FileExists(installedExe))
                            {
                                CreateWindowsStartMenuShortcut(installedExe, destPath);
                                char* argv[] = {const_cast<char*>(installedExe.c_str()), nullptr};
                                intptr_t spawnResult = _spawnvp(_P_NOWAIT, installedExe.c_str(), argv);
                                if (spawnResult != -1)
                                {
                                    dragCompleted = true;
                                    updateStatus = "installed — launching from Apps";
                                    installedExitTimer = 1.4f;
                                }
                                else
                                {
                                    installError = "Files copied, but Windows could not launch the installed copy.";
                                }
                            }
                            else
                            {
                                installError = copyError.empty()
                                    ? "Could not copy the launcher into the Apps folder."
                                    : copyError;
                            }
                        }
#endif
                    }
                    else
                    {
                        dragPos = dragStart;
                    }
                    dragDragging = false;
                }
            }
        }

        if (installedExitTimer >= 0.0f)
        {
            installedExitTimer -= dt;
            if (installedExitTimer <= 0.0f) break;
        }

        if (state == AppState::SelfUpdating && selfUpdateExitTimer >= 0.0f)
        {
            selfUpdateExitTimer -= dt;
            if (selfUpdateExitTimer <= 0.0f) break;
        }

        if (state == AppState::UpdateAvailable)
        {
            Rectangle updateBtn = {w * 0.5f - 200.0f, h * 0.62f, 400.0f, 84.0f};
            bool hover = CheckCollisionPointRec(mouse, updateBtn);
            if ((hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ENTER)) beginUpdate();
        }

        if (state == AppState::Ready)
        {
            Rectangle playBtn = {w * 0.5f - 200.0f, h * 0.62f, 400.0f, 84.0f};
            bool hover = CheckCollisionPointRec(mouse, playBtn);
            if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) launching = true;
            if (IsKeyPressed(KEY_ENTER)) launching = true;

            // Music controls.
            Rectangle muteBtn = {w * 0.5f - 210.0f, h * 0.78f, 110.0f, 40.0f};
            if (CheckCollisionPointRec(mouse, muteBtn) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                musicMuted = !musicMuted;
                if (musicLoaded)
                {
                    if (musicMuted) PauseMusicStream(music);
                    else ResumeMusicStream(music);
                }
            }
            Rectangle volTrack = {w * 0.5f + 90.0f, h * 0.78f + 8.0f, 120.0f, 10.0f};
            if (CheckCollisionPointRec(mouse, volTrack) && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            {
                float t = (mouse.x - volTrack.x) / volTrack.width;
                musicVolume = std::clamp(t, 0.0f, 1.0f);
                if (musicLoaded) SetMusicVolume(music, musicVolume);
            }
            if (IsKeyPressed(KEY_M) && musicLoaded)
            {
                musicMuted = !musicMuted;
                if (musicMuted) PauseMusicStream(music);
                else ResumeMusicStream(music);
            }
            if (IsKeyPressed(KEY_UP) && musicLoaded) { musicVolume = std::min(1.0f, musicVolume + 0.1f); SetMusicVolume(music, musicVolume); }
            if (IsKeyPressed(KEY_DOWN) && musicLoaded) { musicVolume = std::max(0.0f, musicVolume - 0.1f); SetMusicVolume(music, musicVolume); }

            if (launching)
            {
                // Launch handshake: a fresh single-purpose token proves this
                // start came through the launcher. The game refuses cold
                // double-click starts without it — one door into the game.
                bool tokenReady = false;
                {
                    std::string tokenPath;
                    {
#if defined(_WIN32)
                        const char* up = std::getenv("USERPROFILE");
                        tokenPath = (up && up[0]) ? up : ".";
#else
                        const char* home = std::getenv("HOME");
                        tokenPath = (home && home[0]) ? home : ".";
#endif
                        tokenPath += "/.war-chaos-launch-token";
                    }
                    std::ofstream tokenFile(tokenPath, std::ios::trunc);
                    if (tokenFile)
                    {
                        tokenFile << static_cast<long long>(std::time(nullptr)) << "\n";
                        tokenReady = static_cast<bool>(tokenFile);
                    }
                }

                if (!FileExists(gameExe))
                {
                    updateStatus = "game client missing — run UPDATE first";
                }
                else if (!tokenReady)
                {
                    updateStatus = "launch failed: could not write launch token";
                }
                else
                {
                    // Silence launcher audio while the game runs; the launcher
                    // window stays open and the user can relaunch later.
                    if (musicLoaded) PauseMusicStream(music);

#if defined(_WIN32)
                    // Windows: spawn the game detached and non-blocking.
                    char* argv[] = {(char*)gameExe.c_str(), nullptr};
                    intptr_t spawnResult = _spawnvp(_P_NOWAIT, gameExe.c_str(), argv);
                    updateStatus = spawnResult == -1 ? "launch failed: client would not start" : "game launched";
#else
                    chmod(gameExe.c_str(), 0755);
                    posix_spawn_file_actions_t actions;
                    posix_spawn_file_actions_init(&actions);
                    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
                    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
                    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
                    posix_spawnattr_t attr;
                    posix_spawnattr_init(&attr);
#ifdef POSIX_SPAWN_SETPGROUP
                    posix_spawnattr_setpgroup(&attr, 0);
                    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
#endif
                    pid_t pid = -1;
                    char* argv[] = {const_cast<char*>(gameExe.c_str()), nullptr};
                    extern char** environ;
                    int spawnRc = posix_spawn(&pid, gameExe.c_str(), &actions, &attr, argv, environ);
                    posix_spawnattr_destroy(&attr);
                    posix_spawn_file_actions_destroy(&actions);
                    if (spawnRc == 0)
                    {
                        updateStatus = "game launched";
                        while (waitpid(-1, nullptr, WNOHANG) > 0) {}
                    }
                    else
                    {
                        updateStatus = std::string("launch failed: ") + std::strerror(spawnRc);
                    }
#endif
                }
                // Allow re-launch on the next Play click; do not close the
                // window or exit the launcher loop.
                launching = false;
            }
        }

        // ---------- draw ----------
        BeginDrawing();
        ClearBackground({10, 10, 12, 255});
        DrawRectangleGradientV(0, 0, w, h, {6, 7, 9, 255}, {26, 16, 10, 255});

        // Smoke motes.
        for (Mote& m : motes)
        {
            float mx = m.x + sinf(time * 0.11f * m.drift + m.phase) * 90.0f;
            float my = m.y + cosf(time * 0.07f * m.drift + m.phase * 1.7f) * 40.0f;
            DrawCircle(static_cast<int>(mx), static_cast<int>(my), m.r, {28, 24, 20, 22});
        }

        // Ember glow horizon.
        DrawRectangleGradientV(0, static_cast<int>(h * 0.72f), w, static_cast<int>(h * 0.28f),
                               {0, 0, 0, 0}, {90, 38, 8, 60});

        // Embers.
        for (const Ember& e : embers)
        {
            float lifeT = e.life / e.maxLife;
            unsigned char a = static_cast<unsigned char>(200 * lifeT);
            DrawCircle(static_cast<int>(e.x), static_cast<int>(e.y), e.size * 2.6f,
                       {160, 60, 10, static_cast<unsigned char>(a / 5)});
            DrawCircle(static_cast<int>(e.x), static_cast<int>(e.y), e.size,
                       {255, static_cast<unsigned char>(e.heat / 2 + 60), 20, a});
        }

        // Title. The install prompt carries its own branding, so the big
        // title steps aside there instead of overlapping the instructions.
        if (state != AppState::Installing)
        {
            const char* title = "WAR CHAOS";
            int titleSize = 92;
            int tw = MeasureText(title, titleSize);
            float pulse = 1.0f + sinf(time * 1.3f) * 0.012f;
            DrawText(title, w / 2 - tw / 2 + 4, static_cast<int>(h * 0.16f) + 5, titleSize, {0, 0, 0, 160});
            DrawText(title, w / 2 - tw / 2, static_cast<int>(h * 0.16f), static_cast<int>(titleSize * pulse), {216, 198, 160, 255});
            const char* sub = "STEEL  ACROSS  NORMANDY";
            DrawText(sub, w / 2 - MeasureText(sub, 20) / 2, static_cast<int>(h * 0.16f) + 108, 20,
                     {150, 120, 88, 220});
            DrawRectangle(w / 2 - 260, static_cast<int>(h * 0.16f) + 146, 520, 2, {140, 90, 40, 170});
        }

        // Version / update status: what is installed locally next to what the
        // release channel offers — the pair is the only honest answer to
        // "did my update actually take?".
        const std::string installedDisplay = installed.empty() ? std::string("none") : installed;
        DrawText(TextFormat(TL("installed v%s    latest v%s    %s"), installedDisplay.c_str(), versionStr.c_str(), LauncherTranslate(updateStatus.c_str())),
                 20, h - 30, 13, {110, 100, 88, 200});

        // Update choice, live download progress, extraction and restart states.
        if (state == AppState::UpdateAvailable)
        {
            int badgeY = static_cast<int>(h * 0.43f);
            if (launcherUpdateAvailable)
            {
                std::string badge = std::string(TL("New Launcher v")) + remoteLauncherVersion + TL(" available");
                DrawText(badge.c_str(), w / 2 - MeasureText(badge.c_str(), 22) / 2,
                         badgeY, 22, {255, 170, 60, 255});
                badgeY += 32;
            }
            if (gameUpdateAvailable)
            {
                std::string badge = std::string(TL("Update v")) + versionStr + TL(" ready");
                DrawText(badge.c_str(), w / 2 - MeasureText(badge.c_str(), launcherUpdateAvailable ? 17 : 22) / 2,
                         badgeY, launcherUpdateAvailable ? 17 : 22,
                         launcherUpdateAvailable ? Color{210, 190, 150, 235} : Color{255, 170, 60, 255});
            }

            Rectangle updateBtn = {w * 0.5f - 200.0f, h * 0.62f, 400.0f, 84.0f};
            bool hover = CheckCollisionPointRec(mouse, updateBtn);
            Color plate = hover ? Color{92, 55, 22, 255} : Color{52, 36, 24, 255};
            Color edge = hover ? Color{255, 177, 70, 255} : Color{217, 119, 6, 255};
            DrawRectangleRec(updateBtn, plate);
            DrawRectangleLinesEx(updateBtn, 2.5f, edge);
            if (hover)
            {
                float shimmer = 0.5f + sinf(time * 6.0f) * 0.5f;
                DrawRectangleLinesEx({updateBtn.x - 3, updateBtn.y - 3, updateBtn.width + 6, updateBtn.height + 6}, 1.5f,
                                     {255, 170, 60, static_cast<unsigned char>(70 + shimmer * 70)});
            }
            const char* updateText = "UPDATE";
            int uts = 36;
            DrawText(updateText, static_cast<int>(updateBtn.x + updateBtn.width / 2 - MeasureText(updateText, uts) / 2),
                     static_cast<int>(updateBtn.y + updateBtn.height / 2 - uts / 2), uts, {255, 220, 165, 255});
            DrawText("download and install the available update", w / 2 - MeasureText("download and install the available update", 13) / 2,
                     static_cast<int>(h * 0.76f), 13, {150, 160, 162, 210});
        }
        else if (state == AppState::Downloading || state == AppState::Extracting)
        {
            int pbW = 460, pbH = 30;
            Rectangle pb = {w * 0.5f - pbW * 0.5f, h * 0.5f - 20, static_cast<float>(pbW), static_cast<float>(pbH)};
            DrawRectangleRec(pb, {30, 30, 32, 255});
            DrawRectangleLinesEx(pb, 2.0f, {217, 119, 6, 255});
            float fill = (state == AppState::Extracting) ? 1.0f : downloadProgress;
            DrawRectangle(pb.x + 2, pb.y + 2, (pb.width - 4) * fill, pbH - 4, {217, 119, 6, 230});

            double haveMb = static_cast<double>(downloadedBytes) / 1048576.0;
            std::string mbText;
            if (dlTotal > 0)
            {
                double totalMb = static_cast<double>(dlTotal) / 1048576.0;
                mbText = TextFormat("%.1f / %.1f MB", haveMb, totalMb);
            }
            else
            {
                mbText = TextFormat("%.1f / -- MB", haveMb);
            }
            int mbFont = 15;
            int mbX = static_cast<int>(pb.x + pb.width / 2 - MeasureText(mbText.c_str(), mbFont) / 2);
            int mbY = static_cast<int>(pb.y + pb.height / 2 - mbFont / 2);
            DrawText(mbText.c_str(), mbX + 1, mbY + 1, mbFont, {0, 0, 0, 190});
            DrawText(mbText.c_str(), mbX, mbY, mbFont, RAYWHITE);
            DrawText(LauncherTranslate(updateStatus.c_str()), w / 2 - MeasureText(LauncherTranslate(updateStatus.c_str()), 14) / 2,
                     pb.y + pbH + 10, 14, {217, 119, 6, 255});
        }
        else if (state == AppState::SelfUpdating)
        {
            DrawText("Launcher update ready", w / 2 - MeasureText("Launcher update ready", 24) / 2,
                     static_cast<int>(h * 0.45f), 24, {255, 170, 60, 255});
            DrawText("restarting into the updated launcher…", w / 2 - MeasureText("restarting into the updated launcher…", 16) / 2,
                     static_cast<int>(h * 0.52f), 16, {220, 210, 190, 240});
        }
        else if (state == AppState::Failed)
        {
            DrawText(TextFormat(TL("update failed: %s"), updateError.c_str()),
                     w / 2 - MeasureText(TextFormat("update failed: %s", updateError.c_str()), 16) / 2,
                     h * 0.5f - 8, 16, {217, 80, 40, 255});
            DrawText("check your connection and restart the launcher", w / 2 - MeasureText("check your connection and restart the launcher", 13) / 2,
                     h * 0.5f + 24, 13, {180, 140, 120, 230});
        }
        else if (state == AppState::Installing)
        {
#if defined(__APPLE__)
            const char* targetDisplay = "Applications";
            const char* targetLabel = "APPLICATIONS";
            const char* targetSubtitle = "folder";
            const char* targetDetail = "";
#elif defined(_WIN32)
            const char* targetDisplay = "Programs";
            const char* targetLabel = "APPS";
            const char* targetSubtitle = "Programs";
            std::string detailStorage;
            {
                std::string realTarget = WindowsInstallDir();
                detailStorage = realTarget.empty()
                    ? TL("installs to your user Programs folder")
                    : std::string(TL("installs to ")) + realTarget;
            }
            const char* targetDetail = detailStorage.c_str();
#else
            const char* targetDisplay = "Apps";
            const char* targetLabel = "APPS";
            const char* targetSubtitle = "folder";
            const char* targetDetail = "";
#endif
            // Drag-to-install: the tank icon is the real install control.
            DrawText("INSTALL WAR CHAOS", w / 2 - MeasureText("INSTALL WAR CHAOS", 24) / 2,
                     h * 0.22f, 24, {217, 119, 6, 255});
            std::string installPrompt = std::string(TL("Drag the firing tank into the red ")) + targetDisplay + TL(" folder");
            DrawText(installPrompt.c_str(), w / 2 - MeasureText(installPrompt.c_str(), 16) / 2,
                     h * 0.34f, 16, {200, 210, 215, 240});
            if (*targetDetail)
            {
                DrawText(targetDetail, w / 2 - MeasureText(targetDetail, 12) / 2,
                         h * 0.39f, 12, {145, 150, 152, 200});
            }

            Rectangle tankRect = {w * 0.25f - 45.0f, h * 0.55f - 45.0f, 90.0f, 90.0f};
            Rectangle appBox = {w * 0.75f - 55.0f, h * 0.55f - 55.0f, 110.0f, 110.0f};
            bool tankHover = CheckCollisionPointRec(mouse, tankRect);
            bool appHover = CheckCollisionPointRec(mouse, appBox);

            // Shot trail toward the target makes the action readable before the drag starts.
            Vector2 shotStart = {tankRect.x + tankRect.width*0.88f, tankRect.y + tankRect.height*0.33f};
            Vector2 shotEnd = {appBox.x + appBox.width*0.20f, appBox.y + appBox.height*0.42f};
            DrawLineEx(shotStart, shotEnd, 2.0f, {217, 119, 6, 55});
            float shotT = std::fmod(time*0.85f, 1.0f);
            DrawCircle(static_cast<int>(shotStart.x + (shotEnd.x - shotStart.x)*shotT),
                       static_cast<int>(shotStart.y + (shotEnd.y - shotStart.y)*shotT),
                       4.0f, {255, 170, 58, 180});

            // Draggable tank icon.
            DrawRectangleRounded(tankRect, 0.2f, 8, dragDragging ? Color{52, 50, 32, 245} : Color{24, 34, 38, 245});
            DrawRectangleRoundedLines(tankRect, 0.2f, 8, tankHover || dragDragging ? GOLD : Color{150, 160, 170, 255});
            DrawLauncherTankIcon(tankRect, dragDragging || std::fmod(time, 1.4f) < 0.24f);
            const char* tankLabel = tankHover || dragDragging ? "DRAG ME" : "WAR CHAOS";
            DrawText(tankLabel, static_cast<int>(tankRect.x + tankRect.width / 2 - MeasureText(tankLabel, 10) / 2),
                     static_cast<int>(tankRect.y + tankRect.height - 14), 10, GOLD);

            // Red Applications folder target.
            Color redFolder = dragCompleted ? Color{120, 42, 36, 255} : Color{174, 42, 34, 255};
            Color targetEdge = dragCompleted ? GREEN : (appHover || dragDragging ? GOLD : Color{230, 92, 76, 255});
            DrawRectangleRounded(appBox, 0.15f, 8, {32, 22, 20, 245});
            DrawRectangleRoundedLines(appBox, 0.15f, 8, targetEdge);
            DrawRectangleRounded({appBox.x + 12.0f, appBox.y + 22.0f, 38.0f, 18.0f}, 0.2f, 5, redFolder);
            DrawRectangleRounded({appBox.x + 8.0f, appBox.y + 34.0f, appBox.width - 16.0f, 54.0f}, 0.12f, 6, redFolder);
            DrawRectangleRoundedLines({appBox.x + 8.0f, appBox.y + 34.0f, appBox.width - 16.0f, 54.0f}, 0.12f, 6, {230, 92, 76, 255});
            DrawText(targetLabel, static_cast<int>(appBox.x + appBox.width / 2 - MeasureText(targetLabel, 10) / 2),
                     static_cast<int>(appBox.y + 55), 10, RAYWHITE);
            DrawText(targetSubtitle, static_cast<int>(appBox.x + appBox.width / 2 - MeasureText(targetSubtitle, 10) / 2),
                     static_cast<int>(appBox.y + 71), 10, {255, 190, 178, 230});

            if (dragDragging)
            {
                Rectangle dragTank = {dragPos.x - 45.0f, dragPos.y - 45.0f, 90.0f, 90.0f};
                DrawRectangleRounded(dragTank, 0.2f, 8, Color{52, 42, 24, 235});
                DrawRectangleRoundedLines(dragTank, 0.2f, 8, GOLD);
                DrawLauncherTankIcon(dragTank, true);
                DrawLineEx({tankRect.x + tankRect.width / 2, tankRect.y + tankRect.height / 2},
                           {dragPos.x, dragPos.y}, 3.0f, {217, 119, 6, 150});
            }

            if (dragCompleted)
            {
                std::string successText = std::string(TL("INSTALLED TO ")) + targetLabel + "!";
                std::string launchingText = std::string("Launching from ") + targetDisplay + "…";
                DrawText(successText.c_str(), w / 2 - MeasureText(successText.c_str(), 20) / 2,
                         h * 0.72f, 20, GREEN);
                DrawText(launchingText.c_str(), w / 2 - MeasureText(launchingText.c_str(), 14) / 2,
                         h * 0.77f, 14, {150, 160, 170, 220});
            }
            else if (!installError.empty())
            {
                Color errorColor = {235, 92, 72, 255};
                DrawText(installError.c_str(), w / 2 - MeasureText(installError.c_str(), 14) / 2,
                         h * 0.73f, 14, errorColor);
            }

            // Or skip install.
            DrawText("or click PLAY to run from current location", w / 2 - MeasureText("or click PLAY to run from current location", 13) / 2,
                     h * 0.82f, 13, {150, 160, 162, 200});
            Rectangle playBtn = {w * 0.5f - 150.0f, h * 0.86f, 300.0f, 56.0f};
            bool playHover = CheckCollisionPointRec(mouse, playBtn);
            Color playColor = playHover ? Color{58, 48, 34, 255} : Color{34, 30, 26, 255};
            DrawRectangleRec(playBtn, playColor);
            DrawRectangleRoundedLines(playBtn, 0.2f, 2.0f, {150, 160, 170, 255});
            DrawText("P L A Y", static_cast<int>(playBtn.x + playBtn.width / 2 - MeasureText("P L A Y", 20) / 2),
                     static_cast<int>(playBtn.y + 14), 20, {232, 214, 178, 255});
            if (playHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                state = AppState::Ready;
                updateStatus = "ready";
            }
        }

        if (state == AppState::Ready)
        {
            // PLAY button.
            Rectangle playBtn = {w * 0.5f - 200.0f, h * 0.62f, 400.0f, 84.0f};
            Vector2 mm = GetMousePosition();
            bool hover = CheckCollisionPointRec(mm, playBtn);
            Color plate = hover ? Color{58, 48, 34, 255} : Color{34, 30, 26, 255};
            Color edge = hover ? Color{255, 150, 50, 255} : Color{120, 92, 56, 255};
            DrawRectangleRec(playBtn, plate);
            DrawRectangleLinesEx(playBtn, 2.5f, edge);
            if (hover)
            {
                float shimmer = 0.5f + sinf(time * 6.0f) * 0.5f;
                DrawRectangleLinesEx({playBtn.x - 3, playBtn.y - 3, playBtn.width + 6, playBtn.height + 6}, 1.5f,
                                     {255, 170, 60, static_cast<unsigned char>(60 + shimmer * 60)});
            }
            const char* playText = "P L A Y";
            int pts = 40;
            DrawText(playText, static_cast<int>(playBtn.x + playBtn.width / 2 - MeasureText(playText, pts) / 2),
                     static_cast<int>(playBtn.y + playBtn.height / 2 - pts / 2), pts, {232, 214, 178, 255});

            // Music controls row.
            Rectangle muteBtn = {w * 0.5f - 210.0f, h * 0.78f, 110.0f, 40.0f};
            bool mHover = CheckCollisionPointRec(mm, muteBtn);
            Color mPlate = mHover ? Color{58, 48, 34, 255} : Color{34, 30, 26, 255};
            Color mEdge = mHover ? Color{255, 150, 50, 255} : Color{120, 92, 56, 255};
            if (musicLoaded && !musicMuted) { mPlate = {217, 119, 6, 255}; mEdge = {255, 170, 60, 255}; }
            DrawRectangleRec(muteBtn, mPlate);
            DrawRectangleLinesEx(muteBtn, 2.0f, mEdge);
            const char* muteText = (musicLoaded && !musicMuted) ? "MUTE (M)" : "UNMUTE (M)";
            DrawText(muteText, static_cast<int>(muteBtn.x + muteBtn.width / 2 - MeasureText(muteText, 14) / 2),
                     static_cast<int>(muteBtn.y + muteBtn.height / 2 - 7), 14, {232, 214, 178, 255});

            Rectangle volTrack = {w * 0.5f + 90.0f, h * 0.78f + 8.0f, 120.0f, 10.0f};
            DrawRectangleRec(volTrack, {30, 30, 32, 200});
            DrawRectangleLinesEx(volTrack, 1.0f, {217, 119, 6, 200});
            float vt = musicVolume;
            DrawRectangle(volTrack.x + 2, volTrack.y + 2, (volTrack.width - 4) * vt, volTrack.height - 4, {217, 119, 6, 230});
            DrawText(TextFormat("VOL %d%%", static_cast<int>(musicVolume * 100)),
                     static_cast<int>(volTrack.x + volTrack.width + 8), static_cast<int>(volTrack.y - 1), 12, {180, 160, 130, 230});
            DrawText("music:  ↑↓ volume   M mute", w / 2 - MeasureText("music:  ↑↓ volume   M mute", 12) / 2,
                     h * 0.78f + 48, 12, {110, 100, 88, 200});
        }

        const char* foot = "War Chaos Launcher";
        if (state == AppState::Ready) foot = "War Chaos Launcher  —  click PLAY  or press ENTER";
        else if (state == AppState::UpdateAvailable) foot = "War Chaos Launcher  —  click UPDATE  or press ENTER";
        DrawText(foot, w / 2 - MeasureText(foot, 15) / 2, h - 56, 15, {110, 100, 88, 200});
        LauncherLangPicker(w);
        EndDrawing();
        if (!screenshotPath.empty() && launcherFrame == 3) TakeScreenshot(screenshotPath.c_str());
        if (selfTest && launcherFrame >= 4) break;
    }

    if (dlThread.joinable()) dlThread.join();
    if (extractThread.joinable()) extractThread.join();
    // An in-flight auth worker destructs joinable → std::terminate. This was
    // a latent crash whenever the launcher closed mid-sign-in.
    if (authThread.joinable()) authThread.join();
    if (g_launcherFont.texture.id != 0) UnloadFont(g_launcherFont);
    if (musicLoaded) UnloadMusicStream(music);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
