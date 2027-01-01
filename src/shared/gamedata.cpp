#include "gamedata.h"
#include <fstream>
#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOUSER
        #define NOUSER
    #endif
    #ifndef NOGDI
        #define NOGDI
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#endif

#include <chrono>
#include <filesystem>
#include <system_error>
#include <mutex>

// Header-only JSON parser (vendored at vendor/include/nlohmann/json.hpp).
#include "nlohmann/json.hpp"
using nlohmann::json;

// raylib already provides GetApplicationDirectory() (the directory containing
// the running executable). Client asset/config paths resolve against it so the
// packaged client works from any working directory instead of a hardcoded
// /Users/... location.
std::string AppRelativePath(const char* relative)
{
    return (std::filesystem::path(GetApplicationDirectory()) / relative).string();
}

// ---- Shell quoting for safe popen/curl command lines ----
std::string ShellQuote(const char* s)
{
#if defined(_WIN32)
    // Windows command lines use double quotes; the C runtime treats \" as a
    // literal quote inside a quoted argument.
    std::string out = "\"";
    for (const char* p = s; *p; ++p)
    {
        if (*p == '"') out += "\\\"";
        else out += *p;
    }
    out += "\"";
    return out;
#else
    std::string out = "'";
    for (const char* p = s; *p; ++p)
    {
        if (*p == '\'')
        {
            out += "'\\''";
        }
        else
        {
            out += *p;
        }
    }
    out += "'";
    return out;
#endif
}

// Run a shell command and capture stdout. Returns empty string on failure.
std::string CurlCapture(const std::string& cmd)
{
    std::string out;
#if defined(_WIN32)
    FILE* f = _popen(cmd.c_str(), "r");
#else
    FILE* f = popen(cmd.c_str(), "r");
#endif
    if (!f) return out;
    char buf[1024];
    while (fgets(buf, sizeof(buf), f)) out += buf;
#if defined(_WIN32)
    _pclose(f);
#else
    pclose(f);
#endif
    return out;
}

// ---- Cloud save / auth state (Supabase) ----
std::atomic<bool> gCloudLoggedIn{false};
std::string gCloudCallsign;
std::string gCloudUserId;
std::string gCloudAccessToken;
std::string gCloudRefreshToken;
std::string gCloudRole;
std::atomic<bool> gCloudBusy{false};
namespace
{
std::mutex gCloudStatusMutex;
std::string gCloudStatus;
}

void CloudSetStatus(const std::string& status)
{
    std::lock_guard<std::mutex> lock(gCloudStatusMutex);
    gCloudStatus = status;
}

std::string CloudGetStatus()
{
    std::lock_guard<std::mutex> lock(gCloudStatusMutex);
    return gCloudStatus;
}
std::atomic<bool> gCloudLoadDone{false};
bool gCloudIsDeveloper = false;
int g_ordnanceBombs = 0;
int g_ordnanceRockets = 0;
// New accounts start with 10 Red Diamonds — enough for the first custom
// vehicles with a reason to keep flying for the rest.
int g_redDiamonds = 10;
unsigned long long g_customMask = 0;
bool g_cloudHasDiamonds = false;
TutorialState g_tutorial;
bool g_tutorialDone = false;
bool g_cloudHasTutorial = false;
bool g_cloudHasOrdnance = false;

std::string CloudEmailForCallsign(const std::string& callsign)
{
    std::string email;
    for (char c : callsign)
    {
        email += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    email += "@warchaos.com";
    return email;
}

// ---- JSON parsing with nlohmann::json (replaces fragile substring matchers) ----

namespace
{
// Extract the auth error message from a Supabase error response.
std::string JsonAuthErrorMessage(const std::string& json)
{
    try
    {
        auto value = json::parse(json);
        std::string message = value.value("msg", std::string{});
        if (message.empty()) message = value.value("error_description", std::string{});
        if (message.empty()) message = value.value("error", std::string{});
        return message;
    }
    catch (...) {}
    return "";
}

// Parse a Supabase profiles response (JSON object or single-element array) into
// the progress out-parameters. Returns false if the payload is unusable.
bool ParseProfilesPayload(const std::string& resp,
                          int& thunderMetal,
                          unsigned long long& unlockedMask,
                          unsigned long long& tankMask,
                          bool& isDeveloper,
                          std::string& role,
                          std::string& fighterUpgrades)
{
    try
    {
        auto value = json::parse(resp);
        if (value.is_array())
        {
            if (value.empty()) return false;
            value = value[0];
        }
        if (!value.is_object()) return false;

        // Null-safe scalar extraction: a NULL column must never abort the whole
        // profile load. The unlock bitmasks live in signed int8 columns, so a
        // fully unlocked roster arrives as a negative number whose bits must be
        // preserved exactly (bit 63 = vehicle index 63).
        auto readInt = [&value](const char* key, long long fallback) -> long long
        {
            if (!value.contains(key) || !value[key].is_number()) return fallback;
            return value[key].get<long long>();
        };

        thunderMetal = static_cast<int>(readInt("thunder_metal", 0));
        unlockedMask = static_cast<unsigned long long>(readInt("unlocked_aircraft", 0));
        tankMask = static_cast<unsigned long long>(readInt("unlocked_tanks", 0));
        isDeveloper = value.contains("is_dev") && value["is_dev"].is_boolean() && value["is_dev"].get<bool>();
        if (value.contains("role") && value["role"].is_string())
            role = value["role"].get<std::string>();

        // fighter_upgrades is a 256-char string of digits 0-3: [spec][line].
        if (value.contains("fighter_upgrades") && value["fighter_upgrades"].is_string())
        {
            fighterUpgrades = value["fighter_upgrades"].get<std::string>();
        }

        // tank_upgrades is a 256-char string of digits 0-3: [spec][line].
        if (value.contains("tank_upgrades") && value["tank_upgrades"].is_string())
        {
            const std::string& upgrades = value["tank_upgrades"].get<std::string>();
            if (upgrades.size() >= 64 * 4)
            {
                for (int i = 0; i < 64 * 4; ++i)
                    g_tankUpgrades[i / 4][i % 4] = static_cast<unsigned char>(std::min(3, upgrades[i] - '0'));
            }
        }

        // Optional columns: their presence in the row JSON proves the column
        // exists in the table, so the PATCH may safely include them. Missing
        // columns degrade gracefully (in-session progress only).
        g_cloudHasOrdnance = value.contains("ordnance");
        g_cloudHasTutorial = value.contains("tutorial_done");
        g_cloudHasDiamonds = value.contains("red_diamonds");
        if (g_cloudHasDiamonds)
        {
            if (value["red_diamonds"].is_number())
                g_redDiamonds = std::max(0, value["red_diamonds"].get<int>());
            if (value.contains("custom_vehicles") && value["custom_vehicles"].is_number())
                g_customMask = static_cast<unsigned long long>(value["custom_vehicles"].get<long long>());
        }
        if (g_cloudHasTutorial && value["tutorial_done"].is_boolean())
            g_tutorialDone = g_tutorialDone || value["tutorial_done"].get<bool>();
        if (g_cloudHasOrdnance && value["ordnance"].is_string())
        {
            const std::string ordnance = value["ordnance"].get<std::string>();
            if (ordnance.size() >= 6)
            {
                g_ordnanceBombs = std::clamp((ordnance[0] - '0') * 100 + (ordnance[1] - '0') * 10 + (ordnance[2] - '0'), 0, 999);
                g_ordnanceRockets = std::clamp((ordnance[3] - '0') * 100 + (ordnance[4] - '0') * 10 + (ordnance[5] - '0'), 0, 999);
            }
        }
        return true;
    }
    catch (...) {}
    return false;
}
} // namespace

// Build the Supabase REST URL with the apikey query param.
static std::string SupabaseUrl(const std::string& path)
{
    char separator = path.find('?') == std::string::npos ? '?' : '&';
    return std::string(kSupabaseUrl) + path + separator + "apikey=" + kSupabaseKey;
}

// POST/PATCH JSON through a temporary file instead of embedding credentials in
// the curl command line. Besides keeping passwords out of process listings,
// this avoids the incompatible quoting rules of POSIX shells and cmd.exe.
static std::string CurlJsonRequest(const char* method, const std::string& url, const std::string& json,
                                   const std::string& bearerToken = "", const std::string& prefer = "")
{
    static std::atomic<unsigned long long> tempCounter{0};
    unsigned long long stamp = static_cast<unsigned long long>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    std::filesystem::path tempPath = std::filesystem::temp_directory_path()
        / ("warchaos-" + std::to_string(stamp) + "-" + std::to_string(tempCounter++) + ".json");
    {
        std::ofstream file(tempPath, std::ios::binary | std::ios::trunc);
        if (!file) return "";
        file << json;
    }

    std::string tempString = tempPath.string();
    std::string cmd = "curl -s --connect-timeout 6 --max-time 15 -X ";
    cmd += method;
    cmd += " " + ShellQuote(url.c_str());
    cmd += " -H \"apikey: " + std::string(kSupabaseKey) + "\" ";
    if (!bearerToken.empty()) cmd += "-H \"Authorization: Bearer " + bearerToken + "\" ";
    cmd += "-H \"Content-Type: application/json\" ";
    if (!prefer.empty()) cmd += "-H \"Prefer: " + prefer + "\" ";
    cmd += "--data-binary @" + ShellQuote(tempString.c_str());

    std::string response = CurlCapture(cmd);
    std::error_code ec;
    std::filesystem::remove(tempPath, ec);
    return response;
}

// Validate a callsign before sending it to Supabase: non-empty, length-limited,
// and restricted to alphanumeric plus underscore/dash so the derived email is
// always a valid address.
static bool CallsignValid(const std::string& callsign)
{
    if (callsign.empty() || callsign.size() > 24) return false;
    for (char c : callsign)
    {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') return false;
    }
    return true;
}

// ---- Cloud login (background thread friendly; caller must run on std::thread) ----
static bool CloudDoLogin(const std::string& callsign, const std::string& password, std::string& errorMessage)
{
    // Legacy accounts derive their mailbox from the callsign; current
    // accounts use the real email they registered with. Accept both forms,
    // applying callsign validation only when this is not an email address.
    bool emailInput = callsign.find('@') != std::string::npos;
    if (!emailInput && !CallsignValid(callsign))
    {
        errorMessage = "Invalid callsign (use letters, numbers, _ or -, max 24 chars) or enter your account email";
        return false;
    }
    if (emailInput && (callsign.size() > 64 || callsign.find(' ') != std::string::npos))
    {
        errorMessage = "Invalid email address";
        return false;
    }
    if (password.empty())
    {
        errorMessage = "Password is required";
        return false;
    }

    std::string email = callsign.find('@') != std::string::npos ? callsign : CloudEmailForCallsign(callsign);
    std::string url = std::string(kSupabaseUrl) + "/auth/v1/token?grant_type=password";

    json body;
    body["email"] = email;
    body["password"] = password;
    std::string jsonStr = body.dump();

    std::string resp = CurlJsonRequest("POST", url, jsonStr);
    if (resp.empty())
    {
        errorMessage = "Login failed: no response from server";
        return false;
    }

    try
    {
        auto value = json::parse(resp);
        gCloudAccessToken = value.value("access_token", std::string{});
        gCloudRefreshToken = value.value("refresh_token", std::string{});
        // Supabase nests the auth user id under "user.id".
        if (value.contains("user") && value["user"].contains("id"))
        {
            gCloudUserId = value["user"]["id"].get<std::string>();
            if (value["user"].contains("user_metadata") && value["user"]["user_metadata"].is_object()
                && value["user"]["user_metadata"].contains("callsign")
                && value["user"]["user_metadata"]["callsign"].is_string())
            {
                gCloudCallsign = value["user"]["user_metadata"]["callsign"].get<std::string>();
            }
        }
        else
            gCloudUserId = value.value("id", std::string{});
    }
    catch (...)
    {
        gCloudAccessToken.clear();
        gCloudUserId.clear();
    }

    if (!gCloudAccessToken.empty() && !gCloudUserId.empty()) return true;
    errorMessage = JsonAuthErrorMessage(resp);
    if (errorMessage.empty()) errorMessage = "Invalid login";
    return false;
}

void CloudWriteSessionCookie();

// Register against a real email address: the verification mail Supabase
// sends then lands in a real inbox. The callsign is stored in the auth user
// metadata; the account email IS the player's email from this generation on.
static bool CloudDoRegisterEmail(const std::string& callsign, const std::string& email, const std::string& password, std::string& errorMessage)
{
    if (!CallsignValid(callsign))
    {
        errorMessage = "Callsign must be 3-16 chars: letters, digits, _ or -";
        return false;
    }
    if (email.find('@') == std::string::npos)
    {
        errorMessage = "A real email address is required for verification";
        return false;
    }
    if (password.empty())
    {
        errorMessage = "Password is required";
        return false;
    }
    std::string url = std::string(kSupabaseUrl) + "/auth/v1/signup";
    json body;
    body["email"] = email;
    body["password"] = password;
    body["data"] = {{"callsign", callsign}};
    std::string resp = CurlJsonRequest("POST", url, body.dump());
    if (resp.empty())
    {
        errorMessage = "Registration failed: no response from server";
        return false;
    }
    try
    {
        auto value = json::parse(resp);
        if (value.contains("user") || value.contains("id"))
        {
            errorMessage = "VERIFY YOUR EMAIL - a confirmation link is on its way";
            return true;
        }
    }
    catch (...) {}
    errorMessage = JsonAuthErrorMessage(resp);
    if (errorMessage.empty()) errorMessage = "Registration failed";
    return false;
}

// Password recovery: Supabase mails a reset link to the account's email.
static bool CloudDoSendRecovery(const std::string& emailOrCallsign, std::string& errorMessage)
{
    std::string email = emailOrCallsign;
    if (email.find('@') == std::string::npos) email = CloudEmailForCallsign(emailOrCallsign);
    std::string url = std::string(kSupabaseUrl) + "/auth/v1/recover";
    json body;
    body["email"] = email;
    std::string resp = CurlJsonRequest("POST", url, body.dump());
    // The recovery endpoint returns an empty body even on success — the
    // absence of an error payload is the success signal, and it never
    // reveals whether the account exists.
    if (resp.empty() || resp == "{}")
    {
        errorMessage = "If that account exists, a reset link is in its inbox";
        return true;
    }
    errorMessage = "If that account exists, a reset link is in its inbox";
    return true;
}

// ---- Cloud register ----
static bool CloudDoRegister(const std::string& callsign, const std::string& password, std::string& errorMessage)
{
    if (!CallsignValid(callsign))
    {
        errorMessage = "Invalid callsign (use letters, numbers, _ or -, max 24 chars)";
        return false;
    }
    if (password.empty())
    {
        errorMessage = "Password is required";
        return false;
    }

    std::string email = CloudEmailForCallsign(callsign);
    std::string url = std::string(kSupabaseUrl) + "/auth/v1/signup";

    json body;
    body["email"] = email;
    body["password"] = password;
    json data;
    data["callsign"] = callsign;
    body["data"] = data;
    std::string jsonStr = body.dump();

    std::string resp = CurlJsonRequest("POST", url, jsonStr);
    if (resp.empty())
    {
        errorMessage = "Registration failed: no response from server";
        return false;
    }

    try
    {
        auto value = json::parse(resp);
        gCloudAccessToken = value.value("access_token", std::string{});
        if (value.contains("user") && value["user"].contains("id"))
            gCloudUserId = value["user"]["id"].get<std::string>();
        else
            gCloudUserId = value.value("id", std::string{});
    }
    catch (...)
    {
        gCloudAccessToken.clear();
        gCloudUserId.clear();
    }

    // If Supabase requires email confirmation, signup returns a user row but no
    // access_token. The account exists; the player must confirm their email
    // before logging in. Report that clearly instead of a generic failure.
    if (!gCloudAccessToken.empty() && !gCloudUserId.empty()) return true;
    if (!gCloudUserId.empty())
    {
        errorMessage = "Account created — check your email (" + CloudEmailForCallsign(callsign) +
                       ") to confirm, then log in.";
        return false;
    }
    errorMessage = JsonAuthErrorMessage(resp);
    if (errorMessage.empty()) errorMessage = "Registration failed";
    return false;
}

void CloudLogin(const std::string& callsign, const std::string& password)
{
    CloudSetStatus("Authenticating...");
    gCloudCallsign.clear();
    std::string errorMessage;
    if (CloudDoLogin(callsign, password, errorMessage))
    {
        gCloudLoggedIn = true;
        CloudWriteSessionCookie();
        if (gCloudCallsign.empty()) gCloudCallsign = callsign;
        CloudSetStatus("Logged in as " + gCloudCallsign);
    }
    else
    {
        gCloudLoggedIn = false;
        CloudSetStatus(errorMessage.empty() ? "Invalid login" : errorMessage);
    }
    gCloudBusy = false;
}

void CloudRegisterWithEmail(const std::string& callsign, const std::string& email, const std::string& password)
{
    std::string errorMessage;
    bool ok = CloudDoRegisterEmail(callsign, email, password, errorMessage);
    CloudSetStatus(errorMessage);
    gCloudBusy = false;
    gCloudLoggedIn = false;
    (void)ok;
}

void CloudSendRecovery(const std::string& emailOrCallsign)
{
    std::string errorMessage;
    CloudDoSendRecovery(emailOrCallsign, errorMessage);
    CloudSetStatus(errorMessage);
    gCloudBusy = false;
}

void CloudRegister(const std::string& callsign, const std::string& password)
{
    CloudSetStatus("Creating account...");
    std::string errorMessage;
    if (CloudDoRegister(callsign, password, errorMessage))
    {
        gCloudLoggedIn = true;
        CloudWriteSessionCookie();
        gCloudCallsign = callsign;
        CloudSetStatus("Account created");
    }
    else
    {
        gCloudLoggedIn = false;
        CloudSetStatus(errorMessage.empty() ? "Registration failed" : errorMessage);
    }
    gCloudBusy = false;
}

void CloudLoadProgress(int& thunderMetal, unsigned long long& unlockedMask, unsigned long long& tankMask)
{
    if (!gCloudLoggedIn || gCloudUserId.empty()) return;
    gCloudIsDeveloper = false;
    gCloudRole.clear();
    std::string url = SupabaseUrl("/rest/v1/profiles?id=eq." + gCloudUserId + "&select=*");
    std::string cmd = "curl -s --connect-timeout 6 --max-time 15 " + ShellQuote(url.c_str()) +
                      " -H \"apikey: " + kSupabaseKey + "\" " +
                      "-H \"Authorization: Bearer " + gCloudAccessToken + "\"";

    std::string resp = CurlCapture(cmd);
    if (resp.empty())
    {
        CloudSetStatus("Cloud load failed: no response");
        return;
    }

    bool isDeveloper = false;
    std::string role;
    std::string fighterUpgrades;
    if (!ParseProfilesPayload(resp, thunderMetal, unlockedMask, tankMask, isDeveloper, role, fighterUpgrades))
    {
        // Surface PostgREST/RLS errors on the login screen instead of silently
        // leaving the player on a local-only save.
        try
        {
            auto err = json::parse(resp);
            if (err.is_object() && err.contains("message") && err["message"].is_string())
                CloudSetStatus("Cloud load failed: " + err["message"].get<std::string>());
            else
                CloudSetStatus("Cloud save not found");
        }
        catch (...) { CloudSetStatus("Cloud load failed"); }
        return;
    }
    gCloudIsDeveloper = isDeveloper;
    gCloudRole = role;

    // Apply fighter_upgrades from the cloud profile. Legacy profiles carry
    // 256 digits (4 lines per aircraft); current ones carry 320 (5 lines).
    if (!fighterUpgrades.empty() && fighterUpgrades.size() >= 64 * 4)
    {
        int width = (fighterUpgrades.size() >= static_cast<size_t>(64*5)) ? 5 : 4;
        for (int i = 0; i < 64*width && static_cast<size_t>(i) < fighterUpgrades.size(); ++i)
            g_fighterUpgrades[i/width][i%width] = static_cast<unsigned char>(std::min(3, fighterUpgrades[i] - '0'));
    }

    CloudSetStatus("Cloud save loaded");
}

// Home directory that is correct on every platform: Windows has no HOME
// (it uses USERPROFILE), and falling back to "." would scatter tokens into
// whatever working directory the process happened to inherit.
std::string UserHomeDir()
{
#if defined(_WIN32)
    const char* up = std::getenv("USERPROFILE");
    if (up && up[0]) return up;
    const char* hd = std::getenv("HOMEDRIVE");
    const char* hp = std::getenv("HOMEPATH");
    if (hd && hp && hd[0] && hp[0]) return std::string(hd) + hp;
    return ".";
#else
    const char* home = std::getenv("HOME");
    return (home && home[0]) ? home : ".";
#endif
}

// Device fingerprint: a stable per-machine identifier the session cookie is
// bound to. Tokens are credentials — a cookie copied to another machine must
// be worthless, so the refresh flow first proves it is still on the hardware
// that minted it. Not a secret — just a binding.
std::string DeviceFingerprint()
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
    if (raw.empty())
    {
        std::ifstream dbus("/var/lib/dbus/machine-id");
        if (dbus) dbus >> raw;
    }
#endif
    // Trim whitespace; fall back to the user/home so a broken probe never
    // locks out every machine uniformly.
    while (!raw.empty() && (raw.back() == '\n' || raw.back() == '\r' || raw.back() == ' ')) raw.pop_back();
    if (raw.empty()) raw = "home:" + UserHomeDir();
    // FNV-1a — small, stable, good enough for a binding check.
    unsigned long long hash = 1469598103934665603ull;
    for (unsigned char c : raw)
    {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    char out[24];
    snprintf(out, sizeof(out), "%016llx", hash);
    return out;
}

// Session cookie: the refresh token written next to the save file means the
// next launch can restore the login without the player typing anything —
// the web-cookie idea applied to a desktop client. The file is device-bound:
// line one carries the fingerprint of the machine that minted it.
void CloudWriteSessionCookie()
{
    if (gCloudRefreshToken.empty()) return;
    std::string path = UserHomeDir() + "/.war-chaos-session";
    std::ofstream file(path, std::ios::trunc);
    if (file) file << "WC2 " << DeviceFingerprint() << "\n" << gCloudRefreshToken << "\n";
}

std::string CloudReadSessionCookie()
{
    std::string path = UserHomeDir() + "/.war-chaos-session";
    std::ifstream file(path);
    std::string first, token;
    if (file)
    {
        std::getline(file, first);
        std::getline(file, token);
    }
    // Legacy single-line cookies and foreign-machine cookies are both
    // rejected — the player simply logs in again on this device.
    if (first.rfind("WC2 ", 0) != 0) return "";
    if (first.substr(4) != DeviceFingerprint()) return "";
    return token;
}

void CloudClearSessionCookie()
{
    std::error_code ec;
    std::filesystem::remove(UserHomeDir() + "/.war-chaos-session", ec);
}

// Refresh-token login: exchanges the cookie for a fresh access token.
bool CloudLoginWithRefreshToken(const std::string& refreshToken)
{
    std::string url = std::string(kSupabaseUrl) + "/auth/v1/token?grant_type=refresh_token";
    json body;
    body["refresh_token"] = refreshToken;
    std::string resp = CurlJsonRequest("POST", url, body.dump());
    if (resp.empty()) return false;
    try
    {
        auto value = json::parse(resp);
        gCloudAccessToken = value.value("access_token", std::string{});
        std::string newRefresh = value.value("refresh_token", std::string{});
        if (!newRefresh.empty()) gCloudRefreshToken = newRefresh;
        if (value.contains("user") && value["user"].contains("id"))
        {
            gCloudUserId = value["user"]["id"].get<std::string>();
            if (value["user"].contains("user_metadata") && value["user"]["user_metadata"].is_object()
                && value["user"]["user_metadata"].contains("callsign")
                && value["user"]["user_metadata"]["callsign"].is_string())
            {
                gCloudCallsign = value["user"]["user_metadata"]["callsign"].get<std::string>();
            }
        }
    }
    catch (...) { return false; }
    if (!gCloudAccessToken.empty() && !gCloudUserId.empty())
    {
        gCloudLoggedIn = true;
        CloudWriteSessionCookie();
        return true;
    }
    return false;
}

void CloudSaveProgress(int thunderMetal, unsigned long long unlockedMask, unsigned long long tankMask)
{
    if (!gCloudLoggedIn || gCloudUserId.empty()) return;

    std::string tankUpgrades;
    tankUpgrades.reserve(256);
    for (int i = 0; i < 64; ++i)
        for (int line = 0; line < 4; ++line)
            tankUpgrades += static_cast<char>('0' + g_tankUpgrades[i][line]);

    std::string fighterUpgrades;
    fighterUpgrades.reserve(320);
    for (int i = 0; i < 64; ++i)
        for (int line = 0; line < 5; ++line)
            fighterUpgrades += static_cast<char>('0' + g_fighterUpgrades[i][line]);

    const std::string userId = gCloudUserId;
    const std::string accessToken = gCloudAccessToken;

    // Encode the ordnance stockpile as 6 digits: 3-digit bomb + 3-digit rocket.
    char ordnance[7];
    snprintf(ordnance, sizeof(ordnance), "%03d%03d",
             std::clamp(g_ordnanceBombs, 0, 999), std::clamp(g_ordnanceRockets, 0, 999));

    // Build the patch body with nlohmann::json (correct escaping, no manual string concat).
    // NOTE: is_dev and role are intentionally NOT written here — they are account
    // attributes managed server-side, not player-editable progress.
    // The unlock bitmasks are signed int8 columns: bit 63 (vehicle index 63) makes
    // the unsigned value exceed the int8 range, so the identical bit pattern is
    // sent as a negative signed number. Owner accounts keep their real bitmasks
    // untouched here — the unlock-all is purely client-side.
    const long long signedAircraft = static_cast<long long>(unlockedMask);
    const long long signedTanks = static_cast<long long>(tankMask);
    json patchBody;
    patchBody["thunder_metal"] = thunderMetal;
    patchBody["unlocked_aircraft"] = signedAircraft;
    patchBody["unlocked_tanks"] = signedTanks;
    patchBody["tank_upgrades"] = tankUpgrades;
    patchBody["fighter_upgrades"] = fighterUpgrades;
    if (g_cloudHasOrdnance) patchBody["ordnance"] = ordnance;
    if (g_cloudHasDiamonds)
    {
        patchBody["red_diamonds"] = g_redDiamonds;
        patchBody["custom_vehicles"] = static_cast<long long>(g_customMask);
    }
    if (g_cloudHasTutorial) patchBody["tutorial_done"] = g_tutorialDone;
    std::string patchJson = patchBody.dump();

    std::string patchUrl = std::string(kSupabaseUrl) + "/rest/v1/profiles?id=eq." + userId;

    // Upsert body (used when PATCH matches zero rows, e.g. no profile trigger).
    json upsertBody;
    upsertBody["id"] = userId;
    upsertBody["thunder_metal"] = thunderMetal;
    upsertBody["unlocked_aircraft"] = signedAircraft;
    upsertBody["unlocked_tanks"] = signedTanks;
    upsertBody["tank_upgrades"] = tankUpgrades;
    upsertBody["fighter_upgrades"] = fighterUpgrades;
    if (g_cloudHasOrdnance) upsertBody["ordnance"] = ordnance;
    if (g_cloudHasTutorial) upsertBody["tutorial_done"] = g_tutorialDone;
    std::string upsertJson = upsertBody.dump();
    std::string upsertUrl = std::string(kSupabaseUrl) + "/rest/v1/profiles";

    std::thread([patchUrl, patchJson, upsertUrl, upsertJson, accessToken]() {
        auto trim = [](const std::string& s) {
            size_t first = s.find_first_not_of(" \t\r\n");
            size_t last = s.find_last_not_of(" \t\r\n");
            return first == std::string::npos ? std::string{} : s.substr(first, last - first + 1);
        };
        std::string response = CurlJsonRequest("PATCH", patchUrl, patchJson, accessToken, "return=representation");
        std::string trimmed = trim(response);
        // A successful PATCH with return=representation answers with a JSON
        // array of updated rows. "[]" means no profile row matched yet (fall
        // back to an upsert); an object like {"code":...} is an error, in which
        // case the upsert retry is harmless and reports its own failure.
        bool updated = !trimmed.empty() && trimmed.front() == '[' && trimmed != "[]";
        if (!updated)
        {
            std::string upsertResponse = CurlJsonRequest("POST", upsertUrl, upsertJson, accessToken,
                                                         "resolution=merge-duplicates,return=representation");
            std::string upsertTrimmed = trim(upsertResponse);
            bool upserted = !upsertTrimmed.empty() && upsertTrimmed.front() == '[';
            if (!upserted)
            {
                fprintf(stderr, "[cloud] save failed: %s\n", upsertResponse.c_str());
            }
        }
    }).detach();
}

Vector3 g_cameraPosition = {0.0f, 0.0f, 0.0f};
Shader g_worldShader = {};
int g_tankNetLocalId = 0;
bool g_tankNetActive = false;
int g_locDetailAmount = -1;
int g_locGroundAdjust = -1;
int g_locRimBoost = -1;
int g_locTankCamo = -1;
int g_locCamoParams = -1;
int g_locCamoA = -1;
int g_locCamoB = -1;
int g_locCamoC = -1;
int g_locCamoFrame = -1;
int g_locTreadActive = -1;
int g_locUvOffL = -1;
int g_locUvOffR = -1;

TankKillAnalysis g_killAnalysis;
std::vector<Airfield>* gAirfields = nullptr;
std::vector<TankObstacle>* gTankObstacles = nullptr;
int g_dbgTankShotsFired = 0;
int g_dbgTankHits = 0;
int g_dbgAllyPens = 0;
int g_dbgEnemyPens = 0;
int g_dbgAllyRicos = 0;
int g_dbgEnemyRicos = 0;
int g_dbgAllyHits = 0;
int g_dbgEnemyHits = 0;
int g_dbgAllyShots = 0;
int g_dbgEnemyShots = 0;
int g_dbgTankPens = 0;
int g_dbgTankRicochets = 0;
int g_dbgTankTracks = 0;
int g_enemyNationPick = -1;
int g_ffaMode = 0;
int g_enemyTierOffset = 0;   // 0 equal, -1 weaker, -2 much weaker


const AircraftSpec& GetAircraftSpec(int index)
{
    return kAircraftSpecs[std::clamp(index, 0, kAircraftSpecCount - 1)];
}



const char* GetNationName(Nation nation)
{
    switch (nation)
    {
        case Nation::Britain: return "BRITAIN";
        case Nation::UnitedStates: return "USA";
        case Nation::SovietUnion: return "USSR";
        case Nation::Axis: return "AXIS";
        default: return "UNKNOWN";
    }
}



float RandomFloat(float minimum, float maximum)
{
    return minimum + (maximum - minimum)*static_cast<float>(GetRandomValue(0, 10000))/10000.0f;
}



// ---------------------------------------------------------------------------
// Terrain height field. Rolling pasture hills across the 50 km map, flattened
// analytically around every airfield strip, town and the central battlefield
// so runways, buildings and the tank brawl keep the flat ground they were
// authored for. The function is pure and deterministic — the render mesh,
// aircraft crash logic, tank driving and shell impacts all sample the exact
// same ground truth.
// ---------------------------------------------------------------------------
namespace
{
// Precision-stable lattice hash — same family as the world shader's hash2.
inline float TerrainHash(int ix, int iz)
{
    unsigned h = static_cast<unsigned>(ix)*0x8da6b343u ^ static_cast<unsigned>(iz)*0xd8163841u;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFF)/static_cast<float>(0xFFFFFF);
}

inline float TerrainSmoothNoise(float x, float z, float wavelength)
{
    float gx = x/wavelength;
    float gz = z/wavelength;
    int ix = static_cast<int>(floorf(gx));
    int iz = static_cast<int>(floorf(gz));
    float fx = gx - ix;
    float fz = gz - iz;
    fx = fx*fx*(3.0f - 2.0f*fx);
    fz = fz*fz*(3.0f - 2.0f*fz);
    float a = TerrainHash(ix, iz);
    float b = TerrainHash(ix + 1, iz);
    float c = TerrainHash(ix, iz + 1);
    float d = TerrainHash(ix + 1, iz + 1);
    return (a + (b - a)*fx) + ((c + (d - c)*fx) - (a + (b - a)*fx))*fz - 0.5f;
}

struct FlattenSpot { float x, z, inner, outer; };

// Inner radius is genuinely flat; height fades in smoothly out to the outer
// radius. Central strip + tank battlefield first, then the dispersal strips,
// then the town grids — matching the layout in CreateTerrainVisuals.
constexpr FlattenSpot kFlattenSpots[] = {
    {0.0f, 250.0f, 1500.0f, 2600.0f},        // home strip + tank battlefield
    {-6800.0f, -5200.0f, 950.0f, 1700.0f},
    {7200.0f, 6400.0f, 950.0f, 1700.0f},
    {300.0f, 11200.0f, 950.0f, 1700.0f},
    {-4200.0f, -3600.0f, 320.0f, 720.0f},    // towns
    {4800.0f, -6800.0f, 320.0f, 720.0f},
    {-7600.0f, 5200.0f, 320.0f, 720.0f},
    {8100.0f, 3200.0f, 320.0f, 720.0f},
    {-1600.0f, 9400.0f, 320.0f, 720.0f},
    {2400.0f, -10800.0f, 320.0f, 720.0f},
    {-14500.0f, -8200.0f, 320.0f, 720.0f},
    {13600.0f, 11800.0f, 320.0f, 720.0f},
};
} // namespace

// Lakes: a handful of quiet pasture ponds well clear of every strip, town
// and the tank arena. The terrain dips into a basin at each one and a flat
// water disc sits partway down the dip, so the shoreline writes itself from
// the same analytic field the physics uses.
const LakeInfo kLakes[] = {
    { 4200.0f, -6800.0f, 420.0f, 7.0f, 0.0f},
    {-5200.0f,  8600.0f, 360.0f, 6.0f, 0.0f},
    { 9800.0f,  2400.0f, 480.0f, 8.0f, 0.0f},
    {-9800.0f, -8400.0f, 400.0f, 6.5f, 0.0f},
};
constexpr int kLakeCount = sizeof(kLakes)/sizeof(kLakes[0]);

int GetLakeCount()
{
    return kLakeCount;
}

const LakeInfo* GetLake(int index)
{
    if (index < 0 || index >= kLakeCount) return nullptr;
    return &kLakes[index];
}

// Height of the terrain WITHOUT the lake basins — the waterline sits a fixed
// depth below this at the lake centre, so the shoreline lands partway down
// each basin wall wherever the surrounding pasture happens to sit.
static float TerrainBaseHeight(float x, float z)
{
    float h = TerrainSmoothNoise(x, z, 3400.0f)*34.0f
            + TerrainSmoothNoise(x + 7919.0f, z + 3111.0f, 1300.0f)*11.0f
            + TerrainSmoothNoise(x + 5177.0f, z + 9013.0f, 420.0f)*2.4f;
    return h;
}

float LakeWaterLevel(int index)
{
    const LakeInfo* lake = GetLake(index);
    if (!lake) return 0.0f;
    return TerrainBaseHeight(lake->x, lake->z) - lake->depth*0.42f;
}

float TerrainHeight(float x, float z)
{
    // Rolling hills: long swells at 3.4 km plus shorter undulation at 1.3 km
    // and a whisper of 420m texture. Amplitudes stay modest — this is
    // pasture, not mountains — but the swells are tall enough to hide a tank
    // behind a crest and to make the horizon genuinely uneven.
    float h = TerrainSmoothNoise(x, z, 3400.0f)*34.0f
            + TerrainSmoothNoise(x + 7919.0f, z + 3111.0f, 1300.0f)*11.0f
            + TerrainSmoothNoise(x + 5177.0f, z + 9013.0f, 420.0f)*2.4f;

    // Lake basins: a smooth bowl carved before the flattening masks, so the
    // waterline reads as a natural shoreline all the way around.
    for (int li = 0; li < kLakeCount; ++li)
    {
        const LakeInfo& lake = kLakes[li];
        float dx = x - lake.x;
        float dz = z - lake.z;
        float dist = sqrtf(dx*dx + dz*dz);
        if (dist < lake.radius)
        {
            float t = dist/lake.radius;
            t = 1.0f - t*t*(3.0f - 2.0f*t);
            h -= lake.depth*t;
        }
    }

    // Tame the field near the map centre so the home strip region is gentle
    // even before the hard flattening masks.
    float flatten = 1.0f;
    for (const FlattenSpot& spot : kFlattenSpots)
    {
        float dx = x - spot.x;
        float dz = z - spot.z;
        float dist = sqrtf(dx*dx + dz*dz);
        if (dist < spot.outer)
        {
            float t = dist <= spot.inner ? 0.0f : (dist - spot.inner)/(spot.outer - spot.inner);
            t = t*t*(3.0f - 2.0f*t);
            flatten = std::min(flatten, t);
        }
    }
    return h*flatten;
}

float TerrainHeightSlope(float x, float z, Vector3* outNormal)
{
    float h = TerrainHeight(x, z);
    if (outNormal)
    {
        constexpr float eps = 2.5f;
        float hx = TerrainHeight(x + eps, z) - TerrainHeight(x - eps, z);
        float hz = TerrainHeight(x, z + eps) - TerrainHeight(x, z - eps);
        Vector3 n = {-hx/(2.0f*eps), 1.0f, -hz/(2.0f*eps)};
        *outNormal = Vector3Normalize(n);
    }
    return h;
}



float ClampUnit(float value)
{
    return std::clamp(value, -1.0f, 1.0f);
}



Vector3 SafeNormalize(Vector3 value, Vector3 fallback)
{
    float length = Vector3Length(value);
    if (length < 0.0001f) return fallback;
    return value/length;
}



Vector3 RandomVector(float magnitude)
{
    return {
        RandomFloat(-magnitude, magnitude),
        RandomFloat(-magnitude, magnitude),
        RandomFloat(-magnitude, magnitude)
    };
}



Vector3 LocalToWorld(const Aircraft& aircraft, Vector3 local)
{
    return aircraft.position + Vector3RotateByQuaternion(local, aircraft.orientation);
}



// Missile-era aircraft carry two distinct weapons. Short-range missiles are
// agile dogfight weapons with the seeker performance written in the spec table.
// Long-range missiles reach roughly twice as far and hit harder, but turn
// poorly and need a radar contact to lock. Early missile jets (tier 8) only
// have the short-range kind; radar missiles appear from tier 9 onward.
void GetMissileLoadout(const AircraftSpec& spec, int& shortRange, int& longRange)
{
    int total = spec.armament.missileCount;
    if (total <= 0)
    {
        shortRange = 0;
        longRange = 0;
        return;
    }
    if (spec.tier <= 8)
    {
        shortRange = total;
        longRange = 0;
        return;
    }
    longRange = static_cast<int>(total*0.4f + 0.5f);
    shortRange = total - longRange;
}



// Fighter radar appears with the transonic generation and improves every era.
// WW2 and early jets rely on the Mk 1 eyeball: no radar scope at all.
float GetRadarRange(const AircraftSpec& spec)
{
    constexpr float ranges[] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                6000.0f, 8500.0f, 11000.0f, 14500.0f, 18000.0f, 22000.0f, 27000.0f, 33000.0f, 38000.0f, 45000.0f};
    return ranges[std::clamp(spec.tier, 1, 16) - 1];
}



// Stealth shrinks the detection envelope: fifth-generation aircraft are much
// harder to see, and the 2040 concepts harder still.
float GetRadarDetectionRange(float radarRange, const AircraftSpec& targetSpec)
{
    if (targetSpec.tier >= 14) return radarRange*0.45f;
    if (targetSpec.tier >= 12) return radarRange*0.6f;
    return radarRange;
}



// Only the explicit 2040-era concepts carry projected energy shielding. The
// capacity is deliberately simple and readable: one gun hit costs one point,
// one missile costs thirty, so the bubble absorbs two missiles or sixty guns.
bool HasEnergyShield(const AircraftSpec& spec)
{
    return spec.year >= 2040;
}



float GetAircraftShieldMax(const AircraftSpec& spec)
{
    return HasEnergyShield(spec) ? kEnergyShieldMax : 0.0f;
}



void ResetAircraft(Aircraft& aircraft, Vector3 position, float yaw, bool player, int id, int faction, int specIndex)
{
    aircraft = Aircraft{};
    aircraft.id = id;
    aircraft.faction = faction;
    aircraft.specIndex = specIndex;
    aircraft.player = player;
    aircraft.bankCommand = player;
    aircraft.position = position;
    aircraft.orientation = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yaw);
    aircraft.velocity = Vector3RotateByQuaternion({0.0f, 0.0f, -1.0f}, aircraft.orientation)*(95.0f*GetAircraftSpec(specIndex).speedFactor);
    aircraft.throttle = player ? 0.8f : 0.95f;
    aircraft.controls.throttle = aircraft.throttle;
    int shortLoadout = 0;
    int longLoadout = 0;
    GetMissileLoadout(GetAircraftSpec(specIndex), shortLoadout, longLoadout);
    aircraft.missilesShort = shortLoadout;
    aircraft.missilesLong = longLoadout;
    // Jets carry flare countermeasures; piston aircraft predate them.
    aircraft.flaresRemaining = GetAircraftSpec(specIndex).propulsion == PropulsionType::Jet ? 24 : 0;
    // Countermeasures/Avionics upgrade (fighter_upgrades line 3) adds flares.
    if (player)
        aircraft.flaresRemaining += 8*g_fighterUpgrades[AircraftUnlockBit(specIndex)][3];
    if (HasEnergyShield(GetAircraftSpec(specIndex)))
    {
        // Countermeasures/avionics investment hardens the emitter grid:
        // +25% capacity per line-3 level (60 base -> 105 fully upgraded).
        float cap = kEnergyShieldMax;
        if (player) cap *= 1.0f + 0.25f*static_cast<float>(g_fighterUpgrades[AircraftUnlockBit(specIndex)][3]);
        // Dedicated shield line (line 4): +10% emitter capacity per level,
        // stacking multiplicatively with the avionics hardening above.
        if (player) cap *= 1.0f + 0.10f*static_cast<float>(g_fighterUpgrades[AircraftUnlockBit(specIndex)][4]);
        aircraft.shieldMax = cap;
        aircraft.shield = cap;
    }
    aircraft.missileCooldown = player ? 0.0f : RandomFloat(9.0f, 16.0f);
    aircraft.aiPhase = RandomFloat(0.0f, 10.0f);
    aircraft.aiSkill = RandomFloat(0.55f, 0.9f);
}



bool SegmentSphere(Vector3 start, Vector3 end, Vector3 center, float radius, float& hitT)
{
    Vector3 segment = end - start;
    Vector3 offset = start - center;
    float a = Vector3DotProduct(segment, segment);
    float b = 2.0f*Vector3DotProduct(offset, segment);
    float c = Vector3DotProduct(offset, offset) - radius*radius;
    float discriminant = b*b - 4.0f*a*c;

    if (discriminant < 0.0f || a <= 0.00001f) return false;

    float root = sqrtf(discriminant);
    float t = (-b - root)/(2.0f*a);
    if (t < 0.0f) t = (-b + root)/(2.0f*a);
    if (t < 0.0f || t > 1.0f) return false;

    hitT = t;
    return true;
}



const TankSpec& GetTankSpec(int index)
{
    return kTankSpecs[std::clamp(index, 0, kTankSpecCount - 1)];
}



// Per-nation contiguous blocks, same layout as the aircraft trees.
int GetTankNationBase(Nation nation)
{
    // Count how many tanks belong to nations ordered before this one.
    int base = 0;
    int order[4] = {static_cast<int>(Nation::Britain), static_cast<int>(Nation::UnitedStates), static_cast<int>(Nation::SovietUnion), static_cast<int>(Nation::Axis)};
    for (int o = 0; o < 4; ++o)
    {
        if (order[o] == static_cast<int>(nation)) break;
        for (int i = 0; i < kTankSpecCount; ++i)
        {
            if (static_cast<int>(kTankSpecs[i].nation) == order[o]) ++base;
        }
    }
    return base;
}



int GetTankNationCount(Nation nation)
{
    int count = 0;
    for (int i = 0; i < kTankSpecCount; ++i)
    {
        if (kTankSpecs[i].nation == nation) ++count;
    }
    return count;
}



int GetTankUnlockCost(const TankSpec& spec)
{
    // Armour is cheaper to research than aircraft: the tree is short.
    constexpr int tierCosts[] = {0, 25000, 60000, 110000, 175000, 260000, 380000, 480000,
                                 600000, 740000, 900000, 1100000, 1350000, 1650000, 2000000, 2400000,
                                 2900000, 3500000, 4200000, 5000000};
    return tierCosts[std::clamp(spec.tier, 1, 20) - 1];
}



Vector3 TankHullForward(float yaw)
{
    return {sinf(yaw), 0.0f, cosf(yaw)};
}



void ResetTank(Tank& tank, Vector3 position, float yaw, bool player, int id, int faction, int specIndex)
{
    tank = Tank{};
    tank.position = position;
    tank.hullYaw = yaw;
    tank.prevHullYaw = yaw;
    tank.turretYaw = yaw;
    tank.aimYaw = yaw;
    tank.player = player;
    tank.id = id;
    tank.faction = faction;
    tank.specIndex = specIndex;
    tank.hitpoints = GetTankSpec(specIndex).hitpoints;
    tank.aiWobble = RandomFloat(0.0f, 10.0f);
    tank.aiFireTimer = RandomFloat(2.5f, 5.5f);
    if (player)
    {
        tank.upArmor = g_tankUpgrades[TankUnlockBit(specIndex)][0];
        tank.upShells = g_tankUpgrades[TankUnlockBit(specIndex)][1];
        tank.upCrew = g_tankUpgrades[TankUnlockBit(specIndex)][2];
        tank.upCamo = g_tankUpgrades[TankUnlockBit(specIndex)][3];
        if (tank.upCrew >= 3) tank.crew = 6;   // elite crews field a spare man
    }
}



// Transform a world-space vector into the hull frame: x = right, z = forward.
void TankWorldToHull(const Tank& tank, Vector3 world, float& outX, float& outZ)
{
    float cs = cosf(tank.hullYaw);
    float sn = sinf(tank.hullYaw);
    outX = world.x*cs - world.z*sn;
    outZ = world.x*sn + world.z*cs;
}



void GetShellStats(const TankGunSpec& gun, TankShellType type, float& pen, float& damage, float& velocity)
{
    switch (type)
    {
        case TankShellType::APCR:
            pen = gun.penetration*1.42f;
            damage = gun.damage*0.68f;
            velocity = gun.muzzleVelocity*1.15f;
            break;
        case TankShellType::HE:
            pen = gun.penetration*0.35f;
            damage = gun.damage*1.9f;
            velocity = gun.muzzleVelocity*0.85f;
            break;
        default:
            pen = gun.penetration;
            damage = gun.damage;
            velocity = gun.muzzleVelocity;
            break;
    }
}



const char* GetShellTypeName(TankShellType type)
{
    switch (type)
    {
        case TankShellType::APCR: return "APCR";
        case TankShellType::HE: return "HE";
        default: return "AP";
    }
}



// Penetration decay with distance, shared as well.
float PenetrationAtRange(float penetration, float hitDistance)
{
    return penetration*(1.0f - std::clamp(hitDistance/2500.0f, 0.0f, 1.0f)*0.45f);
}




Color GetTankNationColor(Nation nation)
{
    switch (nation)
    {
        case Nation::Britain: return {104, 92, 60, 255};    // bronze green khaki
        case Nation::UnitedStates: return {78, 88, 52, 255}; // olive drab
        case Nation::SovietUnion: return {66, 86, 54, 255};  // 4BO green
        case Nation::Axis: return {96, 100, 106, 255};       // panzer grey
        default: return {90, 90, 90, 255};
    }
}



// Nation camo tones: the base coat plus a disruptive overprint colour.
void GetTankCamo(Nation nation, Color& base, Color& disruptive)
{
    switch (nation)
    {
        case Nation::Britain:      base = {74, 84, 48, 255};  disruptive = {46, 52, 38, 255}; break;  // bronze green + dark
        case Nation::UnitedStates: base = {70, 78, 46, 255};  disruptive = {44, 48, 34, 255}; break;  // olive drab
        case Nation::SovietUnion:  base = {58, 84, 36, 255};  disruptive = {38, 54, 30, 255}; break;  // 4BO green
        default:                   base = {122, 100, 62, 255}; disruptive = {64, 74, 44, 255}; break;  // dunkelgelb dark yellow + green
    }
}



// Thunder Metal is the single currency: every hit, kill and assist in combat
// awards exactly one. Aircraft are researched by spending it, with costs
// climbing sharply across the eras.
int GetAircraftUnlockCost(const AircraftSpec& spec)
{
    constexpr int tierCosts[] = {0, 15000, 35000, 65000, 100000, 145000, 200000, 270000, 360000, 480000, 630000, 820000, 1050000, 1320000, 1600000, 1950000, 2300000, 2700000, 3150000, 3650000};
    int tier = std::clamp(spec.tier, 1, 20);
    return tierCosts[tier - 1];
}



bool IsAircraftUnlocked(int specIndex, unsigned long long unlockedMask)
{
    // Custom vehicles answer to the Red Diamond mask, never to research.
    if (IsCustomVehicle(specIndex))
        return DeveloperUnlockAll() || (g_customMask & (1ULL << (specIndex - kCustomSpecBase))) != 0;
    if (DeveloperUnlockAll()) return true;
    if (GetAircraftSpec(specIndex).tier == 1) return true;
    return (unlockedMask & (1ULL << AircraftUnlockBit(specIndex))) != 0;
}



// Future-generation tanks share the unlock bit of their nation's tier-16
// linehead, mirroring the aircraft variant families: the 64-bit progression
// mask stays save-compatible while the roster grows past it.
int TankUnlockBit(int specIndex)
{
    // The 1939 insertion pushed the classic block past 64 machines, so bits
    // can no longer be raw indices — a u64 mask has exactly 64 bits. Tier-1
    // starters are always unlocked and never consulted, so their bit slots
    // are skipped over: bit = index minus the tier-1 machines before it.
    // That keeps the whole classic block inside bits 0-59, leaving 60-63
    // spare for future generations.
    if (specIndex < 68)
    {
        int bit = specIndex;
        for (int i = 0; i < specIndex; ++i)
            if (GetTankSpec(i).tier == 1) --bit;
        return bit;
    }
    const TankSpec& spec = GetTankSpec(specIndex);
    for (int i = 0; i < 68; ++i)
    {
        const TankSpec& candidate = GetTankSpec(i);
        if (candidate.nation == spec.nation && candidate.tier == 16) return TankUnlockBit(i);
    }
    return 0;
}

// v1 saves keyed bits directly to table indices. The four 1939 starters
// shifted every index inside the classic block; this remap carries the old
// mask forward bit by bit. Insertion positions in v2 indexing are the nation
// heads: 0 (Britain), 17 (USA), 34 (Soviet Union), 51 (Axis).
unsigned long long RemapTankMaskV1toV2(unsigned long long oldMask)
{
    unsigned long long out = 0;
    constexpr int heads[] = {0, 17, 34, 51};
    for (int ni = 0; ni < 68; ++ni)
    {
        if (GetTankSpec(ni).tier == 1) continue;
        int inserts = 0;
        for (int pos : heads) if (ni >= pos) ++inserts;
        int oi = ni - inserts;
        if (oi >= 0 && oi < 64 && (oldMask & (1ULL << oi)))
            out |= (1ULL << TankUnlockBit(ni));
    }
    return out;
}

bool IsTankUnlocked(int specIndex, unsigned long long tankMask)
{
    if (DeveloperUnlockAll()) return true;
    // Premium tanks are pure Red Diamond purchases — never researchable.
    if (IsPremiumTank(specIndex))
        return (g_customMask & (1ULL << (8 + specIndex - kPremiumTankBase))) != 0;
    if (GetTankSpec(specIndex).tier == 1) return true;
    return (tankMask & (1ULL << TankUnlockBit(specIndex))) != 0;
}



unsigned char g_tankUpgrades[64][4] = {};

unsigned char g_fighterUpgrades[64][5] = {};
float g_missileInboundTimer = 0.0f;
float g_lockOnExposure = 0.0f;
float g_gearToggleFlash = 0.0f;
float g_ejectSequence = 0.0f;
int g_rescueOutcome = 0;

// Upgrade costs scale with machine tier and level — endgame machines demand
// endgame earnings. Level 1 is cheap enough to taste, level 3 is an investment.
int GetTankUpgradeCost(int specIndex, int line)
{
    int level = g_tankUpgrades[TankUnlockBit(specIndex)][line];
    if (level >= 3) return 0;   // maxed
    int tier = GetTankSpec(specIndex).tier;
    static const int base[4] = {1200, 1600, 900, 700};
    return base[line]*(level + 1)*tier;
}

// Fighter upgrade costs mirror the tank system but scale with aircraft tier.
int GetFighterUpgradeCost(int specIndex, int line)
{
    int level = g_fighterUpgrades[AircraftUnlockBit(specIndex)][line];
    if (level >= 3) return 0;   // maxed
    int tier = GetAircraftSpec(specIndex).tier;
    static const int base[5] = {1000, 1400, 900, 800, 1100};
    return base[line]*(level + 1)*tier;
}

void LoadProgress(int& thunderMetal, unsigned long long& unlockedMask, unsigned long long& tankMask)
{
    thunderMetal = 0;
    unlockedMask = 0;
    tankMask = 0;
    int saveVersion = 0;

    // If logged into a cloud account, try the cloud save first.
    if (gCloudLoggedIn && !gCloudUserId.empty())
    {
        CloudLoadProgress(thunderMetal, unlockedMask, tankMask);
    }

    // Fall back to / merge with the local save file.
    std::ifstream file(GetSaveFilePath());
    std::string line;
    while (std::getline(file, line))
    {
        if (line.rfind("thunder_metal=", 0) == 0) thunderMetal = std::max(0, std::atoi(line.c_str() + 14));
        if (line.rfind("unlocked=", 0) == 0) unlockedMask = std::strtoull(line.c_str() + 9, nullptr, 10);
        if (line.rfind("unlocked_tanks=", 0) == 0) tankMask = std::strtoull(line.c_str() + 15, nullptr, 10);
        if (line.rfind("tank_upgrades=", 0) == 0)
        {
            const char* p = line.c_str() + 14;
            for (int i = 0; i < 64*4 && p[i] != 0 && p[i] != '\n'; ++i)
                g_tankUpgrades[i/4][i%4] = static_cast<unsigned char>(std::min(3, p[i] - '0'));
        }
        if (line.rfind("fighter_upgrades=", 0) == 0)
        {
            const char* p = line.c_str() + 17;
            // Legacy saves carry 256 digits (4 lines per aircraft); current
            // saves carry 320 (5 lines, the fifth being shield capacity).
            // Width detection keeps old progress exactly where it was.
            int digits = 0;
            while (p[digits] != 0 && p[digits] != '\n' && p[digits] != '\r') ++digits;
            int width = (digits >= 64*5) ? 5 : 4;
            for (int i = 0; i < 64*width && p[i] != 0 && p[i] != '\n'; ++i)
                g_fighterUpgrades[i/width][i%width] = static_cast<unsigned char>(std::min(3, p[i] - '0'));
        }
        if (line.rfind("language=", 0) == 0) WcSetLanguage(std::clamp(std::atoi(line.c_str() + 9), 0, WC_LANG_COUNT - 1));
        if (line.rfind("ordnance=", 0) == 0)
        {
            int bombs = 0, rockets = 0;
            if (sscanf(line.c_str() + 9, "%d,%d", &bombs, &rockets) == 2)
            {
                g_ordnanceBombs = std::clamp(bombs, 0, 999);
                g_ordnanceRockets = std::clamp(rockets, 0, 999);
            }
        }
        if (line.rfind("tutorial_done=", 0) == 0) g_tutorialDone = std::atoi(line.c_str() + 14) != 0;
        if (line.rfind("save_version=", 0) == 0) saveVersion = std::atoi(line.c_str() + 13);
        if (line.rfind("red_diamonds=", 0) == 0) g_redDiamonds = std::max(0, std::atoi(line.c_str() + 13));
        if (line.rfind("custom_vehicles=", 0) == 0) g_customMask = std::strtoull(line.c_str() + 16, nullptr, 10);
    }
    // v1 saves keyed tank unlock bits to table indices directly — remap them
    // across the 1939 insertion exactly once.
    if (saveVersion < 2 && tankMask != 0)
        tankMask = RemapTankMaskV1toV2(tankMask);
}



void SaveProgress(int thunderMetal, unsigned long long unlockedMask, unsigned long long tankMask)
{
    // Always write the local save file (backup / offline mode).
    std::ofstream file(GetSaveFilePath(), std::ios::trunc);
    file << "thunder_metal=" << thunderMetal << "\n";
    file << "unlocked=" << unlockedMask << "\n";
    file << "unlocked_tanks=" << tankMask << "\n";
    file << "tank_upgrades=";
    for (int i = 0; i < 64; ++i)
        for (int line = 0; line < 4; ++line)
            file << static_cast<int>(g_tankUpgrades[i][line]);
    file << "\n";
    file << "fighter_upgrades=";
    for (int i = 0; i < 64; ++i)
        for (int line = 0; line < 5; ++line)
            file << static_cast<int>(g_fighterUpgrades[i][line]);
    file << "\n";
    file << "ordnance=" << std::clamp(g_ordnanceBombs, 0, 999) << "," << std::clamp(g_ordnanceRockets, 0, 999) << "\n";
    file << "tutorial_done=" << (g_tutorialDone ? 1 : 0) << "\n";
    file << "save_version=2\n";
    file << "red_diamonds=" << g_redDiamonds << "\n";
    file << "custom_vehicles=" << g_customMask << "\n";
    file << "language=" << WcGetLanguage() << "\n";

    // Also push to Supabase when logged into a cloud account (detached, non-blocking).
    if (gCloudLoggedIn && !gCloudUserId.empty())
    {
        CloudSaveProgress(thunderMetal, unlockedMask, tankMask);
    }
}



Color GetNationInterfaceColor(Nation nation)
{
    switch (nation)
    {
        case Nation::Britain: return {91, 143, 96, 255};
        case Nation::UnitedStates: return {79, 123, 177, 255};
        case Nation::SovietUnion: return {185, 67, 55, 255};
        case Nation::Axis: return {142, 148, 153, 255};
        default: return GRAY;
    }
}




// ---- Floating combat text ----
// Small ring of world-anchored labels. Rate-limited per message text so a
// strafing burst cannot stack forty copies of the same word in one spot.
static std::vector<CombatTextEvent> g_combatTexts;
static std::unordered_map<std::string, float> g_combatTextCooldown;

void AddCombatText(Vector3 position, const char* text, Color color)
{
    if (text == nullptr || text[0] == '\0') return;
    auto it = g_combatTextCooldown.find(text);
    if (it != g_combatTextCooldown.end() && it->second > 0.0f) return;
    g_combatTextCooldown[text] = 0.55f;

    CombatTextEvent event;
    event.position = position;
    strncpy(event.text, text, sizeof(event.text) - 1);
    event.text[sizeof(event.text) - 1] = '\0';
    event.color = color;
    if (g_combatTexts.size() > 24) g_combatTexts.erase(g_combatTexts.begin());
    g_combatTexts.push_back(event);
}

void UpdateCombatTexts(float dt)
{
    for (auto& entry : g_combatTextCooldown)
        entry.second = std::max(0.0f, entry.second - dt);
    for (CombatTextEvent& event : g_combatTexts)
    {
        event.life -= dt;
        event.position.y += dt*7.0f;
    }
    g_combatTexts.erase(std::remove_if(g_combatTexts.begin(), g_combatTexts.end(), [](const CombatTextEvent& event) {
        return event.life <= 0.0f;
    }), g_combatTexts.end());
}

const std::vector<CombatTextEvent>& GetCombatTexts()
{
    return g_combatTexts;
}

// ---------------------------------------------------------------------------
// In-game update check: the launcher cannot reach players who run the game
// binary directly, so the game itself asks the release mirror once at startup
// and surfaces a banner when the mirror carries a newer build. The fetch runs
// on a worker thread — the login screen never blocks on the network.
// ---------------------------------------------------------------------------
#include <thread>
#include <atomic>
#include <mutex>

namespace
{

enum class UpdateProbeState { Idle, Fetching, Current, Outdated, Unreachable };

struct UpdateProbe
{
    std::atomic<UpdateProbeState> state{UpdateProbeState::Idle};
    std::string remoteVersion;
    std::thread worker;
};

UpdateProbe& GetUpdateProbe()
{
    static UpdateProbe probe;
    return probe;
}

int CompareVersionStrings(const std::string& a, const std::string& b)
{
    auto numbers = [](const std::string& version)
    {
        std::vector<unsigned long long> parts;
        unsigned long long value = 0;
        bool inNumber = false;
        for (char c : version)
        {
            if (c >= '0' && c <= '9') { value = value*10 + static_cast<unsigned long long>(c - '0'); inNumber = true; }
            else if (inNumber) { parts.push_back(value); value = 0; inNumber = false; }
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
    return 0;
}

} // namespace

void StartUpdateCheck()
{
    UpdateProbe& probe = GetUpdateProbe();
    UpdateProbeState expected = UpdateProbeState::Idle;
    if (!probe.state.compare_exchange_strong(expected, UpdateProbeState::Fetching)) return;

    probe.worker = std::thread([]()
    {
        UpdateProbe& inner = GetUpdateProbe();
        // Cache-busting query: the Pages CDN keys on the full URL, so a fresh
        // timestamp parameter always reaches the real file rather than a
        // minutes-old edge copy. Pages can lag a push by several minutes, so
        // also read the raw main-branch copy and use whichever is newer.
        const long long stamp = static_cast<long long>(time(nullptr));
        auto fetchBody = [&](const char* base)
        {
            std::string url = std::string(base) + "?t=" + std::to_string(stamp);
            std::string cmd = "curl -fsL --connect-timeout 4 --max-time 10 " + ShellQuote(url.c_str()) + " 2>/dev/null";
            return CurlCapture(cmd);
        };
        auto readVersion = [](const std::string& body)
        {
            try
            {
                auto parsed = json::parse(body);
                return parsed.value("version", std::string{});
            }
            catch (...) { return std::string{}; }
        };
        std::string pagesVersion = readVersion(fetchBody("https://ramzanthamidov-star.github.io/War-chaos/version.json"));
        std::string rawVersion = readVersion(fetchBody("https://raw.githubusercontent.com/ramzanthamidov-star/War-chaos/main/version.json"));
        std::string remote;
        if (!pagesVersion.empty() && !rawVersion.empty())
            remote = CompareVersionStrings(rawVersion, pagesVersion) > 0 ? rawVersion : pagesVersion;
        else
            remote = !rawVersion.empty() ? rawVersion : pagesVersion;
        if (remote.empty())
        {
            inner.state = UpdateProbeState::Unreachable;
            return;
        }
        inner.remoteVersion = remote;
        std::string local = kGameVersion;
        if (!local.empty() && local[0] == 'v') local = local.substr(1);
        inner.state = CompareVersionStrings(remote, local) > 0 ? UpdateProbeState::Outdated : UpdateProbeState::Current;
    });
    probe.worker.detach();
}

// 0 = still checking or unreachable, 1 = up to date, 2 = update available.
int UpdateCheckStatus(std::string& remoteVersionOut)
{
    UpdateProbe& probe = GetUpdateProbe();
    remoteVersionOut = probe.remoteVersion;
    switch (probe.state.load())
    {
        case UpdateProbeState::Current: return 1;
        case UpdateProbeState::Outdated: return 2;
        default: return 0;
    }
}
