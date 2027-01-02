#include "../shared/gamedata.h"
#include <fstream>
#include <cstdio>
#if defined(_WIN32)
#include <process.h>
#else
#include <sys/stat.h>
#endif

float g_rescueFade = 0.0f;
bool g_wcHangarShadowSkip = false;

#if defined(__APPLE__)
extern "C" void MacForceActivation();
static void MacForceActivationSafe() { MacForceActivation(); }
#else
static void MacForceActivationSafe() {}
#endif

// Field-fit text: the part of the input the player is editing is the tail —
// when the string outgrows the box, show its end rather than letting the
// glyphs spill out over the buttons.
std::string FitFieldText(const std::string& text, int fontSize, float width)
{
    if (MeasureText(text.c_str(), fontSize) <= width - 24.0f) return text;
    for (size_t cut = 1; cut < text.size(); ++cut)
    {
        std::string tail = text.substr(cut);
        if (MeasureText(tail.c_str(), fontSize) <= width - 24.0f) return tail;
    }
    return text;
}

// Start the launcher/updater beside the game (or the standard installed copy)
// and leave update installation to it. The game executable cannot replace its
// own image safely on either desktop platform, so handoff is the reliable path.
static bool TryLaunchWarChaosUpdater()
{
    namespace fs = std::filesystem;
    fs::path appDir = fs::path(GetApplicationDirectory());
    std::vector<fs::path> candidates;
#if defined(_WIN32)
    candidates.push_back(appDir / "WarChaosLauncher.exe");
    const char* localAppData = std::getenv("LOCALAPPDATA");
    if (localAppData && localAppData[0])
        candidates.push_back(fs::path(localAppData) / "Programs" / "War Chaos" / "WarChaosLauncher.exe");
#else
    candidates.push_back(appDir / "WarChaosLauncher");
    candidates.push_back(fs::path("/Applications/War Chaos Launcher.app/Contents/MacOS/WarChaosLauncher"));
#endif
    for (const fs::path& launcher : candidates)
    {
        std::string path = launcher.string();
        if (!FileExists(path.c_str())) continue;
#if defined(_WIN32)
        char* argv[] = {const_cast<char*>(path.c_str()), nullptr};
        return _spawnvp(_P_NOWAIT, path.c_str(), argv) != -1;
#else
        chmod(path.c_str(), 0755);
        std::string cmd = ShellQuote(path.c_str()) + " >/dev/null 2>&1 &";
        return std::system(cmd.c_str()) == 0;
#endif
    }
    return false;
}

int main(int argc, char** argv)
{
#ifdef _WIN32
    WsaLifetime wsaLifetime;
#endif
    bool screenshotMode = false;
    bool stationTestMode = false;
    bool flightTestMode = false;
    bool combatTestMode = false;
    bool dogfightTestMode = false;
    bool aiReinforcementTestMode = false;
    bool forceFieldTestMode = false;
    bool chaseViewTestMode = false;
    bool wingTestMode = false;
    bool maneuverTestMode = false;
    bool gunneryTestMode = false;
    bool shieldTestMode = false;
    bool ordnanceTestMode = false;
    bool airfieldDamageTestMode = false;
    bool tutorialTestMode = false;
    bool tutorialFlightOnlyTestMode = false;
    bool rollTestMode = false;
    bool stallTestMode = false;
    bool menuTestMode = false;
    bool loginTestMode = false;
    bool tankMenuTestMode = false;
    bool mpTestMode = false;
    bool nationTestMode = false;
    bool collisionTestMode = false;
    bool debriefTestMode = false;
    bool missileTestMode = false;
    bool lrmTestMode = false;
    bool tankTestMode = false;
    bool trackTestMode = false;
    bool takeoffTestMode = false;
    bool lanHostTestMode = false;
    bool lanJoinTestMode = false;
    bool previewArgument = false;
    std::string lanJoinTestAddress = "127.0.0.1";
    bool aircraftArgumentGiven = false;
    int initialSpecIndex = 0;
    int tankSpecOverride = -1;
    int screenshotCaptureFrame = 180;
    std::string screenshotPath = "prototype-screenshot.png";
    for (int i = 1; i < argc; ++i)
    {
        std::string argument = argv[i];
        if (argument == "--screenshot") screenshotMode = true;
        if (argument == "--flight-test")
        {
            screenshotMode = true;
            flightTestMode = true;
        }
        if (argument.rfind("--join=", 0) == 0)
        {
            lanJoinTestMode = true;
            lanJoinTestAddress = argument.substr(7);
        }
        if (argument == "--host") lanHostTestMode = true;
        if (argument == "--takeoff-test")
        {
            takeoffTestMode = true;
            screenshotMode = true;
        }
        if (argument == "--combat-test")
        {
            screenshotMode = true;
            combatTestMode = true;
        }
        if (argument == "--dogfight-test")
        {
            screenshotMode = true;
            dogfightTestMode = true;
        }
        if (argument == "--ai-reinforcement-test")
        {
            screenshotMode = true;
            aiReinforcementTestMode = true;
        }
        if (argument == "--forcefield-test")
        {
            screenshotMode = true;
            forceFieldTestMode = true;
        }
        if (argument == "--wing-test")
        {
            screenshotMode = true;
            wingTestMode = true;
            chaseViewTestMode = true;
        }
        if (argument == "--chase")
        {
            screenshotMode = true;
            chaseViewTestMode = true;
        }
        if (argument == "--maneuver-test")
        {
            screenshotMode = true;
            maneuverTestMode = true;
        }
        if (argument == "--gunnery-test")
        {
            screenshotMode = true;
            combatTestMode = true;
            gunneryTestMode = true;
        }
        if (argument == "--shield-test")
        {
            screenshotMode = true;
            combatTestMode = true;
            gunneryTestMode = true;
            chaseViewTestMode = true;
            shieldTestMode = true;
        }
        if (argument == "--airfield-damage-test")
            airfieldDamageTestMode = true;
        if (argument == "--ordnance-test")
        {
            screenshotMode = true;
            combatTestMode = true;
            ordnanceTestMode = true;
        }
        if (argument == "--tutorial-test")
        {
            screenshotMode = true;
            tutorialTestMode = true;
            tankTestMode = true;
        }
        if (argument == "--tutorial-flight-test")
        {
            screenshotMode = true;
            tutorialTestMode = true;
            tutorialFlightOnlyTestMode = true;
        }
        if (argument == "--roll-test")
        {
            screenshotMode = true;
            rollTestMode = true;
        }
        if (argument == "--stall-test")
        {
            screenshotMode = true;
            stallTestMode = true;
        }
        if (argument == "--menu-test")
        {
            screenshotMode = true;
            menuTestMode = true;
        }
        if (argument == "--preview-mode") previewArgument = true;
        if (argument == "--login-test")
        {
            screenshotMode = true;
            loginTestMode = true;
        }
        if (argument == "--mp-test")
        {
            mpTestMode = true;
            tankMenuTestMode = true;
        }
        if (argument == "--tank-menu-test")
        {
            screenshotMode = true;
            tankMenuTestMode = true;
        }
        if (argument == "--nation-test")
        {
            screenshotMode = true;
            nationTestMode = true;
        }
        if (argument == "--collision-test")
        {
            screenshotMode = true;
            collisionTestMode = true;
        }
        if (argument == "--debrief-test")
        {
            screenshotMode = true;
            debriefTestMode = true;
        }
        if (argument == "--missile-test")
        {
            screenshotMode = true;
            missileTestMode = true;
        }
        if (argument == "--tank-test")
        {
            screenshotMode = true;
            tankTestMode = true;
        }
        if (argument == "--track-test")
        {
            screenshotMode = true;
            tankTestMode = true;
            trackTestMode = true;
        }
        if (argument == "--lrm-test")
        {
            screenshotMode = true;
            missileTestMode = true;
            lrmTestMode = true;
        }
        if (argument.rfind("--screenshot=", 0) == 0)
        {
            screenshotMode = true;
            screenshotPath = argument.substr(13);
        }
        if (argument == "--station-test") stationTestMode = true;
        if (argument.rfind("--lang=", 0) == 0) WcSetLanguage(std::clamp(atoi(argument.substr(7).c_str()), 0, WC_LANG_COUNT - 1));
        if (argument.rfind("--screenshot-frame=", 0) == 0)
        {
            screenshotCaptureFrame = std::max(1, atoi(argument.substr(19).c_str()));
        }
        if (argument.rfind("--aircraft=", 0) == 0)
        {
            aircraftArgumentGiven = true;
            initialSpecIndex = std::clamp(atoi(argument.substr(11).c_str()), 0, kAircraftSpecCount - 1);
        }
        if (argument.rfind("--tank-spec=", 0) == 0)
        {
            tankSpecOverride = std::clamp(atoi(argument.substr(12).c_str()), 0, kTankSpecCount - 1);
        }
    }
    if (stationTestMode && !aircraftArgumentGiven) initialSpecIndex = 13;
    if (missileTestMode && !aircraftArgumentGiven)
    {
        for (int i = 0; i < kAircraftSpecCount; ++i)
        {
            bool usable = lrmTestMode ? (GetAircraftSpec(i).armament.missileCount > 0 && GetAircraftSpec(i).tier >= 9)
                                      : GetAircraftSpec(i).armament.missileCount > 0;
            if (usable)
            {
                initialSpecIndex = i;
                break;
            }
        }
    }

    int screenshotFrame = 0;

    constexpr int initialWidth = 1440;
    constexpr int initialHeight = 900;

    unsigned int windowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE;
    if (screenshotMode) windowFlags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(windowFlags);
    // Launcher handshake: a cold double-click start shows the door instead of
    // the game. Test harnesses bypass — they are developer instruments, and
    // the token file simply not existing yet (pre-launcher installs) is a
    // grace case during the transition.
    const bool harnessMode = menuTestMode || stationTestMode || ordnanceTestMode || shieldTestMode
        || tankTestMode || takeoffTestMode || flightTestMode || screenshotMode
        || mpTestMode || tankMenuTestMode || loginTestMode || nationTestMode || collisionTestMode
        || debriefTestMode || missileTestMode || lrmTestMode || trackTestMode || combatTestMode
        || dogfightTestMode || wingTestMode || chaseViewTestMode || maneuverTestMode || gunneryTestMode
        || airfieldDamageTestMode || tutorialTestMode || tutorialFlightOnlyTestMode || rollTestMode
        || stallTestMode || lanHostTestMode || lanJoinTestMode;
    if (!harnessMode)
    {
        bool tokenOk = false;
        std::string tokenPath = UserHomeDir() + "/.war-chaos-launch-token";
        std::ifstream tokenFile(tokenPath);
        if (tokenFile)
        {
            long long stamp = 0;
            tokenFile >> stamp;
            long long now = static_cast<long long>(time(nullptr));
            if (stamp > 0 && now - stamp < 30) tokenOk = true;
        }
        if (!tokenOk)
        {
            // One notice frame loop, then out — the player learns the door
            // is the launcher, not a mystery crash.
            InitWindow(980, 560, "War Chaos");
            if (!IsWindowReady())
            {
                fprintf(stderr, "War Chaos: no usable display — window creation failed\n");
                return 1;
            }
            MacForceActivationSafe();
            while (!WindowShouldClose())
            {
                BeginDrawing();
                ClearBackground({10, 10, 12, 255});
                const char* line1 = "WAR CHAOS IS STARTED THROUGH ITS LAUNCHER";
                const char* line2 = "open War Chaos Launcher and press PLAY";
                DrawText(line1, 980/2 - MeasureText(line1, 26)/2, 220, 26, GOLD);
                DrawText(line2, 980/2 - MeasureText(line2, 18)/2, 270, 18, RAYWHITE);
                EndDrawing();
                if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER)) break;
            }
            CloseWindow();
            return 0;
        }
        // Consume the token so it cannot be replayed forever.
        std::remove(tokenPath.c_str());
    }

    InitWindow(initialWidth, initialHeight, "War Chaos");
    if (!IsWindowReady())
    {
        // Headless or display-asleep environments leave GLFW without a usable
        // monitor/context — bail cleanly instead of segfaulting in the GL setup.
        fprintf(stderr, "War Chaos: no usable display — window creation failed\n");
        return 1;
    }
    MacForceActivationSafe();
    rlSetClipPlanes(0.5f, 65000.0f);   // the 50 km battlefield needs a real horizon
    SetTargetFPS(60);
    InitPostPipeline();

    GameScreen screen = (screenshotMode && !menuTestMode && !nationTestMode && !tankMenuTestMode && !loginTestMode) ? GameScreen::Combat
        : (menuTestMode ? GameScreen::TechTree
           : (nationTestMode ? GameScreen::NationSelect
              : (tankMenuTestMode ? GameScreen::TankSelect : GameScreen::Login)));
    int selectedSpecIndex = initialSpecIndex;
    int menuNation = initialSpecIndex/kAircraftsPerNation;
    int thunderMetal = 0;
    unsigned long long unlockedMask = 0;
    unsigned long long tankMask = 0;
    LoadProgress(thunderMetal, unlockedMask, tankMask);
    // The launcher's language picker writes a shared file; it is newer than
    // whatever the save carries because the launcher is always the first
    // screen. An explicit --lang argument still wins over everything.
    {
        bool explicitLang = false;
        for (int i = 1; i < argc; ++i)
            if (std::string(argv[i]).rfind("--lang=", 0) == 0) explicitLang = true;
        if (!explicitLang) WcApplySharedLanguage();
    }
    bool armourMode = false;
    bool tankFirstPerson = false;
    bool tankCloseup = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--fp") tankFirstPerson = true;
        if (std::string(argv[i]) == "--closeup") tankCloseup = true;
    }
    int selectedTankRow = 0;
    if (tankSpecOverride >= 0)
    {
        // `--tank-spec=N` doubles as a menu test selector: open the menu on
        // the requested vehicle's nation and highlight its card.
        const TankSpec& overrideSpec = GetTankSpec(tankSpecOverride);
        menuNation = static_cast<int>(overrideSpec.nation);
        if (IsCustomVehicle(tankSpecOverride) && tankSpecOverride >= kPremiumTankBase)
        {
            selectedTankRow = kNationTankTreeSize + (tankSpecOverride - kPremiumTankBase);
        }
        else
        {
            int tree[kNationTankTreeSize];
            GetNationTankTreeIndices(overrideSpec.nation, tree);
            for (int i = 0; i < kNationTankTreeSize; ++i)
            {
                if (tree[i] == tankSpecOverride) { selectedTankRow = i; break; }
            }
        }
    }
    int lobbySpecIndex = 0;
    Nation lobbyNation = Nation::Britain;
    std::vector<Tank> tanks;
    std::vector<TankShell> tankShells;
    float tankWaveTimer = 0.0f;
    float ricochetTimer = 0.0f;
    if (tutorialTestMode) screen = GameScreen::NationSelect;
    if (tankTestMode)
    {
        // Straight into a mid-tier battle: the T-34/85 is the canonical middleweight.
        int testSpec = 0;
        for (int i = 0; i < kTankSpecCount; ++i)
        {
            if (std::string(GetTankSpec(i).name).find("T-34/85") != std::string::npos) testSpec = i;
        }
        if (tankSpecOverride >= 0) testSpec = tankSpecOverride;
        armourMode = true;
        ResetTankScenario(tanks, testSpec, GetTankSpec(testSpec).nation);
    }

    std::vector<TankObstacle> tankObstacles = BuildTankVillage();
    gTankObstacles = &tankObstacles;

    // ---- Login / cloud auth state ----
    std::string loginCallsign;
    std::string loginPassword;

    int callsignCursor = 0;
    int passwordCursor = 0;
    bool callsignFocused = true;
    bool passwordFocused = false;
    int loginMode = 0;   // 0 login, 1 register, 2 recover
    std::string loginEmail;
    bool emailFocused = false;
    int emailCursor = 0;
    if (loginTestMode) { loginCallsign = "TESTPILOT"; loginPassword = "secret123"; loginEmail = "pilot@example.com"; }
    float blinkTimer = 0.0f;
    bool gCloudLoadStarted = false;

    LanSession lan;
    gLanSession = &lan;
    bool lanStartRequested = false;
    bool lanTankStartRequested = false;
    int lastHitShooter = 0;
    int mpResult = 0;
    bool lanChoosingRole = true;
    double lanJoinResendTimer = 0.0;
    double lanLobbyBroadcastTimer = 0.0;
    double lanStateSendTimer = 0.0;
    int sortieMetal = 0;
    int playerHitCount = 0;
    bool progressDirty = false;
    float saveTimer = 0.0f;
    if (screen == GameScreen::Combat) DisableCursor();
    else EnableCursor();
    SetExitKey(KEY_NULL);  // Esc is handled manually: back in menus, quit in combat.

    InitAudioDevice();

    Texture2D particleTexture = CreateParticleTexture();

    // World lighting: sun + hemispheric ambient + distance fog + specular, one
    // shader for everything in the 3D scene — the flat default look is gone.
    Shader worldShader = LoadShader(AppRelativePath("assets/shaders/warchaos.vs").c_str(), AppRelativePath("assets/shaders/warchaos.fs").c_str());
    InitSunShadows();
    int locViewPos = GetShaderLocation(worldShader, "viewPos");
    int locSunDir = GetShaderLocation(worldShader, "sunDir");
    int locSunColor = GetShaderLocation(worldShader, "sunColor");
    int locSkyAmb = GetShaderLocation(worldShader, "skyAmbient");
    int locGroundAmb = GetShaderLocation(worldShader, "groundAmbient");
    int locFogColor = GetShaderLocation(worldShader, "fogColor");
    int locFogDensity = GetShaderLocation(worldShader, "fogDensity");
    int locSpec = GetShaderLocation(worldShader, "specStrength");
    int locGroundAdjust = GetShaderLocation(worldShader, "groundAdjust");
    g_locGroundAdjust = locGroundAdjust;
    g_locRimBoost = GetShaderLocation(worldShader, "rimBoost");
    Vector3 sunDirection = SafeNormalize({0.52f, 0.52f, 0.34f}, {0.0f, 1.0f, 0.0f});
    Vector3 sunCol = {0.60f, 0.52f, 0.40f};
    Vector3 skyAmb = {0.54f, 0.58f, 0.64f};
    Vector3 groundAmb = {0.38f, 0.33f, 0.26f};
    Vector3 fogCol = {0.66f, 0.71f, 0.83f};
    float specStrength = 0.22f;
    float fogDensity = 0.000045f;
    SetShaderValue(worldShader, locSunDir, &sunDirection, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader, locSunColor, &sunCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader, locSkyAmb, &skyAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader, locGroundAmb, &groundAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader, locFogColor, &fogCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader, locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(worldShader, locSpec, &specStrength, SHADER_UNIFORM_FLOAT);
    g_worldShader = worldShader;
    g_locDetailAmount = GetShaderLocation(worldShader, "detailAmount");
    g_locTreadActive = GetShaderLocation(worldShader, "treadActive");
    g_locUvOffL = GetShaderLocation(worldShader, "uvOffL");
    g_locUvOffR = GetShaderLocation(worldShader, "uvOffR");
    g_locTankCamo = GetShaderLocation(worldShader, "tankCamo");
    g_locCamoParams = GetShaderLocation(worldShader, "camoParams");
    g_locCamoA = GetShaderLocation(worldShader, "camoColorA");
    g_locCamoB = GetShaderLocation(worldShader, "camoColorB");
    g_locCamoC = GetShaderLocation(worldShader, "camoColorC");
    g_locCamoFrame = GetShaderLocation(worldShader, "camoFrame");
    {
        float one = 1.0f;
        SetShaderValue(worldShader, locGroundAdjust, &one, SHADER_UNIFORM_FLOAT);
        float rimLow = 0.30f;
        SetShaderValue(worldShader, g_locRimBoost, &rimLow, SHADER_UNIFORM_FLOAT);
        float zero = 0.0f;
        SetShaderValue(worldShader, g_locDetailAmount, &zero, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, g_locTreadActive, &zero, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, g_locUvOffL, &zero, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, g_locUvOffR, &zero, SHADER_UNIFORM_FLOAT);
        if (g_locTankCamo >= 0) SetShaderValue(worldShader, g_locTankCamo, &zero, SHADER_UNIFORM_FLOAT);
        if (g_locCamoFrame >= 0) { float frameZero[4] = {0.0f, 0.0f, 0.0f, 0.0f}; SetShaderValue(worldShader, g_locCamoFrame, frameZero, SHADER_UNIFORM_VEC4); }
    }
    // Space stations draw outside the world-lighting shader. That shader's
    // broad specular/fresnel response is tuned for aircraft and turns the
    // stations' dark plating into a flat white mirror; the straightforward
    // unlit pass preserves the authored naval-blue and hostile red-brown hull
    // colours, while their window strips, runway lights and glowing emitters
    // provide the visual detail in vacuum.
    auto drawSpaceStationsUnlit = [&](bool rebindShadowTexture)
    {
        bool anyStation = false;
        if (gAirfields != nullptr)
        {
            for (const Airfield& field : *gAirfields)
            {
                if (field.position.y >= 100.0f) { anyStation = true; break; }
            }
        }
        if (!anyStation) return;
        EndShaderMode();
        DrawSpaceStations();
        BeginShaderMode(worldShader);
        if (rebindShadowTexture) SunShadowsBindDepthTexture();
    };

    Sound gunSound = CreateGunSound();
    Sound cannonSound = CreateCannonSound();
    Sound machineGunSound = CreateMachineGunSound();
    Sound lockWarningSound = CreateLockWarningSound();
    Sound missileWarningSound = CreateMissileWarningSound();
    Sound explosionSound = CreateExplosionSound();
    Sound engineSound = CreateEngineSound();
    SetSoundVolume(gunSound, 0.22f);
    SetSoundVolume(cannonSound, 0.5f);
    SetSoundVolume(machineGunSound, 0.3f);
    SetSoundVolume(explosionSound, 0.45f);
    SetSoundVolume(engineSound, 0.24f);

    AudioStream musicStream = LoadAudioStream(static_cast<unsigned int>(kMusicSampleRate), 16, 1);
    SetAudioStreamVolume(musicStream, 0.42f);
    PlayAudioStream(musicStream);
    long long musicSamplePosition = 0;

    // Real streamed CC0 music: a brass-and-drums march carries the menus
    // ("Some Militaristic Tune" by Spring Spring, CC0), an orchestral battle
    // score drives combat ("The Final Battle" by skrjablin, CC0). The
    // procedural synth stream above survives as the fallback when the ogg
    // files are not next to the executable.
    Music menuMusic = {};
    Music combatMusic = {};
    bool streamedMusic = false;
    {
        std::string menuPath = AppRelativePath("assets/music/march2.ogg");
        std::string combatPath = AppRelativePath("assets/music/the_final_battle.ogg");
        if (FileExists(menuPath.c_str()) && FileExists(combatPath.c_str()))
        {
            menuMusic = LoadMusicStream(menuPath.c_str());
            combatMusic = LoadMusicStream(combatPath.c_str());
            if (menuMusic.frameCount > 0 && combatMusic.frameCount > 0)
            {
                menuMusic.looping = true;
                combatMusic.looping = true;
                SetMusicVolume(menuMusic, 0.55f);
                SetMusicVolume(combatMusic, 0.4f);
                PlayMusicStream(menuMusic);
                streamedMusic = true;
            }
        }
    }
    bool combatMusicActive = false;

    SetRandomSeed(static_cast<unsigned int>(GetTime()*1000.0));
    StartUpdateCheck();

    bool anyTestMode = flightTestMode || maneuverTestMode || gunneryTestMode || rollTestMode || combatTestMode
        || stallTestMode || dogfightTestMode || collisionTestMode || debriefTestMode || missileTestMode || chaseViewTestMode || wingTestMode || tankTestMode || stationTestMode;

    std::vector<Aircraft> aircraft;
    std::vector<Bullet> bullets;
    std::vector<Missile> missiles;
    std::vector<Flare> flares;
    std::vector<Ordnance> ordnance;
    // Team airfields: [0] is the home strip the player services at, [1] the
    // hostile complex whose destruction wins the battle.
    std::vector<Airfield> airfields(2);
    gAirfields = &airfields;
    std::vector<AirfieldGun> airfieldGuns;
    gAirfieldGuns = &airfieldGuns;
    bool airfieldVictory = false;
    float airfieldVictoryTimer = 0.0f;
    EffectSystem effects;
    if (shieldTestMode && HasEnergyShield(GetAircraftSpec(selectedSpecIndex)))
    {
        // Deterministic accounting probe: visual scatter can make some live-fire
        // rounds miss, so validate the exact two-missile/sixty-bullet contract
        // directly against the damage function before the interactive smoke test.
        Aircraft probe;
        EffectSystem probeEffects;
        ResetAircraft(probe, {0.0f, 1000.0f, 0.0f}, 0.0f, false, 99, 1, selectedSpecIndex);
        int firstDamagingBullet = 0;
        for (int hit = 1; hit <= 70; ++hit)
        {
            ApplyDamage(probe, 0, probe.position, probeEffects, 1.0f, AircraftDamageSource::Bullet);
            if (firstDamagingBullet == 0 && probe.damage.fuselage.integrity < 100.0f) firstDamagingBullet = hit;
        }
        printf("shield-probe guns: firstAirframeDamage=%d shieldAfter70=%.1f\n", firstDamagingBullet, probe.shield);

        ResetAircraft(probe, {0.0f, 1000.0f, 0.0f}, 0.0f, false, 99, 1, selectedSpecIndex);
        int firstDamagingMissile = 0;
        for (int hit = 1; hit <= 3; ++hit)
        {
            ApplyDamage(probe, 0, probe.position, probeEffects, 100.0f, AircraftDamageSource::Missile);
            if (firstDamagingMissile == 0 && probe.damage.fuselage.integrity < 100.0f) firstDamagingMissile = hit;
        }
        printf("shield-probe missiles: firstAirframeDamage=%d shieldAfter3=%.1f\n", firstDamagingMissile, probe.shield);

        ResetAircraft(probe, {0.0f, 1000.0f, 0.0f}, 0.0f, false, 99, 1, selectedSpecIndex);
        ApplyDamage(probe, 0, probe.position, probeEffects, 1.0f, AircraftDamageSource::Bullet);
        ApplyDamage(probe, 0, probe.position, probeEffects, 100.0f, AircraftDamageSource::Missile);
        ApplyDamage(probe, 0, probe.position, probeEffects, 100.0f, AircraftDamageSource::Missile);
        printf("shield-probe mixed-overflow: shield=%.1f hull=%.1f\n", probe.shield, probe.damage.fuselage.integrity);
        probeEffects.particles.clear();
    }
    if (ordnanceTestMode)
    {
        // Deterministic ordnance probe: validates inventory accounting,
        // ballistic fall, ground detonation, blast credit and structural
        // airfield damage without relying on live-fire scatter.
        Sound silentSound = {};
        float probeHitMarker = 0.0f;
        int probeHitCount = 0;
        EffectSystem probeEffects;
        std::vector<Ordnance> probeOrdnance;

        std::vector<Airfield> probeFields(1);
        probeFields[0] = Airfield{{0.0f, 0.0f, 0.0f}, 120.0f, 1000.0f, 1000.0f, 1, false};
        gAirfields = &probeFields;

        // Inventory: releasing one bomb draws exactly one from both the wing
        // and the account stockpile.
        Aircraft carrier;
        ResetAircraft(carrier, {0.0f, 400.0f, -800.0f}, 0.0f, true, 0, 0, 0);
        g_ordnanceBombs = 4;
        g_ordnanceRockets = 6;
        carrier.bombsCarried = 4;
        carrier.rocketsCarried = 6;
        carrier.velocity = {0.0f, 0.0f, 120.0f};
        DropBomb(carrier, probeOrdnance);
        FireRocket(carrier, probeOrdnance);
        printf("ordnance-probe inventory: wingBombs=%d stockBombs=%d wingRockets=%d stockRockets=%d spawned=%d\n",
               carrier.bombsCarried, g_ordnanceBombs, carrier.rocketsCarried, g_ordnanceRockets,
               static_cast<int>(probeOrdnance.size()));

        // A parked target at the impact point validates blast credit and the
        // critical-damage bookkeeping in one blast.
        std::vector<Aircraft> probeTargets(1);
        ResetAircraft(probeTargets[0], {0.0f, 0.0f, 100.0f}, 0.0f, false, 7, 1, 0);
        probeTargets[0].velocity = {0.0f, 0.0f, 0.0f};

        // Steer the bomb onto the target/airfield centre deterministically:
        // overwrite the release velocity with a straight-down dive.
        for (Ordnance& round : probeOrdnance)
        {
            round.position = {0.0f, 300.0f, 100.0f};
            round.previous = round.position;
            round.velocity = round.rocket ? Vector3{0.0f, -260.0f, 0.0f} : Vector3{0.0f, -140.0f, 0.0f};
        }

        float bombStructuralBefore = probeFields[0].hp;
        for (int step = 0; step < 2400 && !probeOrdnance.empty(); ++step)
            UpdateOrdnance(probeOrdnance, probeTargets, probeEffects, 1.0f/60.0f, silentSound, probeHitMarker, probeHitCount);
        printf("ordnance-probe blast: targetHull=%.1f targetCritical=%d hitCount=%d hitMarker=%.2f airfieldHp=%.0f/%.0f residual=%d\n",
               probeTargets[0].damage.fuselage.integrity,
               IsAircraftCriticallyDamaged(probeTargets[0]) ? 1 : 0,
               probeHitCount, probeHitMarker, probeFields[0].hp, bombStructuralBefore,
               static_cast<int>(probeOrdnance.size()));

        // Airfield falloff: a strike at the blast fringe must do strictly less
        // structural damage than the direct hit above.
        probeFields[0].hp = 1000.0f;
        probeFields[0].destroyed = false;
        float centreDamage = DamageAirfieldsAt({0.0f, 0.0f, 0.0f}, 34.0f, 170.0f);
        probeFields[0].hp = 1000.0f;
        probeFields[0].destroyed = false;
        float fringeDamage = DamageAirfieldsAt({0.0f, 0.0f, 130.0f}, 34.0f, 170.0f);
        probeFields[0].hp = 1000.0f;
        probeFields[0].destroyed = false;
        float outsideDamage = DamageAirfieldsAt({0.0f, 0.0f, 500.0f}, 34.0f, 170.0f);
        printf("ordnance-probe falloff: centre=%.1f fringe=%.1f outside=%.1f\n", centreDamage, fringeDamage, outsideDamage);

        // Destruction flag and zero-clamping.
        probeFields[0].hp = 30.0f;
        DamageAirfieldsAt({0.0f, 0.0f, 0.0f}, 34.0f, 170.0f);
        printf("ordnance-probe destroy: hp=%.1f destroyed=%d\n", probeFields[0].hp, probeFields[0].destroyed ? 1 : 0);

        // Station strike regression: a bomb dropped forty metres above the
        // deck must physically impact the deck and structural damage must be
        // applied at station altitude. The same blast at the ground far below
        // must do nothing — this guards both halves of the vertical rule.
        std::vector<Airfield> stationProbeFields(1);
        stationProbeFields[0] = Airfield{{0.0f, kStationDeckY, 0.0f}, 220.0f, 1000.0f, 1000.0f, 1, false};
        gAirfields = &stationProbeFields;
        probeOrdnance.clear();
        Ordnance stationBomb;
        stationBomb.position = {0.0f, kStationDeckY + 40.0f, 0.0f};
        stationBomb.previous = stationBomb.position;
        stationBomb.velocity = {0.0f, -120.0f, 0.0f};
        stationBomb.damage = 210.0f;
        stationBomb.blastRadius = 34.0f;
        stationBomb.airfieldDamage = 170.0f;
        stationBomb.ownerId = 0;
        probeOrdnance.push_back(stationBomb);
        for (int step = 0; step < 300 && !probeOrdnance.empty(); ++step)
            UpdateOrdnance(probeOrdnance, probeTargets, probeEffects, 1.0f/60.0f, silentSound, probeHitMarker, probeHitCount);
        float stationDeckHp = stationProbeFields[0].hp;
        float groundBelowDamage = DamageAirfieldsAt({0.0f, 0.0f, 0.0f}, 34.0f, 170.0f);
        printf("ordnance-probe station: deckHp=%.1f/1000 groundBelowDamage=%.1f residual=%d\n",
               stationDeckHp, groundBelowDamage, static_cast<int>(probeOrdnance.size()));

        // Gunfire regression: a swept explosive round started above the deck
        // must impact the slab instead of falling through it.
        stationProbeFields[0].hp = 1000.0f;
        stationProbeFields[0].destroyed = false;
        std::vector<Bullet> probeBullets(1);
        probeBullets[0].position = {0.0f, kStationDeckY + 30.0f, 0.0f};
        probeBullets[0].previous = probeBullets[0].position;
        probeBullets[0].velocity = {0.0f, -500.0f, 0.0f};
        probeBullets[0].ownerId = 0;
        probeBullets[0].explosive = true;
        float probePlayerHitTimer = 0.0f;
        for (int step = 0; step < 120 && !probeBullets.empty(); ++step)
            UpdateBullets(probeBullets, probeTargets, probeEffects, 1.0f/60.0f, probeHitMarker, probePlayerHitTimer, probeHitCount);
        printf("ordnance-probe station-guns: hp=%.1f/1000 residual=%d\n",
               stationProbeFields[0].hp, static_cast<int>(probeBullets.size()));

        // Missile regression: the anti-station seeker must reach the physical
        // deck/hull (or a close fuse radius around it), not burst harmlessly
        // seventy metres above the target because the old centre-distance test
        // mistook empty space for contact.
        stationProbeFields[0].hp = 1000.0f;
        stationProbeFields[0].destroyed = false;
        std::vector<Missile> probeMissiles(1);
        probeMissiles[0].position = {0.0f, kStationDeckY + 120.0f, 0.0f};
        probeMissiles[0].previous = probeMissiles[0].position;
        probeMissiles[0].velocity = {0.0f, -240.0f, 0.0f};
        probeMissiles[0].maxSpeed = 420.0f;
        probeMissiles[0].damage = 90.0f;
        probeMissiles[0].ownerId = 0;
        probeMissiles[0].targetIsStation = true;
        probeMissiles[0].stationAimPoint = {0.0f, kStationDeckY, 0.0f};
        std::vector<Flare> probeFlares;
        for (int step = 0; step < 300 && !probeMissiles.empty(); ++step)
            UpdateMissiles(probeMissiles, probeTargets, probeFlares, probeEffects, 1.0f/60.0f,
                           silentSound, probeHitMarker, probePlayerHitTimer, probeHitCount);
        printf("ordnance-probe station-missile: hp=%.1f/1000 residual=%d\n",
               stationProbeFields[0].hp, static_cast<int>(probeMissiles.size()));

        gAirfields = &airfields;
        probeEffects.particles.clear();
    }
    ResetScenario(aircraft, selectedSpecIndex, takeoffTestMode);
    if (aiReinforcementTestMode)
    {
        // Harnesses bypass startSortie, so recreate the standard hostile base
        // before measuring where replacements muster.
        if (Vector3Length(airfields[1].position) < 1.0f)
        {
            airfields[0] = Airfield{{60.0f, 0.0f, 430.0f}, 170.0f, 1200.0f, 1200.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, 0.0f, -5200.0f}, 190.0f, 1400.0f, 1400.0f, 1 - aircraft[0].faction, false};
        }
        int deadHostiles = 0;
        for (Aircraft& enemy : aircraft)
        {
            if (enemy.player || enemy.faction == aircraft[0].faction) continue;
            enemy.active = false;
            enemy.wreck = true;
            enemy.velocity = {0.0f, 0.0f, 0.0f};
            ++deadHostiles;
        }
        printf("ai-reinforcement-probe setup: deadHostiles=%d\n", deadHostiles);
    }
    if (forceFieldTestMode)
    {
        aircraft.resize(1);
        Aircraft& subject = aircraft[0];
        subject.position = {kWorldSize*0.5f - kBattlefieldForceFieldMargin - 100.0f, 900.0f, 0.0f};
        subject.orientation = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, -PI*0.5f);
        subject.velocity = {185.0f, 0.0f, 0.0f};
        subject.throttle = 1.0f;
        subject.controls.throttle = 1.0f;
        subject.grounded = false;
        printf("forcefield-probe setup: x=%.1f softStart=%.1f hardEdge=%.1f\n",
               subject.position.x, kWorldSize*0.5f - kBattlefieldForceFieldMargin, kWorldSize*0.5f);
    }
    if (flightTestMode) aircraft.resize(1);
    if (stationTestMode)
    {
        // The era-correct airfield layout: test paths skip startSortie, so the
        // stations would never exist without this. Then put the player a
        // whisper above the deck on short final — slow, wings level, sinking
        // gently — so the deck-landing evaluation fires within the first
        // seconds and the rest of the run exercises the service zone.
        bool spaceEra = GetAircraftSpec(aircraft[0].specIndex).year >= 2030;
        if (spaceEra)
        {
            airfields[0] = Airfield{{60.0f, kStationDeckY, 3400.0f}, 200.0f, 1600.0f, 1600.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, kStationDeckY + 260.0f, -5200.0f}, 220.0f, 2000.0f, 2000.0f, 1 - aircraft[0].faction, false};
        }
        else
        {
            airfields[0] = Airfield{{60.0f, 0.0f, 430.0f}, 170.0f, 1200.0f, 1200.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, 0.0f, -5200.0f}, 190.0f, 1400.0f, 1400.0f, 1 - aircraft[0].faction, false};
        }
        ResetAirfieldGuns();
        Aircraft& subject = aircraft[0];
        subject.position = {60.0f, kStationDeckY + 0.9f, 3400.0f + 130.0f};
        subject.velocity = {0.0f, -1.2f, -42.0f};
        subject.throttle = 0.0f;
        subject.controls.throttle = 0.0f;
        subject.grounded = false;
        printf("station-test: deckY=%.0f fields=%d guns=%d\n",
               kStationDeckY, static_cast<int>(gAirfields->size()),
               gAirfieldGuns != nullptr ? static_cast<int>(gAirfieldGuns->size()) : -1);
    }
    if (wingTestMode)
    {
        aircraft.resize(1);
        aircraft[0].damage.leftWing.integrity = 48.0f;
        aircraft[0].damage.rightWing.integrity = 16.0f;
    }
    if (gunneryTestMode)
    {
        aircraft.resize(2);
        ResetAircraft(aircraft[1], {0.0f, 1000.0f, 440.0f}, 0.0f, false, 1, 1,
                      shieldTestMode ? selectedSpecIndex : 0);
    }
    if (missileTestMode)
    {
        // One target flying the same heading, far enough ahead to be a valid shot.
        aircraft.resize(2);
        ResetAircraft(aircraft[1], {0.0f, 1000.0f, lrmTestMode ? -1500.0f : -100.0f}, 0.0f, false, 1, 1, 0);
        aircraft[1].controls.throttle = 0.9f;
    }
    if (collisionTestMode)
    {
        aircraft.resize(2);
        ResetAircraft(aircraft[1], {0.0f, 1000.0f, 300.0f}, PI, false, 1, 1, 0);
        aircraft[1].controls.throttle = 1.0f;
    }

    if (tutorialFlightOnlyTestMode)
    {
        // Fast iteration harness: straight into Flight & Strike Basics with
        // the same state the tank-phase transition would have produced.
        g_tutorial = TutorialState{};
        g_tutorial.active = true;
        g_tutorial.phase = 1;
        armourMode = false;
        ResetScenario(aircraft, selectedSpecIndex, true);
        aircraft.resize(1);
        aircraft[0].bombsCarried = kMaxBombsCarried;
        aircraft[0].rocketsCarried = kMaxRocketsCarried;
        bool spaceEra = GetAircraftSpec(aircraft[0].specIndex).year >= 2030;
        if (spaceEra)
        {
            // 2030+ era: no ground strips at all. Each side fields a levitating
            // space station instead — the deck is the runway, the hull is the
            // target, and killing the hostile station wins the sortie.
            airfields[0] = Airfield{{60.0f, kStationDeckY, 3400.0f}, 200.0f, 1600.0f, 1600.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, kStationDeckY + 260.0f, -5200.0f}, 220.0f, 2000.0f, 2000.0f, 1 - aircraft[0].faction, false};
        }
        else
        {
            airfields[0] = Airfield{{60.0f, 0.0f, 430.0f}, 170.0f, 1200.0f, 1200.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, 0.0f, -5200.0f}, 190.0f, 1400.0f, 1400.0f, 1 - aircraft[0].faction, false};
        }
        ResetAirfieldGuns();
        screen = GameScreen::Combat;
    }

    // Automated LAN verification: host starts a battle immediately, the client
    // joins it in progress. Both run headless in the hidden-window test mode.
    if (lanHostTestMode)
    {
        lan = LanSession{};
        if (LanOpenSocket(lan, true))
        {
            lan.localSpecIndex = selectedSpecIndex;
            lan.battleStarted = true;
            SetupLanBattle(aircraft, lan, selectedSpecIndex);
            screen = GameScreen::Combat;
            DisableCursor();
        }
    }
    if (lanJoinTestMode)
    {
        lan = LanSession{};
        if (LanOpenSocket(lan, false))
        {
            // The automated loopback join uses a deterministic id so smoke tests
            // can address authoritative hit packets to the client unambiguously.
            lan.localNetId = 2;
            lan.localSpecIndex = selectedSpecIndex;
            LanPeer hostPeer;
            hostPeer.address = LanMakeAddress(lanJoinTestAddress, kLanPort);
            hostPeer.netId = 1;
            hostPeer.connected = true;
            lan.peers.push_back(hostPeer);
            LanJoinPacket join;
            join.netId = lan.localNetId;
            join.specIndex = selectedSpecIndex;
            LanFillJoinIdentity(join);
            for (int attempt = 0; attempt < 5; ++attempt) LanSendPacket(lan, &join, sizeof(join), hostPeer.address);
            lan.battleStarted = false;
            screen = GameScreen::Combat;
            SetupLanBattle(aircraft, lan, selectedSpecIndex);
            DisableCursor();
        }
    }

    TerrainVisuals terrain = CreateTerrainVisuals();

    // Northern-European bocage vegetation rather than a uniform random pine
    // scatter: most mature trees stand on field-boundary hedgerows, with
    // mixed broadleaf groves, occasional conifer plantations and lone pasture
    // oaks. Positions are deterministic so every client sees the same woods.
    std::vector<Tree> trees;
    unsigned treeRng = 19440606u;
    auto treeRandom = [&]() {
        treeRng = treeRng*1664525u + 1013904223u;
        return static_cast<float>((treeRng >> 8)&0xFFFF)/65535.0f;
    };
    auto treeRange = [&](float lo, float hi) { return lo + (hi - lo)*treeRandom(); };

    auto treeSiteClear = [&](float x, float z) {
        if (std::fabs(x) < 72.0f && z > -390.0f && z < 890.0f) return false;
        if (x > 34.0f && x < 145.0f && z > 330.0f && z < 535.0f) return false;
        if (x*x + (z - 250.0f)*(z - 250.0f) < 900.0f*900.0f) return false;  // tank village/arena
        constexpr float strips[3][2] = {{-6800.0f, -5200.0f}, {7200.0f, 6400.0f}, {300.0f, 11200.0f}};
        for (const auto& strip : strips)
        {
            float dx = x - strip[0];
            float dz = z - strip[1];
            if (dx*dx + dz*dz < 390.0f*390.0f) return false;
        }
        constexpr float towns[8][2] = {
            {-4200.0f, -3600.0f}, {4800.0f, -6800.0f}, {-7600.0f, 5200.0f}, {8100.0f, 3200.0f},
            {-1600.0f, 9400.0f}, {2400.0f, -10800.0f}, {-14500.0f, -8200.0f}, {13600.0f, 11800.0f}
        };
        for (const auto& town : towns)
        {
            float dx = x - town[0];
            float dz = z - town[1];
            if (dx*dx + dz*dz < 260.0f*260.0f) return false;
        }
        for (int li = 0; li < GetLakeCount(); ++li)
        {
            const LakeInfo* lake = GetLake(li);
            if (!lake) continue;
            float dx = x - lake->x;
            float dz = z - lake->z;
            float rim = lake->radius + 20.0f;
            if (dx*dx + dz*dz < rim*rim) return false;
        }
        for (const BuildingInstance& building : terrain.buildings)
        {
            float dx = x - building.position.x;
            float dz = z - building.position.z;
            float radius = std::max(building.size.x, building.size.z)*0.5f + 7.0f;
            if (dx*dx + dz*dz < radius*radius) return false;
        }
        return true;
    };

    std::vector<Vector3> groves;
    for (int attempt = 0; attempt < 900 && groves.size() < 85; ++attempt)
    {
        Vector3 centre = {treeRange(-23200.0f, 23200.0f), 0.0f, treeRange(-23200.0f, 23200.0f)};
        if (treeSiteClear(centre.x, centre.z)) groves.push_back(centre);
    }

    auto chooseSpecies = [&](bool coniferBias) {
        float r = treeRandom();
        if (coniferBias)
        {
            if (r < 0.34f) return 3;
            if (r < 0.62f) return 0;
            if (r < 0.84f) return 1;
            return 2;
        }
        if (r < 0.48f) return 0;       // oak dominates old boundary lines
        if (r < 0.76f) return 1;       // beech
        if (r < 0.94f) return 2;       // birch
        return 3;
    };

    for (int attempt = 0; attempt < 64000 && trees.size() < 1750; ++attempt)
    {
        float roll = treeRandom();
        Vector3 position = {0.0f, 0.0f, 0.0f};
        int species = 0;
        if (roll < 0.52f && !terrain.hedgerows.empty())
        {
            const HedgeRow& hedge = terrain.hedgerows[static_cast<size_t>(treeRandom()*static_cast<float>(terrain.hedgerows.size()))%terrain.hedgerows.size()];
            float yaw = hedge.rotation*DEG2RAD;
            Vector3 dir = {sinf(yaw), 0.0f, cosf(yaw)};
            Vector3 side = {cosf(yaw), 0.0f, -sinf(yaw)};
            float along = treeRange(-0.48f, 0.48f)*hedge.length;
            float offset = treeRange(-2.8f, 2.8f);
            position = hedge.position + dir*along + side*offset;
            species = chooseSpecies(false);
        }
        else if (roll < 0.84f && !groves.empty())
        {
            const Vector3& centre = groves[static_cast<size_t>(treeRandom()*static_cast<float>(groves.size()))%groves.size()];
            float angle = treeRandom()*2.0f*PI;
            float radius = sqrtf(treeRandom())*treeRange(12.0f, 46.0f);
            position = {centre.x + cosf(angle)*radius, 0.0f, centre.z + sinf(angle)*radius};
            species = chooseSpecies(true);
        }
        else
        {
            position = {treeRange(-23500.0f, 23500.0f), 0.0f, treeRange(-23500.0f, 23500.0f)};
            species = chooseSpecies(false);
        }
        if (!treeSiteClear(position.x, position.z)) continue;
        position.y = TerrainHeight(position.x, position.z) - 0.16f;
        float height = species == 3 ? treeRange(12.0f, 21.0f) : treeRange(8.5f, 16.5f);
        trees.push_back({position, height, species, treeRng});
    }

    std::vector<Cloud> clouds;
    for (int i = 0; i < 72; ++i)
    {
        clouds.push_back({
            {RandomFloat(-23800.0f, 23800.0f), RandomFloat(260.0f, 900.0f), RandomFloat(-23800.0f, 23800.0f)},
            RandomFloat(45.0f, 110.0f)
        });
    }

    // The pixel-art logo doubles as the window icon and the menu emblem.
    // Logo: the painted artwork (tank firing a missile at a fighter, WAR
    // CHAOS stencilled on the missile body — tools/generate_logo.py) when it
    // ships next to the executable, falling back to the generated pixel art.
    std::string logoPath = AppRelativePath("assets/logo.png");
    bool paintedLogo = FileExists(logoPath.c_str());
    Image logoImage = paintedLogo ? LoadImage(logoPath.c_str()) : CreateLogoImage();
    if (logoImage.data == nullptr)
    {
        logoImage = CreateLogoImage();
        paintedLogo = false;
    }
#ifndef __APPLE__
    SetWindowIcon(logoImage);   // macOS regular windows have no window icon and GLFW warns
#endif
    Texture2D logoTexture = LoadTextureFromImage(logoImage);
    SetTextureFilter(logoTexture, paintedLogo ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    UnloadImage(logoImage);

    float mpStateTimer = 0.0f;
    float mpRespawnTimer = 0.0f;
    bool shieldTestHoldFire = false;
    bool cockpitView = !chaseViewTestMode;
    Vector2 virtualMouse = {initialWidth*0.5f, initialHeight*0.5f};
    float shake = 0.0f;
    int prevPlayerMissiles = 0;
    float waveResetTimer = 0.0f;
    float hitMarkerTimer = 0.0f;
    float playerHitTimer = 0.0f;
    float lossTimer = 0.0f;
    float treeScroll = 0.0f;
    for (int i = 1; i < argc; ++i)
    {
        std::string argument = argv[i];
        if (argument.rfind("--tree-scroll=", 0) == 0) treeScroll = static_cast<float>(atof(argument.substr(14).c_str()));
    }
    float tankTreeScroll = 0.0f;
    int score = 0;

    // Live full-screen hangar vehicle shown behind the tech-tree / tank-select UI.
    Aircraft previewCraft;
    int previewSpecIndex = -1;
    Tank previewTank;
    int previewTankSpecIndex = -1;
    bool previewMode = previewArgument;
    float previewOrbitYaw = 0.55f;
    float previewOrbitPitch = 0.30f;
    float previewOrbitZoom = 1.0f;
    int locDynLightCount = GetShaderLocation(worldShader, "dynLightCount");
    int locHangarTankCamo = GetShaderLocation(worldShader, "tankCamo");
    int locHangarDetail = GetShaderLocation(worldShader, "detailAmount");
    int locHangarTread = GetShaderLocation(worldShader, "treadActive");

    // Full-screen lit hangar backdrop: a runway apron with a circular display
    // pad, perimeter floodlights, distant hangars and the selected vehicle.
    // It renders straight to the default framebuffer behind the glass UI.
    auto renderHangarBackdrop = [&](bool armourScene)
    {
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        float now = static_cast<float>(GetTime());

        rlDrawRenderBatchActive();
        rlSetTexture(0);
        ClearBackground({8, 10, 16, 255});
        DrawRectangleGradientV(0, 0, sw, sh*0.46f, Color{9, 14, 27, 255}, Color{48, 41, 54, 255});
        DrawRectangleGradientV(0, static_cast<int>(sh*0.24f), sw, static_cast<int>(sh*0.16f),
                               Color{214, 126, 66, 0}, Color{214, 126, 66, 30});
        DrawRectangleGradientV(0, static_cast<int>(sh*0.40f), sw, static_cast<int>(sh*0.20f),
                               Color{214, 126, 66, 26}, Color{214, 126, 66, 0});
        DrawRectangleGradientV(0, static_cast<int>(sh*0.46f), sw, sh - static_cast<int>(sh*0.46f),
                               Color{36, 32, 40, 255}, Color{8, 10, 15, 255});

        float baseDist = armourScene ? 16.4f : 17.4f;
        float targetY = armourScene ? 1.15f : 1.55f;
        float dist = baseDist*previewOrbitZoom*(previewMode ? 1.0f : 1.08f);
        float cosPitch = cosf(previewOrbitPitch);
        Camera3D cam = {};
        cam.position = {
            sinf(previewOrbitYaw)*cosPitch*dist,
            targetY + sinf(previewOrbitPitch)*dist,
            cosf(previewOrbitYaw)*cosPitch*dist
        };
        cam.target = {0.0f, targetY, 0.0f};
        cam.up = {0.0f, 1.0f, 0.0f};
        cam.fovy = 38.0f;
        cam.projection = CAMERA_PERSPECTIVE;

        Vector3 hSunDir = {-0.38f, 0.46f, 0.80f};
        hSunDir = SafeNormalize(hSunDir, {0.0f, 1.0f, 0.0f});
        Vector3 hSunCol = {1.00f, 0.83f, 0.64f};
        Vector3 hSkyAmb = {0.44f, 0.50f, 0.66f};
        Vector3 hGroundAmb = {0.28f, 0.24f, 0.21f};
        Vector3 hFogCol = {0.11f, 0.11f, 0.15f};
        float hFogDensity = 0.0060f;
        float hSpec = 0.60f;
        float hGroundAdjust = 0.0f;
        SetShaderValue(worldShader, locSunDir, &hSunDir, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locSunColor, &hSunCol, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locSkyAmb, &hSkyAmb, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locGroundAmb, &hGroundAmb, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locFogColor, &hFogCol, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locFogDensity, &hFogDensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, locSpec, &hSpec, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, locGroundAdjust, &hGroundAdjust, SHADER_UNIFORM_FLOAT);
        if (locDynLightCount >= 0)
        {
            int zeroLights = 0;
            SetShaderValue(worldShader, locDynLightCount, &zeroLights, SHADER_UNIFORM_INT);
        }
        // Tank passes leave these per-draw uniforms dirty; clear them so the
        // pad and hangars don't inherit armour paint or tread detail.
        if (locHangarTankCamo >= 0)
        {
            float tzero = 0.0f;
            SetShaderValue(worldShader, locHangarTankCamo, &tzero, SHADER_UNIFORM_FLOAT);
            if (locHangarDetail >= 0) SetShaderValue(worldShader, locHangarDetail, &tzero, SHADER_UNIFORM_FLOAT);
            if (locHangarTread >= 0) SetShaderValue(worldShader, locHangarTread, &tzero, SHADER_UNIFORM_FLOAT);
        }
        SetShaderValue(worldShader, locViewPos, &cam.position, SHADER_UNIFORM_VEC3);
        SunShadowsClearActive(worldShader);
        if (g_locRimBoost >= 0)
        {
            float rimPad = 0.10f;
            SetShaderValue(worldShader, g_locRimBoost, &rimPad, SHADER_UNIFORM_FLOAT);
        }

        g_wcHangarShadowSkip = true;
        BeginShaderMode(worldShader);
        g_cameraPosition = cam.position;
        BeginMode3D(cam);

        // ---- Airfield apron, runway and circular display pad ----
        DrawCubeV({0.0f, -0.56f, 0.0f}, {420.0f, 0.30f, 420.0f}, {34, 36, 42, 255});
        DrawCubeV({0.0f, -0.38f, -88.0f}, {27.0f, 0.04f, 186.0f}, {45, 48, 55, 255});
        DrawCubeV({-12.8f, -0.345f, -88.0f}, {0.55f, 0.02f, 186.0f}, {120, 122, 126, 255});
        DrawCubeV({12.8f, -0.345f, -88.0f}, {0.55f, 0.02f, 186.0f}, {120, 122, 126, 255});
        for (int d = 0; d < 21; ++d)
            DrawCubeV({0.0f, -0.345f, -170.0f + d*10.0f}, {0.58f, 0.02f, 4.4f}, {178, 174, 158, 255});

        DrawCylinder({0.0f, -0.42f, 0.0f}, 13.0f, 13.0f, 0.38f, 48, {47, 50, 57, 255});
        DrawCylinder({0.0f, -0.045f, 0.0f}, 8.40f, 8.40f, 0.05f, 48, {170, 126, 52, 255});
        DrawCylinder({0.0f, 0.0f, 0.0f}, 8.05f, 8.05f, 0.055f, 48, {56, 59, 66, 255});
        DrawCylinder({0.0f, 0.05f, 0.0f}, 3.10f, 3.10f, 0.03f, 40, {172, 128, 52, 255});
        DrawCylinder({0.0f, 0.065f, 0.0f}, 2.76f, 2.76f, 0.03f, 40, {48, 51, 58, 255});
        for (int h = 0; h < 18; ++h)
        {
            float ang = h*2.0f*PI/18.0f;
            rlPushMatrix();
            rlTranslatef(sinf(ang)*7.25f, 0.065f, cosf(ang)*7.25f);
            rlRotatef(ang*RAD2DEG, 0.0f, 1.0f, 0.0f);
            DrawCubeV({0.0f, 0.0f, 0.0f}, {1.35f, 0.035f, 0.24f}, {188, 138, 56, 255});
            rlPopMatrix();
        }

        // ---- Distant hangars and control tower around the perimeter ----
        auto drawHangar = [&](Vector3 pos, float width, float height, float depth)
        {
            float yaw = atan2f(-pos.x, -pos.z)*RAD2DEG;
            rlPushMatrix();
            rlTranslatef(pos.x, 0.0f, pos.z);
            rlRotatef(yaw, 0.0f, 1.0f, 0.0f);
            DrawCubeV({0.0f, height*0.5f - 0.4f, 0.0f}, {width, height, depth}, {41, 45, 55, 255});
            DrawCubeV({0.0f, height*0.92f, 0.0f}, {width*0.90f, height*0.20f, depth*0.90f}, {52, 57, 70, 255});
            DrawCubeV({0.0f, height*0.36f, depth*0.503f}, {width*0.72f, height*0.46f, 0.15f}, {72, 58, 38, 255});
            DrawCubeV({0.0f, height*0.56f, depth*0.515f}, {width*0.68f, height*0.035f, 0.10f}, {226, 176, 96, 255});
            DrawCubeV({0.0f, height*0.24f, depth*0.515f}, {width*0.68f, height*0.035f, 0.10f}, {226, 176, 96, 255});
            rlPopMatrix();
        };
        drawHangar({-45.0f, 0.0f, -52.0f}, 38.0f, 9.5f, 22.0f);
        drawHangar({48.0f, 0.0f, -60.0f}, 32.0f, 8.2f, 20.0f);
        drawHangar({-64.0f, 0.0f, 35.0f}, 30.0f, 8.0f, 20.0f);
        drawHangar({66.0f, 0.0f, 46.0f}, 34.0f, 8.6f, 20.0f);
        // Control tower
        {
            float tx = 15.0f, tz = -66.0f;
            DrawCubeV({tx, 5.6f, tz}, {5.0f, 12.0f, 5.0f}, {44, 48, 58, 255});
            DrawCubeV({tx, 12.4f, tz}, {8.0f, 2.6f, 8.0f}, {56, 62, 76, 255});
            DrawCubeV({tx, 12.4f, tz + 4.06f}, {7.0f, 1.15f, 0.12f}, {232, 190, 118, 255});
            DrawCubeV({tx, 17.8f, tz}, {0.42f, 6.0f, 0.42f}, {54, 58, 68, 255});
        }
        // Fuel farm tanks
        for (int tankI = 0; tankI < 3; ++tankI)
        {
            float bx = -28.0f + tankI*9.0f;
            float bz = -66.0f;
            DrawCylinder({bx, 0.0f, bz}, 4.0f, 4.0f, 5.2f, 20, {49, 53, 62, 255});
            DrawCylinder({bx, 5.2f, bz}, 4.0f, 2.4f, 0.9f, 20, {58, 63, 74, 255});
        }
        // Floodlight masts
        for (int mast = 0; mast < 4; ++mast)
        {
            float ang = 0.62f + mast*(PI*0.5f);
            Vector3 base = {sinf(ang)*21.0f, 0.0f, cosf(ang)*21.0f};
            Vector3 head = {sinf(ang)*19.8f, 8.6f, cosf(ang)*19.8f};
            DrawCylinder({base.x, -0.35f, base.z}, 0.16f, 0.10f, 8.9f, 8, {38, 41, 49, 255});
            DrawCubeV({head.x, head.y, head.z}, {1.5f, 0.28f, 0.55f}, {64, 68, 78, 255});
        }

        // ---- The selected machine ----
        // Flush the pad/hangar geometry first: rim boost and tank per-draw
        // camo uniforms are set per object and would otherwise bleed into the
        // queued backdrop batch.
        rlDrawRenderBatchActive();
        if (g_locRimBoost >= 0)
        {
            float rimVehicle = 0.42f;
            SetShaderValue(worldShader, g_locRimBoost, &rimVehicle, SHADER_UNIFORM_FLOAT);
        }
        if (armourScene)
        {
            DrawTankVehicle(previewTank);
        }
        else
        {
            DrawAircraft(previewCraft);
        }
        rlDrawRenderBatchActive();
        if (g_locRimBoost >= 0)
        {
            float rimLow = 0.25f;
            SetShaderValue(worldShader, g_locRimBoost, &rimLow, SHADER_UNIFORM_FLOAT);
        }
        EndMode3D();
        EndShaderMode();
        g_wcHangarShadowSkip = false;
        if (locHangarTankCamo >= 0)
        {
            float tzero = 0.0f;
            SetShaderValue(worldShader, locHangarTankCamo, &tzero, SHADER_UNIFORM_FLOAT);
            if (locHangarDetail >= 0) SetShaderValue(worldShader, locHangarDetail, &tzero, SHADER_UNIFORM_FLOAT);
            if (locHangarTread >= 0) SetShaderValue(worldShader, locHangarTread, &tzero, SHADER_UNIFORM_FLOAT);
        }

        // Soft contact shadow in the default shader (the world shader's
        // lighting turns the alpha disc opaque).
        auto drawSoftShadow = [&](Vector3 pos, float sw, float sl, float yawRad, float density)
        {
            rlDrawRenderBatchActive();
            rlPushMatrix();
            rlTranslatef(pos.x, pos.y, pos.z);
            rlRotatef(yawRad*RAD2DEG, 0.0f, 1.0f, 0.0f);
            rlScalef(sw, 1.0f, sl);
            for (int layer = 0; layer < 24; ++layer)
            {
                float t = static_cast<float>(layer)/23.0f;
                float rad = 0.60f - t*0.50f;
                unsigned char a = static_cast<unsigned char>(6.5f*density);
                DrawCylinder({0.0f, 0.0004f*layer, 0.0f}, rad, rad, 0.002f, 32, Color{4, 5, 8, a});
            }
            rlPopMatrix();
        };
        BeginMode3D(cam);
        if (armourScene)
        {
            const TankSpec& tspec = GetTankSpec(previewTank.specIndex);
            drawSoftShadow({previewTank.position.x, 0.085f, previewTank.position.z},
                           tspec.width*1.25f, tspec.length*1.08f, previewTank.hullYaw, 1.0f);
        }
        else
        {
            drawSoftShadow({0.0f, 0.075f, 0.0f}, 13.2f, 11.4f, PI + 0.22f, 0.9f);
        }
        EndMode3D();
        // Models bind their own material textures; restore the default white
        // shape texture so the unlit pass and next frame's 2D UI stay clean.
        rlDrawRenderBatchActive();
        rlSetTexture(0);

        // ---- Emissive pads and runway lights (unlit pass) ----
        BeginMode3D(cam);
        for (int mast = 0; mast < 4; ++mast)
        {
            float ang = 0.62f + mast*(PI*0.5f);
            float pulse = 0.88f + 0.12f*sinf(now*1.3f + mast*1.7f);
            Color lamp = {255, static_cast<unsigned char>(212*pulse), static_cast<unsigned char>(138*pulse), 255};
            DrawCubeV({sinf(ang)*19.8f, 8.40f, cosf(ang)*19.8f}, {1.25f, 0.14f, 0.42f}, lamp);
            DrawCubeV({sinf(ang)*19.8f, 8.28f, cosf(ang)*19.8f}, {0.8f, 0.04f, 0.26f}, {255, 240, 214, 255});
        }
        for (int h = 0; h < 24; ++h)
        {
            float ang = h*2.0f*PI/24.0f;
            float flick = 0.80f + 0.20f*sinf(now*2.0f + h*0.9f);
            bool amberLight = (h%3) != 0;
            Color light = amberLight
                ? Color{255, static_cast<unsigned char>(178*flick), static_cast<unsigned char>(72*flick), 255}
                : Color{150, 214, 255, 255};
            DrawSphere({sinf(ang)*8.55f, 0.115f, cosf(ang)*8.55f}, 0.085f, light);
        }
        for (int row = 0; row < 20; ++row)
        {
            float z = -168.0f + row*9.0f;
            float flick = 0.78f + 0.22f*sinf(now*2.4f + row*0.7f);
            Color edge = {255, static_cast<unsigned char>(184*flick), static_cast<unsigned char>(88*flick), 255};
            DrawCubeV({-13.4f, 0.02f, z}, {0.34f, 0.20f, 0.34f}, edge);
            DrawCubeV({13.4f, 0.02f, z}, {0.34f, 0.20f, 0.34f}, edge);
        }
        // Warm centreline lead-in lights
        for (int row = 0; row < 10; ++row)
        {
            float z = 4.5f - row*8.0f;
            DrawSphere({0.0f, 0.11f, z}, 0.07f, {255, 214, 148, 255});
        }
        // Tower beacon
        {
            float blink = 0.45f + 0.55f*fmodf(now*0.8f, 1.0f);
            DrawSphere({15.0f, 21.1f, -66.0f}, 0.24f, {255, static_cast<unsigned char>(96*blink), static_cast<unsigned char>(68*blink), 255});
        }
        EndMode3D();

        // Restore the daylight world lighting used by the combat scenes.
        SetShaderValue(worldShader, locSunDir, &sunDirection, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locSunColor, &sunCol, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locSkyAmb, &skyAmb, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locGroundAmb, &groundAmb, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locFogColor, &fogCol, SHADER_UNIFORM_VEC3);
        SetShaderValue(worldShader, locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, locSpec, &specStrength, SHADER_UNIFORM_FLOAT);
        float groundOne = 1.0f;
        SetShaderValue(worldShader, locGroundAdjust, &groundOne, SHADER_UNIFORM_FLOAT);
        if (g_locRimBoost >= 0)
        {
            float rimDefault = 0.30f;
            SetShaderValue(worldShader, g_locRimBoost, &rimDefault, SHADER_UNIFORM_FLOAT);
        }
        DrawVignette(sw, sh, 0.55f);
    };

    auto startSortie = [&]()
    {
        ResetScenario(aircraft, selectedSpecIndex, !anyTestMode);
        bullets.clear();
        missiles.clear();
        flares.clear();
        ordnance.clear();
        effects.particles.clear();
        effects.debris.clear();
        // Airfields reset each sortie: home strip at the player base, hostile
        // complex on the north-west dispersal site among its hangars.
        bool spaceEra = GetAircraftSpec(aircraft[0].specIndex).year >= 2030;
        if (spaceEra)
        {
            // 2030+ era: no ground strips at all. Each side fields a levitating
            // space station instead — the deck is the runway, the hull is the
            // target, and killing the hostile station wins the sortie.
            airfields[0] = Airfield{{60.0f, kStationDeckY, 3400.0f}, 200.0f, 1600.0f, 1600.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, kStationDeckY + 260.0f, -5200.0f}, 220.0f, 2000.0f, 2000.0f, 1 - aircraft[0].faction, false};
        }
        else
        {
            airfields[0] = Airfield{{60.0f, 0.0f, 430.0f}, 170.0f, 1200.0f, 1200.0f, aircraft[0].faction, false};
            airfields[1] = Airfield{{-6800.0f, 0.0f, -5200.0f}, 190.0f, 1400.0f, 1400.0f, 1 - aircraft[0].faction, false};
        }
        ResetAirfieldGuns();
        airfieldVictory = false;
        airfieldVictoryTimer = 0.0f;
        // The airframe is loaded from the account stockpile; unbought ordnance
        // simply is not there to load. The stockpile itself is only drawn down
        // when a piece physically leaves the wing, so unused ordnance never
        // needs refunding no matter how the sortie ends.
        if (!aircraft.empty())
        {
            aircraft[0].bombsCarried = std::min(kMaxBombsCarried, g_ordnanceBombs);
            aircraft[0].rocketsCarried = std::min(kMaxRocketsCarried, g_ordnanceRockets);
        }
        score = 0;
        sortieMetal = 0;
        playerHitCount = 0;
        waveResetTimer = 0.0f;
        hitMarkerTimer = 0.0f;
        playerHitTimer = 0.0f;
        lossTimer = 0.0f;
        virtualMouse = {GetScreenWidth()*0.5f, GetScreenHeight()*0.5f};
        screen = GameScreen::Combat;
        DisableCursor();
    };

    // Processes every pending LAN datagram. Shared by the lobby and combat so
    // pilots can join a battle already in progress.
    auto processLanPackets = [&]()
    {
        if (!lan.active) return;
        char buffer[1024];
        while (true)
        {
            sockaddr_in sender = {};
            socklen_t senderLength = sizeof(sender);
            int received = recvfrom(lan.socketFd, buffer, static_cast<int>(sizeof(buffer)), 0,
                                    reinterpret_cast<sockaddr*>(&sender), &senderLength);
            if (received <= 0) break;
            uint8_t type = static_cast<uint8_t>(buffer[0]);
            if (mpTestMode)
            {
                static unsigned rxLogged = 0;
                if (type < 32 && (rxLogged & (1u << type)) == 0)
                {
                    rxLogged |= (1u << type);
                    printf("mp-test: RX type=%d len=%d\n", type, received);
                    fflush(stdout);
                }
            }

            if (type == static_cast<uint8_t>(LanPacketType::Join) && lan.isHost && !lan.tankMode && received >= static_cast<int>(sizeof(LanJoinPacket)))
            {
                LanJoinPacket join;
                memcpy(&join, buffer, sizeof(join));
                LanPeer* existing = nullptr;
                for (LanPeer& peer : lan.peers)
                {
                    if (peer.netId == join.netId) existing = &peer;
                }
                if (existing != nullptr)
                {
                    existing->address = sender;
                    existing->specIndex = join.specIndex;
                    existing->connected = true;
                    existing->lastHeard = GetTime();
                    existing->isDev = join.isDev != 0;
                    existing->role = join.role;
                }
                else if (static_cast<int>(lan.peers.size()) < kMaxLanPlayers - 1)
                {
                    LanPeer peer;
                    peer.address = sender;
                    peer.netId = join.netId;
                    peer.specIndex = join.specIndex;
                    peer.lastHeard = GetTime();
                    peer.connected = true;
                    peer.isDev = join.isDev != 0;
                    peer.role = join.role;
                    lan.peers.push_back(peer);
                    snprintf(lan.statusLine, sizeof(lan.statusLine), "Pilot P%d joined the lobby", join.netId);
                    if (lanHostTestMode) { printf("lan-test: CLIENT JOINED netId=%d\n", join.netId); fflush(stdout); }
                }
                // A battle already running accepts the newcomer mid-flight.
                if (lan.battleStarted)
                {
                    LanStartPacket start;
                    start.aiEnabled = lan.aiEnabled ? 1 : 0;
                    start.yourNetId = join.netId;
                    LanSendPacket(lan, &start, sizeof(start), sender);
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Lobby) && !lan.isHost && !lan.tankMode && received >= static_cast<int>(sizeof(LanLobbyPacket)))
            {
                memcpy(&lan.lastLobby, buffer, sizeof(LanLobbyPacket));
                lan.joined = true;
                lan.aiEnabled = lan.lastLobby.aiEnabled != 0;
                snprintf(lan.statusLine, sizeof(lan.statusLine), "Connected - waiting for the host to start");
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Start) && !lan.isHost && !lan.tankMode && received >= static_cast<int>(sizeof(LanStartPacket)))
            {
                LanStartPacket start;
                memcpy(&start, buffer, sizeof(start));
                lan.aiEnabled = start.aiEnabled != 0;
                lan.battleStarted = true;
                lanStartRequested = true;
                if (lanJoinTestMode) { printf("lan-test: START RECEIVED\n"); fflush(stdout); }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::State) && received >= static_cast<int>(sizeof(LanStatePacket)))
            {
                LanStatePacket state;
                memcpy(&state, buffer, sizeof(state));
                if (state.netId == lan.localNetId) continue;

                Aircraft* remote = nullptr;
                for (Aircraft& craft : aircraft)
                {
                    if (craft.netId == state.netId && !craft.player) remote = &craft;
                }
                bool createdRemoteAircraft = false;
                if (remote == nullptr && screen == GameScreen::Combat)
                {
                    Aircraft entry;
                    entry.remoteControlled = true;
                    // Host-owned AI are simulated on the host; everywhere else they are remote.
                    if (!(lan.isHost && state.netId >= 100)) entry.remoteControlled = true;
                    entry.netId = state.netId;
                    entry.id = 150 + state.netId;
                    entry.player = false;
                    entry.position = {state.px, state.py, state.pz};
                    entry.netTargetPosition = entry.position;
                    aircraft.push_back(entry);
                    remote = &aircraft.back();
                    createdRemoteAircraft = true;
                }
                if (createdRemoteAircraft && (lanHostTestMode || lanJoinTestMode))
                {
                    printf("lan-test: REMOTE AIRCRAFT netId=%d spec=%d\n", state.netId, state.specIndex);
                    fflush(stdout);
                }
                if (remote != nullptr && remote->remoteControlled) ApplyStatePacket(*remote, state);

                // The host relays every client state to the other clients.
                if (lan.isHost)
                {
                    for (const LanPeer& peer : lan.peers)
                    {
                        if (!peer.connected || peer.netId == state.netId) continue;
                        LanSendPacket(lan, &state, sizeof(state), peer.address);
                    }
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Hit) && received >= static_cast<int>(sizeof(LanHitPacket)))
            {
                LanHitPacket hit;
                memcpy(&hit, buffer, sizeof(hit));
                AircraftDamageSource hitSource = hit.damageSource == 2 ? AircraftDamageSource::Missile :
                    (hit.damageSource == 1 ? AircraftDamageSource::Bullet : AircraftDamageSource::Generic);
                bool victimIsLocal = hit.victimNetId == lan.localNetId;
                if (victimIsLocal)
                {
                    ApplyDamage(aircraft[0], hit.part, {hit.hx, hit.hy, hit.hz}, effects, hit.damage, hitSource);
                    playerHitTimer = 0.3f;
                    if (lanJoinTestMode)
                    {
                        printf("lan-test: HIT source=%d shield=%.1f fuselage=%.1f\n", hit.damageSource,
                               aircraft[0].shield, aircraft[0].damage.fuselage.integrity);
                        fflush(stdout);
                    }
                }
                else
                {
                    // Other aircraft remain authoritative on their owners, but the
                    // hit event is still enough to show the impact envelope here.
                    // Without this visual relay a third player (or the host when a
                    // client scores the hit) would see damage without the blue
                    // shield flash that both combatants see.
                    for (Aircraft& craft : aircraft)
                    {
                        if (!craft.remoteControlled || craft.netId != hit.victimNetId) continue;
                        craft.hitFlashTimer = std::max(craft.hitFlashTimer, 0.5f);
                        if ((hitSource == AircraftDamageSource::Bullet || hitSource == AircraftDamageSource::Missile) &&
                            HasEnergyShield(GetAircraftSpec(craft.specIndex)) && craft.shield > 0.0f)
                        {
                            craft.shieldHitTimer = std::max(craft.shieldHitTimer, 0.45f);
                            craft.shieldHitLocal = SafeNormalize(Vector3{hit.hx, hit.hy, hit.hz} - craft.position, {0.0f, 1.0f, 0.0f});
                            for (int i = 0; i < 3; ++i)
                            {
                                effects.SpawnParticle({hit.hx, hit.hy, hit.hz},
                                                      {RandomFloat(-7.0f, 7.0f), RandomFloat(-3.0f, 7.0f), RandomFloat(-7.0f, 7.0f)},
                                                      {60, 170, 255, 170}, 0.24f, 0.14f, -0.12f, 0.96f, 0.0f, true);
                            }
                        }
                        break;
                    }
                }

                if (lan.isHost)
                {
                    if (!victimIsLocal)
                    {
                        bool handled = false;
                        for (Aircraft& craft : aircraft)
                        {
                            if (!craft.remoteControlled && craft.netId == hit.victimNetId)
                            {
                                ApplyDamage(craft, hit.part, {hit.hx, hit.hy, hit.hz}, effects, hit.damage, hitSource);
                                handled = true;
                                break;
                            }
                        }
                        if (!handled)
                        {
                            for (const LanPeer& peer : lan.peers)
                            {
                                if (peer.connected && peer.netId == hit.victimNetId)
                                {
                                    LanSendPacket(lan, &hit, sizeof(hit), peer.address);
                                    break;
                                }
                            }
                        }
                    }
                    // Spectating clients receive the event as a visual-only relay;
                    // the victim's owning peer is deliberately excluded because it
                    // already received the authoritative copy above.
                    for (const LanPeer& peer : lan.peers)
                    {
                        if (peer.connected && peer.netId != hit.victimNetId)
                            LanSendPacket(lan, &hit, sizeof(hit), peer.address);
                    }
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::FlareBurst) && received >= static_cast<int>(sizeof(LanFlarePacket)))
            {
                LanFlarePacket flareBurst;
                memcpy(&flareBurst, buffer, sizeof(flareBurst));
                for (int i = 0; i < 3; ++i)
                {
                    Flare flare;
                    flare.position = {flareBurst.px + RandomFloat(-1.0f, 1.0f), flareBurst.py + RandomFloat(-1.0f, 0.2f), flareBurst.pz + RandomFloat(-1.0f, 1.0f)};
                    flare.velocity = {RandomFloat(-3.0f, 3.0f), RandomFloat(-2.0f, 0.5f), RandomFloat(-3.0f, 3.0f)};
                    flare.life = RandomFloat(2.4f, 3.3f);
                    flare.active = true;
                    flares.push_back(flare);
                }
                if (lan.isHost)
                {
                    for (const LanPeer& peer : lan.peers)
                    {
                        if (peer.connected && peer.netId != flareBurst.netId) LanSendPacket(lan, &flareBurst, sizeof(flareBurst), peer.address);
                    }
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Lobby) && lan.tankMode &&
                     received >= static_cast<int>(sizeof(LanLobbyPacket)))
            {
                LanLobbyPacket beacon;
                memcpy(&beacon, buffer, sizeof(LanLobbyPacket));
                if (beacon.hostToken != lan.hostToken)
                {
                    if (lan.isHost && !lan.battleStarted)
                    {
                        // Split-brain resolution: two players clicked inside the
                        // same discovery window and both became host. Exactly one
                        // yields — the lower token — so the lobbies always merge.
                        if (beacon.hostToken > lan.hostToken)
                        {
                            lan.isHost = false;
                            lan.peers.clear();
                            lan.localNetId = static_cast<uint8_t>(GetRandomValue(2, 250));
                            lan.beaconTimer = 0.0f;
                            lan.joined = true;
                            lan.lastLobby = beacon;
                            lan.ffaMode = beacon.ffaMode != 0;
                            lan.hostAddress = sender;
                            lan.lastHeard = GetTime();
                            snprintf(lan.statusLine, sizeof(lan.statusLine), "Merging into the other battle");
                            if (mpTestMode) { printf("mp-test: YIELDED to stronger host\n"); fflush(stdout); }
                        }
                    }
                    else if (!lan.isHost)
                    {
                        if (mpTestMode && !lan.joined) { printf("mp-test: BEACON HEARD hostToken=%u\n", beacon.hostToken); fflush(stdout); }
                        lan.lastLobby = beacon;
                        lan.joined = true;
                        lan.ffaMode = beacon.ffaMode != 0;
                        lan.hostAddress = sender;
                        lan.lastHeard = GetTime();
                        if (!lan.discoveryDone)
                            snprintf(lan.statusLine, sizeof(lan.statusLine), "Battle found - joining");
                    }
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Join) && lan.tankMode && lan.isHost &&
                     received >= static_cast<int>(sizeof(LanJoinPacket)))
            {
                LanJoinPacket join;
                memcpy(&join, buffer, sizeof(join));
                bool known = false;
                for (LanPeer& peer : lan.peers)
                {
                    if (peer.netId == join.netId)
                    {
                        peer.address = sender;
                        peer.specIndex = join.specIndex;
                        peer.connected = true;
                        peer.lastHeard = GetTime();
                        peer.isDev = join.isDev != 0;
                        peer.role = join.role;
                        known = true;
                    }
                }
                if (!known && static_cast<int>(lan.peers.size()) < kMaxLanPlayers - 1)
                {
                    LanPeer peer;
                    peer.address = sender;
                    peer.netId = join.netId;
                    peer.specIndex = join.specIndex;
                    peer.lastHeard = GetTime();
                    peer.connected = true;
                    peer.isDev = join.isDev != 0;
                    peer.role = join.role;
                    lan.peers.push_back(peer);
                    snprintf(lan.statusLine, sizeof(lan.statusLine), "Tanker P%d rolled in", join.netId);
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::Start) && lan.tankMode && !lan.isHost &&
                     received >= static_cast<int>(sizeof(LanStartPacket)))
            {
                memcpy(&lan.lastLobby, buffer, sizeof(LanLobbyPacket) < static_cast<size_t>(received) ? sizeof(LanLobbyPacket) : static_cast<size_t>(received));
                lan.battleStarted = true;
                lanTankStartRequested = true;
            }
            else if (type == static_cast<uint8_t>(LanPacketType::TankState) && received >= static_cast<int>(sizeof(LanTankStatePacket)))
            {
                LanTankStatePacket st;
                memcpy(&st, buffer, sizeof(st));
                if (st.netId == lan.localNetId) continue;
                Tank* remote = nullptr;
                for (Tank& t : tanks)
                {
                    if (t.netId == st.netId && t.remoteControlled) { remote = &t; break; }
                }
                if (remote == nullptr && screen == GameScreen::Combat)
                {
                    Tank entry;
                    ResetTank(entry, {st.px, 0.0f, st.pz}, st.hullYaw, false, 200 + st.netId, st.faction, st.specIndex);
                    entry.netId = st.netId;
                    entry.remoteControlled = true;
                    entry.lives = st.lives;
                    entry.mpKills = st.kills;
                    tanks.push_back(entry);
                    remote = &tanks.back();
                    if (mpTestMode) { printf("mp-test: REMOTE TANK P%d APPEARED\n", st.netId); fflush(stdout); }
                }
                if (remote != nullptr)
                {
                    remote->position = {st.px, st.py, st.pz};
                    remote->hullYaw = st.hullYaw;
                    remote->turretYaw = st.turretYaw;
                    remote->hitpoints = st.hitpoints;
                    remote->lives = st.lives;
                    remote->mpKills = st.kills;
                    bool wasWreck = remote->wreck;
                    remote->wreck = st.wreck != 0;
                    if (remote->wreck && !wasWreck)
                        effects.SpawnFire(remote->position, {0, 6, 0}, 2.2f, 1.4f);
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::TankHit) && received >= static_cast<int>(sizeof(LanTankHitPacket)))
            {
                LanTankHitPacket hit;
                memcpy(&hit, buffer, sizeof(hit));
                if (hit.victimNetId == lan.localNetId && hit.damage > 0.0f)
                {
                    // Owner authority: this machine applies the damage report.
                    for (Tank& t : tanks)
                    {
                        if (t.netId == lan.localNetId && !t.remoteControlled)
                        {
                            t.hitpoints -= hit.damage;
                            lastHitShooter = hit.shooterNetId;
                            playerHitTimer = 0.8f;
                            break;
                        }
                    }
                }
                if (hit.damage <= 0.0f && hit.victimNetId != 0)
                {
                    // Kill-credit signal: victim owner reports shooter scored.
                    for (Tank& t : tanks)
                        if (t.netId == hit.shooterNetId) t.mpKills += 1;
                }
            }
            else if (type == static_cast<uint8_t>(LanPacketType::TankFire) && received >= static_cast<int>(sizeof(LanTankFirePacket)))
            {
                LanTankFirePacket fire;
                memcpy(&fire, buffer, sizeof(fire));
                if (fire.netId != lan.localNetId && screen == GameScreen::Combat)
                {
                    // Visual tracer copy — collision effects play but damage
                    // only ever lands through owner-applied hit reports.
                    TankShell shell;
                    shell.position = {fire.px, fire.py, fire.pz};
                    shell.origin = shell.position;
                    shell.velocity = {fire.dx*620.0f, fire.dy*620.0f, fire.dz*620.0f};
                    shell.ownerNetId = fire.netId;
                    shell.damage = 0.0f;
                    shell.penetration = 1.0f;
                    shell.active = true;
                    tankShells.push_back(shell);
                    effects.SpawnFire(shell.position, {0, 2, 0}, 0.7f, 0.25f);
                }
            }
        }
    };

    bool cursorLocked = (screen == GameScreen::Combat);
    int activationFrames = 0;
    float updateAutoTimer = -1.0f;
    bool updateLauncherMissing = false;
    while (!WindowShouldClose())
    {
        float dt = std::min(GetFrameTime(), 0.033f);
        int screenWidth = GetScreenWidth();
        int screenHeight = GetScreenHeight();
        // Re-assert key-window activation across the first second: the window
        // server can hand the application its focus only after the window is
        // exposed, and the one-shot activation at InitWindow can race that.
        if (activationFrames < 90)
        {
            ++activationFrames;
            MacForceActivationSafe();
        }

        // Automatic update handoff: the login screen already probes the release
        // channel asynchronously. When a newer build is confirmed, give the
        // player a short visible countdown, then open the launcher and exit so
        // it can replace the client without fighting a running executable.
        if (!harnessMode)
        {
            std::string remoteVersion;
            if (UpdateCheckStatus(remoteVersion) == 2)
            {
                if (updateAutoTimer < 0.0f) updateAutoTimer = 3.0f;
                updateAutoTimer -= dt;
                if (updateAutoTimer <= 0.0f)
                {
                    if (TryLaunchWarChaosUpdater()) break;
                    updateLauncherMissing = true;
                }
            }
            else updateAutoTimer = -1.0f;
        }

        // Cursor authority: exactly one place in the program decides cursor
        // state, and only on TRANSITIONS. Spamming EnableCursor every frame
        // disturbs the OS cursor pipeline on macOS — the mouse stalls. The
        // state machine tracks what it last set and only flips on change.
        bool wantLock = (screen == GameScreen::Combat);
        if (wantLock != cursorLocked)
        {
            if (wantLock) DisableCursor();
            else EnableCursor();
            cursorLocked = wantLock;
        }

        // Cloud drift: a slow high-altitude wind pushes the layer eastward;
        // puffs wrap around the far map edge so the sky never empties.
        {
            constexpr float windX = 3.2f, windZ = 1.1f;
            for (Cloud& cloud : clouds)
            {
                cloud.position.x += windX*dt;
                cloud.position.z += windZ*dt;
                if (cloud.position.x > 24200.0f) cloud.position.x = -24200.0f;
                if (cloud.position.z > 24200.0f) cloud.position.z = -24200.0f;
            }
        }

        // Music: stream the real CC0 tracks when available — the march in
        // menus, the battle score in combat — with the procedural synth as
        // the fallback. Combat ducks the music so engines and guns stay
        // audible.
        bool inCombat = screen == GameScreen::Combat;
        if (streamedMusic)
        {
            if (inCombat && !combatMusicActive)
            {
                StopMusicStream(menuMusic);
                PlayMusicStream(combatMusic);
                combatMusicActive = true;
            }
            else if (!inCombat && combatMusicActive)
            {
                StopMusicStream(combatMusic);
                PlayMusicStream(menuMusic);
                combatMusicActive = false;
            }
            UpdateMusicStream(combatMusicActive ? combatMusic : menuMusic);
        }
        else
        {
            SetAudioStreamVolume(musicStream, inCombat ? 0.16f : 0.42f);
            while (IsAudioStreamProcessed(musicStream))
            {
                constexpr int musicChunkFrames = 2048;
                short musicChunk[musicChunkFrames];
                for (int i = 0; i < musicChunkFrames; ++i)
                {
                    musicChunk[i] = static_cast<short>(RenderMusicSample(musicSamplePosition + i)*30000.0f);
                }
                UpdateAudioStream(musicStream, musicChunk, musicChunkFrames);
                musicSamplePosition += musicChunkFrames;
            }
        }

        // ===================================================================
        // LOGIN SCREEN — default entry point (cloud save / auth)
        // Session cookie: a returning player goes straight through — the
        // refresh token exchanges silently for a live session.
        static bool sessionCookieTried = false;
        if (!sessionCookieTried && !gCloudLoggedIn && !gCloudBusy)
        {
            sessionCookieTried = true;
            std::string cookie = CloudReadSessionCookie();
            if (!cookie.empty())
            {
                gCloudBusy = true;
                CloudSetStatus("restoring session...");
                std::thread([cookie]() {
                    if (CloudLoginWithRefreshToken(cookie))
                    {
                        // Success path must release the gate too: the cloud
                        // load chain below only advances when busy is clear.
                        CloudSetStatus("session restored");
                        gCloudBusy = false;
                    }
                    else
                    {
                        CloudClearSessionCookie();
                        CloudSetStatus("session expired - please log in");
                        gCloudBusy = false;
                    }
                }).detach();
            }
        }
        
        // ===================================================================
        if (screen == GameScreen::Login)
        {
            blinkTimer += dt;
            if (blinkTimer > 0.5f) blinkTimer = 0.0f;

            // --- Text input ---
            callsignCursor = std::clamp(callsignCursor, 0, static_cast<int>(loginCallsign.size()));
            passwordCursor = std::clamp(passwordCursor, 0, static_cast<int>(loginPassword.size()));
            emailCursor = std::clamp(emailCursor, 0, static_cast<int>(loginEmail.size()));
            int key = GetCharPressed();
            while (key > 0)
            {
                if (key >= 32 && key <= 126)
                {
                    if (callsignFocused)
                    {
                        bool identifierAllowsEmail = loginMode != 1;
                        bool validCallsignChar = std::isalnum(static_cast<unsigned char>(key)) || key == '_' || key == '-'
                            || (identifierAllowsEmail && (key == '@' || key == '.'));
                        if (validCallsignChar)
                        {
                            if (loginCallsign.size() < 24)
                            {
                                loginCallsign.insert(loginCallsign.begin() + callsignCursor, static_cast<char>(key));
                                callsignCursor++;
                            }
                        }
                    }
                    else if (passwordFocused)
                    {
                        if (loginPassword.size() < 64)
                        {
                            loginPassword.insert(loginPassword.begin() + passwordCursor, static_cast<char>(key));
                            passwordCursor++;
                        }
                    }
                    else if (emailFocused)
                    {
                        if (loginEmail.size() < 64)
                        {
                            loginEmail.insert(loginEmail.begin() + emailCursor, static_cast<char>(key));
                            emailCursor++;
                        }
                    }
                }
                key = GetCharPressed();
            }

            // Backspace
            if (IsKeyPressed(KEY_BACKSPACE))
            {
                if (callsignFocused && callsignCursor > 0)
                {
                    loginCallsign.erase(loginCallsign.begin() + callsignCursor - 1);
                    callsignCursor--;
                }
                else if (passwordFocused && passwordCursor > 0)
                {
                    loginPassword.erase(loginPassword.begin() + passwordCursor - 1);
                    passwordCursor--;
                }
                else if (emailFocused && emailCursor > 0)
                {
                    loginEmail.erase(loginEmail.begin() + emailCursor - 1);
                    emailCursor--;
                }
            }

            // Tab switches focus between the visible fields.
            if (IsKeyPressed(KEY_TAB))
            {
                if (callsignFocused)
                {
                    callsignFocused = false;
                    if (loginMode == 1) emailFocused = true;
                    else passwordFocused = true;
                }
                else if (emailFocused)
                {
                    emailFocused = false;
                    passwordFocused = true;
                }
                else
                {
                    callsignFocused = true;
                    passwordFocused = false;
                }
            }

            // Mouse input
            Vector2 menuMouse = GetMousePosition();
            int w = GetScreenWidth();
            int h = GetScreenHeight();
            Rectangle callsignField = {static_cast<float>(w)*0.5f - 200.0f, static_cast<float>(h)*0.40f, 400.0f, 44.0f};
            Rectangle passwordField = {static_cast<float>(w)*0.5f - 200.0f, static_cast<float>(h)*0.48f, 400.0f, 44.0f};
            float modeShift = (loginMode == 1) ? 62.0f : 0.0f;
            Rectangle loginBtn = {static_cast<float>(w)*0.5f - 130.0f, static_cast<float>(h)*0.52f + 18.0f + modeShift, 260.0f, 52.0f};
            Rectangle registerBtn = {static_cast<float>(w)*0.5f - 130.0f, static_cast<float>(h)*0.62f + 18.0f + modeShift, 260.0f, 52.0f};

            auto beginAuth = [&](bool registering)
            {
                if (loginCallsign.empty() || loginPassword.empty()) return;
                gCloudIsDeveloper = false;
                gCloudBusy = true;
                std::thread([callsign = loginCallsign, password = loginPassword, registering]() {
                    if (registering) CloudRegister(callsign, password);
                    else CloudLogin(callsign, password);
                }).detach();
            };
            auto submitLoginMode = [&]()
            {
                if (gCloudBusy) return;
                if (loginMode == 0)
                {
                    beginAuth(false);
                }
                else if (loginMode == 1)
                {
                    if (loginCallsign.empty() || loginEmail.empty() || loginPassword.empty()) return;
                    gCloudIsDeveloper = false;
                    gCloudBusy = true;
                    std::thread([callsign = loginCallsign, email = loginEmail, password = loginPassword]() {
                        CloudRegisterWithEmail(callsign, email, password);
                    }).detach();
                }
                else if (!loginCallsign.empty())
                {
                    gCloudBusy = true;
                    std::thread([id = loginCallsign]() { CloudSendRecovery(id); }).detach();
                }
            };

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                if (CheckCollisionPointRec(menuMouse, callsignField))
                {
                    callsignFocused = true;
                    passwordFocused = false;
                    emailFocused = false;
                    callsignCursor = static_cast<int>(loginCallsign.size());
                }
                else if (CheckCollisionPointRec(menuMouse, passwordField))
                {
                    passwordFocused = true;
                    callsignFocused = false;
                    emailFocused = false;
                    passwordCursor = static_cast<int>(loginPassword.size());
                }
                else if (loginMode == 1 && CheckCollisionPointRec(menuMouse, Rectangle{passwordField.x, passwordField.y + 56.0f, passwordField.width, 44.0f}))
                {
                    emailFocused = true;
                    callsignFocused = false;
                    passwordFocused = false;
                    emailCursor = static_cast<int>(loginEmail.size());
                }
                else if (CheckCollisionPointRec(menuMouse, loginBtn) && !gCloudBusy)
                {
                    submitLoginMode();
                }
                else if (CheckCollisionPointRec(menuMouse, registerBtn) && !gCloudBusy)
                {
                    // Mode cycler: LOGIN -> REGISTER -> RESET PASSWORD -> LOGIN.
                    loginMode = (loginMode + 1)%3;
                }
                else
                {
                    callsignFocused = false;
                    passwordFocused = false;
                    emailFocused = false;
                }
            }

            if (IsKeyPressed(KEY_ENTER) && !gCloudBusy) submitLoginMode();

            // Auth thread completed: load the cloud save on a background thread.
            // The profiles row is authoritative for both progression and is_dev.
            if (gCloudLoggedIn && !gCloudBusy && !gCloudLoadStarted)
            {
                gCloudLoadStarted = true;
                gCloudLoadDone = false;
                gCloudBusy = true;
                std::thread([&]() {
                    CloudLoadProgress(thunderMetal, unlockedMask, tankMask);
                    gCloudLoadDone = true;
                    gCloudBusy = false;
                }).detach();
            }

            // Cloud save loaded: developer access comes from the profile's
            // server-side is_dev flag rather than any client-side secret.
            if (gCloudLoggedIn && !gCloudBusy && gCloudLoadStarted && gCloudLoadDone)
            {
                screen = GameScreen::Tutorial;
                continue;
            }

            // --- Draw ---
            BeginDrawing();
            ClearBackground({10, 10, 12, 255});
            if (loginMode == 1) DrawRectangleGradientV(0, 0, w, h, {8, 10, 6, 255}, {30, 22, 8, 255});
            else DrawRectangleGradientV(0, 0, w, h, {6, 8, 12, 255}, {12, 20, 30, 255});

            // Drifting embers background (simple version)
            static struct Ember { float x, y, speed; } loginEmbers[40];
            static bool embersInit = false;
            if (!embersInit)
            {
                for (int i = 0; i < 40; ++i)
                {
                    loginEmbers[i].x = static_cast<float>(GetRandomValue(0, w));
                    loginEmbers[i].y = static_cast<float>(GetRandomValue(0, h));
                    loginEmbers[i].speed = static_cast<float>(GetRandomValue(10, 40));
                }
                embersInit = true;
            }
            for (auto& e : loginEmbers)
            {
                e.y -= e.speed * 0.3f * dt;
                if (e.y < 0) { e.y = static_cast<float>(h); e.x = static_cast<float>(GetRandomValue(0, w)); }
                DrawCircle(static_cast<int>(e.x), static_cast<int>(e.y), 3.0f, {200, 80, 20, static_cast<unsigned char>(100 + 50 * sinf(GetTime()))});
            }

            // Title — the sign-in and enlistment screens are deliberately
            // distinct: a returning pilot sees steel blue, a new recruit
            // sees bronze and green, so nobody wonders which form they are
            // halfway through typing into.
            const char* title = loginMode == 0 ? "SIGN IN" : (loginMode == 1 ? "ENLIST" : "WAR CHAOS");
            const char* modeSubtitle = loginMode == 0 ? "returning pilot — welcome back"
                                     : (loginMode == 1 ? "create your account — verification email included"
                                                       : "reset your password");
            int titleSize = 64;
            int tw = MeasureText(title, titleSize);
            Color titleColor = loginMode == 1 ? Color{206, 178, 110, 255} : Color{170, 200, 220, 255};
            if (loginMode == 2) titleColor = {216, 200, 160, 255};
            DrawText(title, w/2 - tw/2, static_cast<int>(h*0.14f), titleSize, titleColor);
            DrawText(modeSubtitle, w/2 - MeasureText(modeSubtitle, 17)/2, static_cast<int>(h*0.14f) + titleSize + 2, 17,
                     loginMode == 1 ? Color{170, 190, 150, 220} : Color{150, 170, 185, 220});

            // Version display
            DrawText(kGameVersion, w/2 - MeasureText(kGameVersion, 20)/2, static_cast<int>(h*0.18f) + titleSize + 8, 20, Color{150, 160, 162, 200});

            // Update banner: the release mirror carries a newer build — say so
            // where nobody can miss it, because old binaries are how v0.4.0
            // installs survive into a v0.6 world.
            {
                std::string remoteVersion;
                if (UpdateCheckStatus(remoteVersion) == 2)
                {
                    float pulse = 0.72f + 0.28f*sinf(static_cast<float>(GetTime())*3.4f);
                    Color banner = {255, 190, 80, static_cast<unsigned char>(255*pulse)};
                    const char* line1 = TextFormat("UPDATE AVAILABLE — v%s is out (you have %s)", remoteVersion.c_str(), kGameVersion);
                    std::string line2 = updateLauncherMissing
                        ? std::string("launcher not found — press U for the download page")
                        : (updateAutoTimer >= 0.0f
                            ? std::string(TextFormat("auto-updating through the launcher in %.0f…", std::max(1.0f, ceilf(updateAutoTimer))))
                            : std::string("run the War Chaos Launcher to update, or press U for the download page"));
                    int lw = MeasureText(line1, 22);
                    DrawText(line1, w/2 - lw/2, static_cast<int>(h*0.18f) + titleSize + 38, 22, banner);
                    int lw2 = MeasureText(line2.c_str(), 15);
                    DrawText(line2.c_str(), w/2 - lw2/2, static_cast<int>(h*0.18f) + titleSize + 66, 15, Color{220, 200, 170, 230});
                    if (IsKeyPressed(KEY_U))
                    {
#if defined(_WIN32)
                        system("start https://ramzanthamidov-star.github.io/War-chaos/");
#else
                        system("open https://ramzanthamidov-star.github.io/War-chaos/ &");
#endif
                    }
                }
            }

            // Callsign field
            Rectangle cf = callsignField;
            Color cfColor = callsignFocused ? Color{217, 119, 6, 255} : Color{90, 100, 104, 255};
            DrawRectangleRounded(cf, 0.15f, 8, Color{20, 24, 28, 255});
            DrawRectangleRoundedLines(cf, 0.15f, 2.0f, cfColor);
            DrawText(loginMode == 1 ? "CALLSIGN" : "CALLSIGN OR EMAIL", static_cast<int>(cf.x), static_cast<int>(cf.y) - 24, 16, Color{180, 168, 170, 230});
            std::string callsignDisplay = loginCallsign;
            if (callsignFocused && static_cast<int>(blinkTimer * 10.0f) % 2 == 0)
                callsignDisplay.insert(callsignDisplay.begin() + callsignCursor, '_');
            DrawText(FitFieldText(callsignDisplay, 20, cf.width).c_str(), static_cast<int>(cf.x + 12), static_cast<int>(cf.y + 10), 20, RAYWHITE);

            // Password field (hidden in recovery mode — the link does the work)
            Rectangle pf = passwordField;
            if (loginMode == 2)
            {
                pf.y = -200.0f;   // off-screen: recover needs only the identifier
                passwordField.y = -200.0f;
            }
            Color pfColor = passwordFocused ? Color{217, 119, 6, 255} : Color{90, 100, 104, 255};
            DrawRectangleRounded(pf, 0.15f, 8, Color{20, 24, 28, 255});
            DrawRectangleRoundedLines(pf, 0.15f, 2.0f, pfColor);
            DrawText("PASSWORD", static_cast<int>(pf.x), static_cast<int>(pf.y) - 24, 16, Color{180, 168, 170, 230});
            std::string passDisplay;
            for (size_t i = 0; i < loginPassword.size(); ++i) passDisplay += '*';
            if (passwordFocused && static_cast<int>(blinkTimer * 10.0f) % 2 == 0)
                passDisplay.insert(passDisplay.begin() + passwordCursor, '_');
            DrawText(FitFieldText(passDisplay, 20, pf.width).c_str(), static_cast<int>(pf.x + 12), static_cast<int>(pf.y + 10), 20, RAYWHITE);

            // Email field — register mode only: this is where verification
            // links land, so it is a first-class input rather than an afterthought.
            if (loginMode == 1)
            {
                Rectangle ef = {passwordField.x, passwordField.y + 56.0f, passwordField.width, 44.0f};
                Color efColor = emailFocused ? Color{217, 119, 6, 255} : Color{90, 100, 104, 255};
                DrawRectangleRounded(ef, 0.15f, 8, Color{20, 24, 28, 255});
                DrawRectangleRoundedLines(ef, 0.15f, 2.0f, efColor);
                DrawText("EMAIL (verification link goes here)", static_cast<int>(ef.x), static_cast<int>(ef.y) - 20, 13, Color{180, 168, 170, 230});
                std::string emailDisplay = loginEmail;
                if (emailFocused && static_cast<int>(blinkTimer * 10.0f) % 2 == 0)
                    emailDisplay.insert(emailDisplay.begin() + std::clamp(emailCursor, 0, (int)emailDisplay.size()), '_');
                DrawText(FitFieldText(emailDisplay, 20, ef.width).c_str(), static_cast<int>(ef.x + 12), static_cast<int>(ef.y + 10), 20, RAYWHITE);
            }

            // Buttons — labels follow the mode: the top button commits the
            // mode's action, the bottom one cycles to the next screen.
            const char* modeAction = loginMode == 0 ? "LOG IN" : (loginMode == 1 ? "CREATE ACCOUNT" : "SEND RESET LINK");
            const char* modeNext = loginMode == 0 ? "REGISTER" : (loginMode == 1 ? "RESET PASSWORD" : "BACK TO LOGIN");
            Color loginColor = gCloudBusy ? Color{80, 80, 80, 255} : Color{34, 50, 58, 245};
            DrawRectangleRounded(loginBtn, 0.2f, 8, loginColor);
            DrawRectangleRoundedLines(loginBtn, 0.2f, 2.0f, gCloudBusy ? Color{120, 120, 120, 255} : GOLD);
            DrawText(gCloudBusy ? "WORKING..." : modeAction,
                     static_cast<int>(loginBtn.x + loginBtn.width/2 - MeasureText(gCloudBusy ? "WORKING..." : modeAction, 20)/2),
                     static_cast<int>(loginBtn.y + 14), 20, RAYWHITE);

            Color regColor = gCloudBusy ? Color{80, 80, 80, 255} : Color{34, 50, 58, 245};
            DrawRectangleRounded(registerBtn, 0.2f, 8, regColor);
            DrawRectangleRoundedLines(registerBtn, 0.2f, 2.0f, gCloudBusy ? Color{120, 120, 120, 255} : GOLD);
            DrawText(modeNext,
                     static_cast<int>(registerBtn.x + registerBtn.width/2 - MeasureText(modeNext, 20)/2),
                     static_cast<int>(registerBtn.y + 14), 20, RAYWHITE);

            // Support contact — the mailbox verification and recovery mail
            // reference, in case anything goes wrong with either.
            DrawText("support: warchaossupport@duckduckgo.com",
                     w/2 - MeasureText("support: warchaossupport@duckduckgo.com", 13)/2,
                     static_cast<int>(h*0.90f), 13, Color{140, 150, 152, 170});

            std::string cloudStatus = CloudGetStatus();
            if (!cloudStatus.empty())
            {
                Color statusColor = gCloudLoggedIn ? GOLD : Color{220, 100, 80, 255};
                DrawText(cloudStatus.c_str(), w/2 - MeasureText(cloudStatus.c_str(), 16)/2,
                         static_cast<int>(h*0.84f), 16, statusColor);
            }

            // Hint
            // Language cycler: bottom-right, native names, clickable. The
            // choice persists in the save file from the next progress write.
            {
                const char* langLabel = WcLanguageName(WcGetLanguage());
                int lw = MeasureText(langLabel, 16) + 26;
                Rectangle langRect = {(float)(w - lw - 18), (float)(h - 52), (float)lw, 30.0f};
                bool hover = CheckCollisionPointRec(GetMousePosition(), langRect);
                DrawRectangleRounded(langRect, 0.22f, 6, hover ? Color{44, 58, 72, 230} : Color{24, 32, 42, 210});
                DrawRectangleRoundedLines(langRect, 0.22f, 6, Color{120, 140, 160, 200});
                DrawText(langLabel, static_cast<int>(langRect.x) + 13, static_cast<int>(langRect.y) + 7, 16, RAYWHITE);
                if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    WcSetLanguageAndShare((WcGetLanguage() + 1)%WC_LANG_COUNT);
                    progressDirty = true;
                }
            }

            const char* enterAction = loginMode == 0 ? "sign in" : (loginMode == 1 ? "create account" : "send reset link");
            DrawText(TextFormat("Tab: switch fields   |   Enter: %s   |   Esc: quit", enterAction),
                     w/2 - MeasureText(TextFormat("Tab: switch fields   |   Enter: %s   |   Esc: quit", enterAction), 13)/2,
                     h - 30, 13, Color{150, 160, 162, 200});

            if (IsKeyPressed(KEY_ESCAPE)) break;

            EndDrawing();
            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::Tutorial)
        {
            // ---- Pre-start command post: the hub every sortie leaves from.
            // Four doors — air combat, ground armour, and the two training
            // schools — plus a reminder of the pilot's standing. ----
            int w = GetScreenWidth();
            int h = GetScreenHeight();
            Vector2 mouse = GetMousePosition();
            float bw = std::min(420.0f, w*0.36f);
            float bh = 86.0f;
            float gap = 22.0f;
            float x0 = w/2.0f - bw - gap*0.5f;
            float x1 = w/2.0f + gap*0.5f;
            float y0 = h*0.42f;
            Rectangle airBtn    = {x0, y0,          bw, bh};
            Rectangle groundBtn = {x1, y0,          bw, bh};
            Rectangle airTutBtn = {x0, y0 + bh+gap, bw, bh};
            Rectangle gndTutBtn = {x1, y0 + bh+gap, bw, bh};

            bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

            auto launchGroundTutorial = [&]()
            {
                g_tutorial = TutorialState{};
                g_tutorial.active = true;
                g_tutorial.singlePhase = true;
                armourMode = true;
                Nation tutorialNation = static_cast<Nation>(menuNation);
                int tutorialTankSpec = GetTankNationBase(tutorialNation);
                ResetTankScenario(tanks, tutorialTankSpec, tutorialNation);
                tanks.resize(1);
                Tank dummy;
                ResetTank(dummy, {430.0f, 0.0f, 120.0f}, PI, false, 5, 1, tutorialTankSpec);
                tanks.push_back(dummy);
                tankShells.clear();
                effects.particles.clear();
                effects.debris.clear();
                score = 0;
                sortieMetal = 0;
                playerHitCount = 0;
                tankWaveTimer = 0.0f;
                hitMarkerTimer = 0.0f;
                playerHitTimer = 0.0f;
                lossTimer = 0.0f;
                g_tutorial.anchor = tanks[0].position;
                g_tutorial.lastYaw = tanks[0].hullYaw;
                g_tutorial.lastTurretYaw = tanks[0].turretYaw;
                screen = GameScreen::Combat;
                DisableCursor();
            };
            auto launchAirTutorial = [&]()
            {
                g_tutorial = TutorialState{};
                g_tutorial.active = true;
                g_tutorial.singlePhase = true;
                g_tutorial.phase = 1;
                armourMode = false;
                selectedSpecIndex = menuNation*kAircraftsPerNation;
                ResetScenario(aircraft, selectedSpecIndex, true);
                aircraft.resize(1);
                aircraft[0].bombsCarried = kMaxBombsCarried;
                aircraft[0].rocketsCarried = kMaxRocketsCarried;
                effects.particles.clear();
                effects.debris.clear();
                score = 0;
                sortieMetal = 0;
                playerHitCount = 0;
                hitMarkerTimer = 0.0f;
                playerHitTimer = 0.0f;
                lossTimer = 0.0f;
                screen = GameScreen::Combat;
                DisableCursor();
            };

            if (clicked)
            {
                if (CheckCollisionPointRec(mouse, airBtn))
                {
                    armourMode = false;
                    screen = GameScreen::NationSelect;
                    continue;
                }
                if (CheckCollisionPointRec(mouse, groundBtn))
                {
                    armourMode = true;
                    screen = GameScreen::NationSelect;
                    continue;
                }
                if (CheckCollisionPointRec(mouse, airTutBtn)) { launchAirTutorial(); continue; }
                if (CheckCollisionPointRec(mouse, gndTutBtn)) { launchGroundTutorial(); continue; }
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
            {
                armourMode = false;
                screen = GameScreen::NationSelect;
                continue;
            }

            BeginDrawing();
            ClearBackground({8, 8, 10, 255});
            DrawRectangleGradientV(0, 0, w, h, {10, 14, 18, 255}, {22, 14, 8, 255});

            const char* tutTitle = "COMMAND POST";
            int tw = MeasureText(tutTitle, 52);
            DrawText(tutTitle, w/2 - tw/2, static_cast<int>(h*0.10f), 52, {216, 200, 160, 255});

            std::string welcome = "WELCOME, " + (gCloudCallsign.empty() ? std::string("COMMANDER") : gCloudCallsign);
            DrawText(welcome.c_str(), w/2 - MeasureText(welcome.c_str(), 20)/2, static_cast<int>(h*0.10f) + 66, 20, {200, 210, 215, 235});
            DrawText(TextFormat("THUNDER METAL %d      RED DIAMONDS %d", thunderMetal, g_redDiamonds),
                     w/2 - MeasureText(TextFormat("THUNDER METAL %d      RED DIAMONDS %d", thunderMetal, g_redDiamonds), 16)/2,
                     static_cast<int>(h*0.10f) + 96, 16, Color{198, 170, 82, 230});

            auto drawHubButton = [&](Rectangle r, const char* title, const char* sub, Color accent)
            {
                bool hover = CheckCollisionPointRec(mouse, r);
                DrawRectangleRounded(r, 0.12f, 8, hover ? Color{44, 54, 48, 245} : Color{22, 28, 26, 235});
                DrawRectangleRoundedLines(r, 0.12f, 8, hover ? accent : Color{110, 118, 112, 255});
                DrawText(title, static_cast<int>(r.x + r.width/2 - MeasureText(title, 24)/2), static_cast<int>(r.y) + 18, 24,
                         hover ? RAYWHITE : Color{215, 220, 218, 255});
                DrawText(sub, static_cast<int>(r.x + r.width/2 - MeasureText(sub, 14)/2), static_cast<int>(r.y) + 52, 14, Color{170, 180, 178, 220});
            };
            drawHubButton(airBtn, "AIR COMBAT", "Fighters, strike aircraft, tech tree", Color{120, 170, 220, 255});
            drawHubButton(groundBtn, "GROUND ARMOUR", "Tank forces, 1939 to the present", Color{150, 190, 110, 255});
            drawHubButton(airTutBtn, "AIR TUTORIAL", g_tutorialDone ? "Refresher: flight & strike basics" : "Flight & strike school  +250 TM", Color{190, 160, 90, 255});
            drawHubButton(gndTutBtn, "GROUND TUTORIAL", g_tutorialDone ? "Refresher: tank basics" : "Tank driving & gunnery school", Color{190, 160, 90, 255});

            DrawText("CLICK A STATION - ENTER GOES TO AIR COMBAT",
                     w/2 - MeasureText("CLICK A STATION - ENTER GOES TO AIR COMBAT", 15)/2, h - 52, 15, {150, 160, 162, 200});

            if (IsKeyPressed(KEY_ESCAPE)) break;

            EndDrawing();
            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::NationSelect)
        {
            if (IsKeyPressed(KEY_LEFT)) menuNation = (menuNation + 3)%4;
            if (IsKeyPressed(KEY_RIGHT)) menuNation = (menuNation + 1)%4;

            bool openTree = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
            Vector2 menuMouse = GetMousePosition();
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                if (CheckCollisionPointRec(menuMouse, GetClassTabRect(0, screenWidth))) armourMode = false;
                if (CheckCollisionPointRec(menuMouse, GetClassTabRect(1, screenWidth))) armourMode = true;
                for (int nation = 0; nation < 4; ++nation)
                {
                    if (CheckCollisionPointRec(menuMouse, GetNationCardRect(nation, screenWidth, screenHeight)))
                    {
                        if (menuNation == nation) openTree = true;
                        menuNation = nation;
                    }
                }
            }
            if (IsKeyPressed(KEY_TAB)) armourMode = !armourMode;

            // TUTORIAL: a guided two-phase training mission — Tank Basics
            // first, then Flight & Strike Basics. Completion pays a one-time
            // thunder metal bonus, so it is also worth a new pilot's time.
            Rectangle tutorialButton = {screenWidth/2.0f - 120.0f, static_cast<float>(screenHeight) - 132.0f, 240.0f, 42.0f};
            bool tutorialRequested = IsKeyPressed(KEY_U) || tutorialTestMode
                || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(menuMouse, tutorialButton));
            if (tutorialRequested)
            {
                g_tutorial = TutorialState{};
                g_tutorial.active = true;
                armourMode = true;
                Nation tutorialNation = static_cast<Nation>(menuNation);
                int tutorialTankSpec = GetTankNationBase(tutorialNation);
                ResetTankScenario(tanks, tutorialTankSpec, tutorialNation);
                // Training field: the player and one passive target dummy,
                // nothing else. No hostile fire, no distractions.
                tanks.resize(1);
                Tank dummy;
                ResetTank(dummy, {430.0f, 0.0f, 120.0f}, PI, false, 5, 1, tutorialTankSpec);
                tanks.push_back(dummy);
                tankShells.clear();
                effects.particles.clear();
                effects.debris.clear();
                score = 0;
                sortieMetal = 0;
                playerHitCount = 0;
                tankWaveTimer = 0.0f;
                hitMarkerTimer = 0.0f;
                playerHitTimer = 0.0f;
                lossTimer = 0.0f;
                g_tutorial.anchor = tanks[0].position;
                g_tutorial.lastYaw = tanks[0].hullYaw;
                g_tutorial.lastTurretYaw = tanks[0].turretYaw;
                screen = GameScreen::Combat;
                DisableCursor();
                continue;
            }

            if (openTree)
            {
                if (armourMode)
                {
                    selectedTankRow = 0;
                    screen = GameScreen::TankSelect;
                }
                else
                {
                    // Keep the selection inside the newly opened nation's block.
                    int row = selectedSpecIndex%kAircraftsPerNation;
                    selectedSpecIndex = menuNation*kAircraftsPerNation + row;
                    screen = GameScreen::TechTree;
                }
            }
            if (IsKeyPressed(KEY_ESCAPE)) break;

            BeginDrawing();
            ClearBackground({10, 18, 30, 255});
            DrawNationSelectMenu(screenWidth, screenHeight, menuNation, thunderMetal, logoTexture, gCloudCallsign, armourMode);
            // Vehicle-class tabs: the same nations field both arms.
            for (int tab = 0; tab < 2; ++tab)
            {
                Rectangle tabRect = GetClassTabRect(tab, screenWidth);
                bool activeTab = (tab == 1) == armourMode;
                DrawRectangleRounded(tabRect, 0.2f, 8, activeTab ? Color{52, 66, 46, 250} : Color{18, 26, 32, 230});
                DrawRectangleRoundedLines(tabRect, 0.2f, 8, activeTab ? GOLD : Color{90, 100, 104, 255});
                const char* label = tab == 0 ? "AIR FORCES" : "TANKS";
                DrawText(label, static_cast<int>(tabRect.x + tabRect.width/2 - MeasureText(label, 17)/2), static_cast<int>(tabRect.y + 11), 17,
                         activeTab ? RAYWHITE : Color{160, 168, 170, 255});
            }
            if (armourMode)
            {
                const char* hint = "Armour selected: pick a nation for its WW2 tank line";
                DrawText(hint, screenWidth/2 - MeasureText(hint, 15)/2, 186, 15, Color{220, 200, 150, 230});
            }
            // TUTORIAL button: gold-trimmed when the bonus is still unclaimed.
            {
                Rectangle tutorialButton = {screenWidth/2.0f - 120.0f, static_cast<float>(screenHeight) - 132.0f, 240.0f, 42.0f};
                bool hover = CheckCollisionPointRec(GetMousePosition(), tutorialButton);
                DrawRectangleRounded(tutorialButton, 0.2f, 8, hover ? Color{62, 70, 50, 250} : Color{26, 34, 30, 240});
                DrawRectangleRoundedLines(tutorialButton, 0.2f, 8, g_tutorialDone ? Color{110, 118, 112, 255} : GOLD);
                const char* label = g_tutorialDone ? "TUTORIAL  (U)" : "TUTORIAL  +250 TM";
                DrawText(label, static_cast<int>(tutorialButton.x + tutorialButton.width/2 - MeasureText(label, 18)/2),
                         static_cast<int>(tutorialButton.y + 12), 18, g_tutorialDone ? Color{170, 176, 172, 255} : RAYWHITE);
            }
            EndDrawing();

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::TechTree)
        {
            Vector2 menuMouse = GetMousePosition();

            // Preview mode: drag to orbit, wheel to zoom, Esc / eye button exits.
            if (previewMode)
            {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
                {
                    Vector2 md = GetMouseDelta();
                    if (md.x != 0.0f || md.y != 0.0f)
                    {
                        previewOrbitYaw -= md.x*0.008f;
                        previewOrbitPitch = std::clamp(previewOrbitPitch + md.y*0.005f, 0.05f, 1.15f);
                    }
                }
                float wheel = GetMouseWheelMove();
                if (wheel != 0.0f)
                    previewOrbitZoom = std::clamp(previewOrbitZoom - wheel*0.09f, 0.55f, 1.8f);
            }

            if (IsKeyPressed(KEY_ESCAPE))
            {
                if (previewMode) previewMode = false;
                else
                {
                    previewMode = false;
                    screen = GameScreen::NationSelect;
                    continue;
                }
            }

            bool toggleRequested = IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
                && CheckCollisionPointRec(menuMouse, GetPreviewToggleRect(screenWidth));
            if (toggleRequested)
            {
                previewMode = !previewMode;
                if (previewMode)
                {
                    previewOrbitPitch = 0.30f;
                    previewOrbitZoom = 1.0f;
                }
            }

            bool keyboardNav = false;
            bool startRequested = !previewMode && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER));
            bool researchRequested = false;

            if (!previewMode)
            {
                if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT))
                {
                    int row = IsCustomVehicle(selectedSpecIndex) ? 0 : selectedSpecIndex%kAircraftsPerNation;
                    menuNation = (menuNation + (IsKeyPressed(KEY_LEFT) ? 3 : 1))%4;
                    selectedSpecIndex = menuNation*kAircraftsPerNation + row;
                    keyboardNav = true;
                }
                if (IsKeyPressed(KEY_UP))
                {
                    int row = IsCustomVehicle(selectedSpecIndex) ? 0 : selectedSpecIndex%kAircraftsPerNation;
                    row = (row + kAircraftsPerNation - 1)%kAircraftsPerNation;
                    selectedSpecIndex = menuNation*kAircraftsPerNation + row;
                    keyboardNav = true;
                }
                if (IsKeyPressed(KEY_DOWN))
                {
                    int row = IsCustomVehicle(selectedSpecIndex) ? 0 : selectedSpecIndex%kAircraftsPerNation;
                    row = (row + 1)%kAircraftsPerNation;
                    selectedSpecIndex = menuNation*kAircraftsPerNation + row;
                    keyboardNav = true;
                }

                float maxScroll = GetTechTreeMaxScroll(screenWidth, screenHeight);
                float treeTop = GetTechTreeTop(screenHeight);
                float viewportBottom = GetTechTreeViewportBottom(screenHeight);
                treeScroll -= GetMouseWheelMove()*64.0f;
                if (IsKeyDown(KEY_PAGE_UP)) treeScroll -= 260.0f*dt;
                if (IsKeyDown(KEY_PAGE_DOWN)) treeScroll += 260.0f*dt;
                treeScroll = std::clamp(treeScroll, 0.0f, maxScroll);
                if (keyboardNav)
                {
                    Rectangle selectedRect = IsCustomVehicle(selectedSpecIndex)
                        ? GetCustomNodeRect(selectedSpecIndex - kCustomSpecBase, screenWidth, screenHeight, treeScroll)
                        : GetTechNodeRect(selectedSpecIndex, screenWidth, screenHeight, treeScroll);
                    if (selectedRect.y < treeTop) treeScroll -= treeTop - selectedRect.y;
                    if (selectedRect.y + selectedRect.height > viewportBottom)
                        treeScroll += selectedRect.y + selectedRect.height - viewportBottom;
                    treeScroll = std::clamp(treeScroll, 0.0f, maxScroll);
                }

                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !toggleRequested)
                {
                    bool switchedNation = false;
                    for (int n = 0; n < 4; ++n)
                    {
                        if (!CheckCollisionPointRec(menuMouse, GetTechNationTabRect(n, screenWidth))) continue;
                        if (menuNation != n)
                        {
                            int keepRow = IsCustomVehicle(selectedSpecIndex) ? 0 : selectedSpecIndex%kAircraftsPerNation;
                            menuNation = n;
                            selectedSpecIndex = menuNation*kAircraftsPerNation + keepRow;
                            keyboardNav = true;
                        }
                        switchedNation = true;
                    }
                    if (CheckCollisionPointRec(menuMouse, GetTechTypeTabRect(1, screenWidth)))
                    {
                        armourMode = true;
                        previewMode = false;
                        selectedTankRow = 0;
                        tankTreeScroll = 0.0f;
                        screen = GameScreen::TankSelect;
                        continue;
                    }
                    if (!switchedNation)
                    {
                        int treeClickIdx[kNationTreeSize];
                        GetNationTreeIndices(menuNation, treeClickIdx);
                        for (int n = 0; n < kNationTreeSize; ++n)
                        {
                            int index = treeClickIdx[n];
                            Rectangle nodeRect = GetTechNodeRect(index, screenWidth, screenHeight, treeScroll);
                            bool nodeVisible = nodeRect.y + nodeRect.height > treeTop && nodeRect.y < viewportBottom;
                            if (nodeVisible && CheckCollisionPointRec(menuMouse, nodeRect))
                                selectedSpecIndex = index;
                        }
                        for (int ci = 0; ci < kCustomSpecCount; ++ci)
                        {
                            Rectangle customRect = GetCustomNodeRect(ci, screenWidth, screenHeight, treeScroll);
                            bool customVisible = customRect.y + customRect.height > treeTop && customRect.y < viewportBottom;
                            if (customVisible && CheckCollisionPointRec(menuMouse, customRect))
                                selectedSpecIndex = kCustomSpecBase + ci;
                        }
                        if (CheckCollisionPointRec(menuMouse, GetStartButtonRect(screenWidth, screenHeight))) startRequested = true;
                        if (CheckCollisionPointRec(menuMouse, GetResearchButtonRect(screenWidth, screenHeight))) researchRequested = true;
                        if (IsAircraftUnlocked(selectedSpecIndex, unlockedMask))
                        {
                            for (int line = 0; line < 5; ++line)
                            {
                                if (!CheckCollisionPointRec(menuMouse, GetFighterUpgradeButtonRect(screenWidth, screenHeight, line))) continue;
                                int level = g_fighterUpgrades[AircraftUnlockBit(selectedSpecIndex)][line];
                                int cost = GetFighterUpgradeCost(selectedSpecIndex, line);
                                if (level < 3 && thunderMetal >= cost)
                                {
                                    thunderMetal -= cost;
                                    ++g_fighterUpgrades[AircraftUnlockBit(selectedSpecIndex)][line];
                                    SaveProgress(thunderMetal, unlockedMask, tankMask);
                                }
                            }
                        }
                        for (int line = 0; line < 2; ++line)
                        {
                            if (!CheckCollisionPointRec(menuMouse, GetOrdnanceButtonRect(screenWidth, screenHeight, line))) continue;
                            int cost = line == 0 ? kBombPackCost : kRocketPackCost;
                            int packSize = line == 0 ? kBombPackSize : kRocketPackSize;
                            if (thunderMetal >= cost)
                            {
                                thunderMetal -= cost;
                                if (line == 0) g_ordnanceBombs = std::min(999, g_ordnanceBombs + packSize);
                                else g_ordnanceRockets = std::min(999, g_ordnanceRockets + packSize);
                                SaveProgress(thunderMetal, unlockedMask, tankMask);
                            }
                        }
                        if (IsAircraftUnlocked(selectedSpecIndex, unlockedMask)
                            && CheckCollisionPointRec(menuMouse, GetLanTreeButtonRect(screenWidth, screenHeight)))
                        {
                            lan = LanSession{};
                            lanChoosingRole = true;
                            previewMode = false;
                            screen = GameScreen::LanLobby;
                            continue;
                        }
                    }
                }

                if (IsKeyPressed(KEY_R)) researchRequested = true;
                if (researchRequested && !IsAircraftUnlocked(selectedSpecIndex, unlockedMask)
                    && IsCustomVehicle(selectedSpecIndex))
                {
                    int rdCost = kCustomVehicleCost[selectedSpecIndex - kCustomSpecBase];
                    if (g_redDiamonds >= rdCost)
                    {
                        g_redDiamonds -= rdCost;
                        g_customMask |= (1ULL << (selectedSpecIndex - kCustomSpecBase));
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                }
                else if (researchRequested && !IsAircraftUnlocked(selectedSpecIndex, unlockedMask)
                    && !IsCustomVehicle(selectedSpecIndex)
                    && AircraftVariantOwner(selectedSpecIndex) < 0
                    && CanResearchAircraft(selectedSpecIndex, unlockedMask))
                {
                    int cost = GetAircraftUnlockCost(GetAircraftSpec(selectedSpecIndex));
                    if (thunderMetal >= cost)
                    {
                        thunderMetal -= cost;
                        unlockedMask |= (1ULL << AircraftUnlockBit(selectedSpecIndex));
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                }
            }

            if (previewSpecIndex != selectedSpecIndex)
            {
                ResetAircraft(previewCraft, {0.0f, 1.13f, 0.0f}, 0.0f, false, 90, 0, selectedSpecIndex);
                previewSpecIndex = selectedSpecIndex;
            }
            if (!previewMode) previewOrbitYaw += dt*0.14f;
            previewCraft.orientation = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, PI + 0.22f);
            previewCraft.propellerAngle += dt*(previewMode ? 6.0f : 16.0f);

            BeginDrawing();
            renderHangarBackdrop(false);
            DrawTechTreeMenu(screenWidth, screenHeight, selectedSpecIndex, thunderMetal, unlockedMask, treeScroll, menuNation, previewMode);
            EndDrawing();

            if (!previewMode && IsKeyPressed(KEY_L) && IsAircraftUnlocked(selectedSpecIndex, unlockedMask))
            {
                lan = LanSession{};
                lanChoosingRole = true;
                screen = GameScreen::LanLobby;
                continue;
            }
            if (!previewMode && startRequested && IsAircraftUnlocked(selectedSpecIndex, unlockedMask)) startSortie();

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::TankSelect)
        {
            if (mpTestMode)
            {
                static int mpArm = 0;
                if (++mpArm == 10)
                {
                    lan = LanSession{};
                    if (LanOpenBroadcastSocket(lan))
                    {
                        lan.tankMode = true;
                        lan.ffaMode = true;
                        int mpTree[kNationTankTreeSize];
                        GetNationTankTreeIndices(static_cast<Nation>(menuNation), mpTree);
                        lan.localSpecIndex = mpTree[selectedTankRow%kNationTankTreeSize];
                        lan.localNetId = static_cast<uint8_t>(GetRandomValue(2, 250));
                        lan.inLobby = true;
                        lan.discoveryTimer = 1.4f;
                        lan.discoveryDone = false;
                        printf("mp-test: entering discovery netId=%d\n", lan.localNetId); fflush(stdout);
                        screen = GameScreen::LanLobby;
                        continue;
                    }
                }
            }
            Nation nation = static_cast<Nation>(menuNation);
            int count = kNationTankTreeSize;
            int tankTreeSel[kNationTankTreeSize];
            GetNationTankTreeIndices(nation, tankTreeSel);
            Vector2 menuMouse = GetMousePosition();
            static double lastTankClickTime = 0.0;
            static int lastTankClickRow = -1;

            if (previewMode)
            {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
                {
                    Vector2 md = GetMouseDelta();
                    if (md.x != 0.0f || md.y != 0.0f)
                    {
                        previewOrbitYaw -= md.x*0.008f;
                        previewOrbitPitch = std::clamp(previewOrbitPitch + md.y*0.005f, 0.05f, 1.15f);
                    }
                }
                float wheel = GetMouseWheelMove();
                if (wheel != 0.0f)
                    previewOrbitZoom = std::clamp(previewOrbitZoom - wheel*0.09f, 0.55f, 1.8f);
            }

            if (IsKeyPressed(KEY_ESCAPE))
            {
                if (previewMode) previewMode = false;
                else
                {
                    previewMode = false;
                    screen = GameScreen::NationSelect;
                    continue;
                }
            }

            bool toggleRequested = IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
                && CheckCollisionPointRec(menuMouse, GetPreviewToggleRect(screenWidth));
            if (toggleRequested)
            {
                previewMode = !previewMode;
                if (previewMode)
                {
                    previewOrbitPitch = 0.30f;
                    previewOrbitZoom = 1.0f;
                }
            }

            if (!previewMode)
            {
                bool tankKeyboardNav = false;
                if (IsKeyPressed(KEY_UP))
                {
                    selectedTankRow = (selectedTankRow <= 0 || selectedTankRow >= count) ? count - 1 : selectedTankRow - 1;
                    tankKeyboardNav = true;
                }
                if (IsKeyPressed(KEY_DOWN))
                {
                    if (selectedTankRow >= count && selectedTankRow < count + kPremiumTankCount - 1) ++selectedTankRow;
                    else if (selectedTankRow >= count) selectedTankRow = 0;
                    else selectedTankRow = (selectedTankRow + 1)%count;
                    tankKeyboardNav = true;
                }
                float tankMaxScroll = GetTankTreeMaxScroll(screenWidth, screenHeight);
                tankTreeScroll -= GetMouseWheelMove()*64.0f;
                if (IsKeyDown(KEY_PAGE_UP)) tankTreeScroll -= 260.0f*dt;
                if (IsKeyDown(KEY_PAGE_DOWN)) tankTreeScroll += 260.0f*dt;
                tankTreeScroll = std::clamp(tankTreeScroll, 0.0f, tankMaxScroll);
                if (tankKeyboardNav && selectedTankRow < count)
                {
                    Rectangle selectedRect = GetTankNodeRect(tankTreeSel[selectedTankRow], screenWidth, screenHeight, tankTreeScroll);
                    float viewportTop = GetTechTreeTop(screenHeight);
                    float viewportBottom = GetTechTreeViewportBottom(screenHeight);
                    if (selectedRect.y < viewportTop) tankTreeScroll -= viewportTop - selectedRect.y;
                    if (selectedRect.y + selectedRect.height > viewportBottom)
                        tankTreeScroll += selectedRect.y + selectedRect.height - viewportBottom;
                    tankTreeScroll = std::clamp(tankTreeScroll, 0.0f, tankMaxScroll);
                }
                if (IsKeyPressed(KEY_N)) g_enemyNationPick = g_enemyNationPick >= 3 ? -1 : g_enemyNationPick + 1;
                if (IsKeyPressed(KEY_M)) g_enemyTierOffset = g_enemyTierOffset <= -2 ? 0 : g_enemyTierOffset - 1;
                if (IsKeyPressed(KEY_F)) g_ffaMode = g_ffaMode ? 0 : 1;

                bool deploy = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
                bool researchRequested = IsKeyPressed(KEY_R);
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !toggleRequested)
                {
                    bool switchedNation = false;
                    for (int n = 0; n < 4; ++n)
                    {
                        if (!CheckCollisionPointRec(menuMouse, GetTechNationTabRect(n, screenWidth))) continue;
                        if (menuNation != n)
                        {
                            menuNation = n;
                            nation = static_cast<Nation>(menuNation);
                            GetNationTankTreeIndices(nation, tankTreeSel);
                            selectedTankRow = 0;
                            tankTreeScroll = 0.0f;
                        }
                        switchedNation = true;
                    }
                    if (CheckCollisionPointRec(menuMouse, GetTechTypeTabRect(0, screenWidth)))
                    {
                        armourMode = false;
                        previewMode = false;
                        int row = IsCustomVehicle(selectedSpecIndex) ? 0 : selectedSpecIndex%kAircraftsPerNation;
                        menuNation = static_cast<int>(nation);
                        selectedSpecIndex = menuNation*kAircraftsPerNation + row;
                        screen = GameScreen::TechTree;
                        continue;
                    }
                    if (!switchedNation)
                    {
                        float viewportTop = GetTechTreeTop(screenHeight);
                        float viewportBottom = GetTechTreeViewportBottom(screenHeight);
                        for (int row = 0; row < count; ++row)
                        {
                            Rectangle rowRect = GetTankNodeRect(tankTreeSel[row], screenWidth, screenHeight, tankTreeScroll);
                            bool rowVisible = rowRect.y + rowRect.height > viewportTop && rowRect.y < viewportBottom;
                            if (rowVisible && CheckCollisionPointRec(menuMouse, rowRect))
                            {
                                double clickTime = GetTime();
                                if (selectedTankRow == row && lastTankClickRow == row
                                    && clickTime - lastTankClickTime < 0.35) deploy = true;
                                lastTankClickTime = clickTime;
                                lastTankClickRow = row;
                                selectedTankRow = row;
                            }
                        }
                        for (int pi = 0; pi < kPremiumTankCount; ++pi)
                        {
                            Rectangle pr = GetTankPremiumRect(pi, screenWidth, screenHeight, tankTreeScroll);
                            bool prVisible = pr.y + pr.height > viewportTop && pr.y < viewportBottom;
                            if (prVisible && CheckCollisionPointRec(menuMouse, pr))
                            {
                                int prRow = count + pi;
                                double clickTime = GetTime();
                                if (selectedTankRow == prRow && lastTankClickRow == prRow
                                    && clickTime - lastTankClickTime < 0.35) deploy = true;
                                lastTankClickTime = clickTime;
                                lastTankClickRow = prRow;
                                selectedTankRow = prRow;
                            }
                        }
                        if (CheckCollisionPointRec(menuMouse, GetStartButtonRect(screenWidth, screenHeight))) deploy = true;
                        if (CheckCollisionPointRec(menuMouse, GetResearchButtonRect(screenWidth, screenHeight))) researchRequested = true;
                        int mpSpec = (selectedTankRow >= count)
                            ? kPremiumTankBase + (selectedTankRow - count)%kPremiumTankCount
                            : tankTreeSel[selectedTankRow%count];
                        bool mpUnlocked = IsTankUnlocked(mpSpec, tankMask);
                        if (CheckCollisionPointRec(menuMouse, GetTankMultiplayerButtonRect(screenWidth, screenHeight)) && mpUnlocked)
                        {
                            lan = LanSession{};
                            if (LanOpenBroadcastSocket(lan))
                            {
                                lan.tankMode = true;
                                lan.ffaMode = true;
                                lan.localSpecIndex = mpSpec;
                                lan.localNetId = static_cast<uint8_t>(GetRandomValue(2, 250));
                                lan.inLobby = true;
                                lan.discoveryTimer = 1.4f;
                                lan.discoveryDone = false;
                                snprintf(lan.statusLine, sizeof(lan.statusLine), "Scanning the LAN for a battle...");
                                previewMode = false;
                                screen = GameScreen::LanLobby;
                                continue;
                            }
                        }
                    }
                }

                bool premiumSelected = selectedTankRow >= count;
                int specIndex = premiumSelected
                    ? kPremiumTankBase + (selectedTankRow - count)%kPremiumTankCount
                    : tankTreeSel[selectedTankRow%count];
                bool unlocked = IsTankUnlocked(specIndex, tankMask);
                if (researchRequested && !unlocked && premiumSelected)
                {
                    int rdCost = kPremiumTankCost[(selectedTankRow - count)%kPremiumTankCount];
                    if (g_redDiamonds >= rdCost)
                    {
                        g_redDiamonds -= rdCost;
                        g_customMask |= (1ULL << (8 + specIndex - kPremiumTankBase));
                        unlocked = true;
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                }
                else if (researchRequested && !unlocked && !premiumSelected && CanResearchTank(specIndex, tankMask))
                {
                    int cost = GetTankUnlockCost(GetTankSpec(specIndex));
                    if (thunderMetal >= cost)
                    {
                        thunderMetal -= cost;
                        tankMask |= (1ULL << TankUnlockBit(specIndex));
                        unlocked = true;
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                }
                if (deploy && unlocked)
                {
                    previewMode = false;
                    lobbySpecIndex = specIndex;
                    lobbyNation = nation;
                    screen = GameScreen::TankLobby;
                }
            }

            bool premiumForPreview = selectedTankRow >= count;
            int previewSpec = premiumForPreview
                ? kPremiumTankBase + (selectedTankRow - count)%kPremiumTankCount
                : tankTreeSel[selectedTankRow%count];
            if (previewTankSpecIndex != previewSpec)
            {
                ResetTank(previewTank, {0.0f, 0.065f, 0.0f}, 0.15f, false, 95, 0, previewSpec);
                previewTankSpecIndex = previewSpec;
            }
            float tankTime = static_cast<float>(GetTime());
            previewTank.hullYaw = 0.15f;
            previewTank.prevHullYaw = 0.15f;
            previewTank.turretYaw = 0.15f + sinf(tankTime*0.42f)*0.50f;
            previewTank.aimYaw = previewTank.turretYaw;
            previewTank.gunElevation = 0.05f + sinf(tankTime*0.31f)*0.035f;
            if (!previewMode) previewOrbitYaw += dt*0.14f;

            BeginDrawing();
            renderHangarBackdrop(true);
            DrawTankSelectMenu(screenWidth, screenHeight, nation, selectedTankRow, thunderMetal, tankMask, tankTreeScroll, previewMode);
            EndDrawing();

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::TankLobby)
        {
            bool deployNow = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
            if (IsKeyPressed(KEY_ESCAPE)) screen = GameScreen::TankSelect;
            int btnW = 320, btnH = 56;
            Rectangle btn = {screenWidth*0.5f - btnW*0.5f, static_cast<float>(screenHeight) - 108.0f, static_cast<float>(btnW), static_cast<float>(btnH)};
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), btn)) deployNow = true;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                for (int line = 0; line < 4; ++line)
                {
                    if (!CheckCollisionPointRec(GetMousePosition(), GetUpgradeButtonRect(screenWidth, screenHeight, line))) continue;
                    int cost = GetTankUpgradeCost(lobbySpecIndex, line);
                    if (cost > 0 && thunderMetal >= cost)
                    {
                        thunderMetal -= cost;
                        g_tankUpgrades[TankUnlockBit(lobbySpecIndex)][line] += 1;
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                }
            }

            if (deployNow)
            {
                ResetTankScenario(tanks, lobbySpecIndex, lobbyNation);
                tankShells.clear();
                effects.particles.clear();
                effects.debris.clear();
                score = 0;
                sortieMetal = 0;
                playerHitCount = 0;
                tankWaveTimer = 0.0f;
                hitMarkerTimer = 0.0f;
                playerHitTimer = 0.0f;
                lossTimer = 0.0f;
                ricochetTimer = 0.0f;
                screen = GameScreen::Combat;
                DisableCursor();
            }

            BeginDrawing();
            ClearBackground({14, 18, 12, 255});
            DrawTankLobby(screenWidth, screenHeight, lobbySpecIndex, lobbyNation, thunderMetal);
            EndDrawing();

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        if (screen == GameScreen::LanLobby && lan.tankMode)
        {
            Vector2 menuMouse = GetMousePosition();
            processLanPackets();
            float ldt = GetFrameTime();

            if (IsKeyPressed(KEY_ESCAPE))
            {
                LanClose(lan);
                lan = LanSession{};
                screen = GameScreen::TankSelect;
                continue;
            }

            // --- Discovery: hear a beacon -> client; silence -> host ---
            if (!lan.discoveryDone)
            {
                lan.discoveryTimer -= ldt;
                if (lan.joined)
                {
                    lan.discoveryDone = true;
                    LanJoinPacket join;
                    join.netId = lan.localNetId;
                    join.specIndex = lan.localSpecIndex;
                    LanFillJoinIdentity(join);
                    for (int i = 0; i < 4; ++i) LanSendBroadcast(lan, &join, sizeof(join));
                    snprintf(lan.statusLine, sizeof(lan.statusLine), "Joined - waiting for the host to launch");
                }
                else if (lan.discoveryTimer <= 0.0f)
                {
                    lan.isHost = true;
                    lan.localNetId = 1;
                    lan.joined = true;
                    lan.discoveryDone = true;
                    snprintf(lan.statusLine, sizeof(lan.statusLine), "Hosting - waiting for tankers on this network");
                }
            }

            // --- Host heartbeat + roster assembly ---
            int rosterCount = 0;
            LanLobbyEntry roster[kMaxLanPlayers] = {};
            if (lan.isHost && lan.discoveryDone)
            {
                roster[0] = {lan.localNetId, lan.localSpecIndex};
                rosterCount = 1;
                for (const LanPeer& peer : lan.peers)
                {
                    if (!peer.connected || rosterCount >= kMaxLanPlayers) continue;
                    roster[rosterCount++] = {peer.netId, peer.specIndex};
                }
                lan.beaconTimer -= ldt;
                if (lan.beaconTimer <= 0.0f)
                {
                    lan.beaconTimer = 0.5f;
                    LanLobbyPacket beacon;
                    beacon.playerCount = rosterCount;
                    beacon.hostNetId = lan.localNetId;
                    beacon.ffaMode = lan.ffaMode ? 1 : 0;
                    beacon.aiEnabled = 0;
                    beacon.hostToken = lan.hostToken;
                    for (int i = 0; i < rosterCount; ++i) beacon.players[i] = roster[i];
                    LanSendBroadcast(lan, &beacon, sizeof(beacon));
                }
                if (IsKeyPressed(KEY_F)) lan.ffaMode = !lan.ffaMode;
            }
            else if (!lan.isHost && lan.joined)
            {
                rosterCount = lan.lastLobby.playerCount;
                for (int i = 0; i < rosterCount && i < kMaxLanPlayers; ++i) roster[i] = lan.lastLobby.players[i];
                lan.beaconTimer -= ldt;
                if (lan.beaconTimer <= 0.0f)
                {
                    lan.beaconTimer = 1.5f;
                    LanJoinPacket rejoin;
                    rejoin.netId = lan.localNetId;
                    rejoin.specIndex = lan.localSpecIndex;
                    LanFillJoinIdentity(rejoin);
                    LanSendBroadcast(lan, &rejoin, sizeof(rejoin));
                }
            }

            if (mpTestMode)
            {
                static int lastRoster = -1;
                static bool roleLogged = false;
                if (lan.discoveryDone && !roleLogged)
                {
                    roleLogged = true;
                    printf("mp-test: role=%s netId=%d\n", lan.isHost ? "HOST" : "CLIENT", lan.localNetId);
                    fflush(stdout);
                }
                int rc = lan.isHost ? 1 + static_cast<int>(lan.peers.size()) : lan.lastLobby.playerCount;
                if (rc != lastRoster && lan.discoveryDone)
                {
                    lastRoster = rc;
                    printf("mp-test: roster=%d\n", rc);
                    fflush(stdout);
                }
            }
            int minPlayers = lan.ffaMode ? 3 : 2;
            if (mpTestMode) minPlayers = 2;  // two-instance harness

            // --- Launch ---
            bool wantStart = false;
            Rectangle startBtn = {screenWidth*0.5f - 190.0f, screenHeight*0.78f, 380.0f, 58.0f};
            if (lan.isHost && rosterCount >= minPlayers)
            {
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(menuMouse, startBtn)) wantStart = true;
                if (IsKeyPressed(KEY_ENTER)) wantStart = true;
                if (mpTestMode) wantStart = true;
            }
            if (wantStart || lanTankStartRequested)
            {
                if (lan.isHost)
                {
                    LanLobbyPacket finalBeacon;
                    finalBeacon.playerCount = rosterCount;
                    finalBeacon.hostNetId = lan.localNetId;
                    finalBeacon.ffaMode = lan.ffaMode ? 1 : 0;
                    finalBeacon.aiEnabled = 0;
                    finalBeacon.hostToken = lan.hostToken;
                    for (int i = 0; i < rosterCount; ++i) finalBeacon.players[i] = roster[i];
                    for (int i = 0; i < 3; ++i) LanSendBroadcast(lan, &finalBeacon, sizeof(finalBeacon));
                    LanStartPacket start;
                    start.ffaMode = lan.ffaMode ? 1 : 0;
                    start.aiEnabled = 0;
                    for (int i = 0; i < 4; ++i) LanSendBroadcast(lan, &start, sizeof(start));
                    lan.battleStarted = true;
                }
                else lan.ffaMode = lan.lastLobby.ffaMode != 0;

                // --- Battle setup: spawn by roster order, factions by mode ---
                int order = 0, myOrder = 0, total = rosterCount;
                for (int i = 0; i < rosterCount; ++i)
                    if (roster[i].netId == lan.localNetId) myOrder = i;
                (void)order;
                tanks.clear();
                tankShells.clear();
                effects.particles.clear();
                effects.debris.clear();
                float angle = (2.0f*PI*myOrder)/std::max(1, total);
                Vector3 spawn = {560.0f + cosf(angle)*180.0f, 0.0f, 340.0f + sinf(angle)*180.0f};
                int faction = lan.ffaMode ? lan.localNetId : (myOrder%2) + 1;
                Tank me;
                ResetTank(me, spawn, atan2f(-cosf(angle), -sinf(angle)), true, 1, faction, lan.localSpecIndex);
                me.netId = lan.localNetId;
                me.lives = 3;
                me.mpKills = 0;
                tanks.push_back(me);
                g_tankNetLocalId = lan.localNetId;
                g_tankNetActive = true;
                if (mpTestMode) { printf("mp-test: ENTERING BATTLE players=%d faction=%d\n", rosterCount, faction); fflush(stdout); }
                lanTankStartRequested = false;
                mpRespawnTimer = 0.0f;
                mpResult = 0;
                lastHitShooter = 0;
                score = 0;
                screen = GameScreen::Combat;
                armourMode = true;
                DisableCursor();
                continue;
            }

            // --- Draw: dark ember-styled roster room ---
            BeginDrawing();
            ClearBackground({10, 9, 8, 255});
            for (int i = 0; i < 28; ++i)
            {
                float px = fmodf(i*173.7f + static_cast<float>(GetTime())*12.0f, screenWidth + 60.0f) - 30.0f;
                float py = screenHeight - fmodf(i*97.3f + static_cast<float>(GetTime())*22.0f, screenHeight + 80.0f) + 20.0f;
                float glow = 0.4f + 0.6f*sinf(static_cast<float>(GetTime())*2.0f + i);
                DrawCircle(static_cast<int>(px), static_cast<int>(py), 1.5f + (i%3),
                           {255, static_cast<uint8_t>(110 + 40*glow), 30, static_cast<uint8_t>(46 + 40*glow)});
            }
            const char* title = "MULTIPLAYER BATTLEGROUP";
            DrawText(title, screenWidth/2 - MeasureText(title, 34)/2, 60, 34, {235, 210, 165, 255});
            const char* sub = !lan.discoveryDone ? "Scanning the LAN for a battle..." :
                (lan.isHost ? "You are the host" : "Connected to host");
            DrawText(sub, screenWidth/2 - MeasureText(sub, 17)/2, 106, 17, {170, 150, 120, 255});
            const char* mode = lan.ffaMode ? "FREE-FOR-ALL - first standing wins, 3 respawns each" : "TEAM BATTLE - 2 vs rest, 3 respawns each";
            DrawText(mode, screenWidth/2 - MeasureText(mode, 16)/2, 136, 16, {200, 150, 90, 255});
            if (lan.isHost)
                DrawText("[F] toggle mode", screenWidth/2 - MeasureText("[F] toggle mode", 13)/2, 160, 13, {130, 115, 95, 255});

            int rowY = 210;
            for (int i = 0; i < rosterCount; ++i)
            {
                Rectangle row = {screenWidth*0.5f - 280.0f, static_cast<float>(rowY), 560.0f, 46.0f};
                DrawRectangleRec(row, {22, 19, 15, 255});
                DrawRectangleLinesEx(row, 1.5f, {90, 70, 45, 255});
                char line[96];
                const TankSpec& pspec = GetTankSpec(roster[i].specIndex);
                snprintf(line, sizeof(line), "P%d  -  %s%s", roster[i].netId, pspec.name,
                         roster[i].netId == lan.localNetId ? "  (you)" : (roster[i].netId == 1 ? "  (host)" : ""));
                DrawText(line, static_cast<int>(row.x + 18), static_cast<int>(row.y + 14), 18, {225, 205, 170, 255});
                rowY += 54;
            }
            char countLine[64];
            snprintf(countLine, sizeof(countLine), "%d / %d minimum tankers", rosterCount, minPlayers);
            DrawText(countLine, screenWidth/2 - MeasureText(countLine, 15)/2, rowY + 12, 15,
                     rosterCount >= minPlayers ? Color{150, 210, 130, 255} : Color{190, 120, 90, 255});

            if (lan.isHost)
            {
                bool ready = rosterCount >= minPlayers;
                bool hov = ready && CheckCollisionPointRec(menuMouse, startBtn);
                DrawRectangleRec(startBtn, !ready ? Color{26, 24, 20, 255} : (hov ? Color{72, 50, 22, 255} : Color{46, 32, 16, 255}));
                DrawRectangleLinesEx(startBtn, 2.5f, !ready ? Color{70, 62, 50, 255} : (hov ? Color{255, 175, 60, 255} : Color{170, 110, 50, 255}));
                const char* st = "COMMENCE BATTLE";
                DrawText(st, static_cast<int>(startBtn.x + startBtn.width/2 - MeasureText(st, 21)/2),
                         static_cast<int>(startBtn.y + startBtn.height/2 - 10), 21,
                         ready ? Color{240, 215, 170, 255} : Color{110, 100, 85, 255});
            }
            else
            {
                const char* wt = "Waiting for the host to commence...";
                DrawText(wt, screenWidth/2 - MeasureText(wt, 17)/2, static_cast<int>(startBtn.y + 16), 17, {180, 160, 130, 255});
            }
            if (lan.statusLine[0])
                DrawText(lan.statusLine, 30, screenHeight - 34, 14, {120, 105, 85, 255});
            EndDrawing();
            continue;
        }

        if (screen == GameScreen::LanLobby)
        {
            Vector2 menuMouse = GetMousePosition();
            processLanPackets();

            if (IsKeyPressed(KEY_ESCAPE))
            {
                LanClose(lan);
                lan = LanSession{};
                screen = GameScreen::TechTree;
                continue;
            }

            if (lanChoosingRole)
            {
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    if (CheckCollisionPointRec(menuMouse, GetLanHostButtonRect(screenWidth, screenHeight)))
                    {
                        lan = LanSession{};
                        if (LanOpenSocket(lan, true))
                        {
                            lan.localSpecIndex = selectedSpecIndex;
                            lanChoosingRole = false;
                            snprintf(lan.statusLine, sizeof(lan.statusLine), "Hosting - waiting for pilots on this network");
                        }
                        else
                        {
                            snprintf(lan.statusLine, sizeof(lan.statusLine), "Could not open UDP port %d - already hosting?", kLanPort);
                        }
                    }
                    else if (CheckCollisionPointRec(menuMouse, GetLanJoinButtonRect(screenWidth, screenHeight)))
                    {
                        lanChoosingRole = false;
                        lan.joinLength = 0;
                        lan.joinBuffer[0] = '\0';
                    }
                }
            }
            else if (!lan.isHost && !lan.joined)
            {
                // Text entry for the host address.
                int key = GetCharPressed();
                while (key > 0)
                {
                    if ((key == '.') || (key >= '0' && key <= '9'))
                    {
                        if (lan.joinLength < 30)
                        {
                            lan.joinBuffer[lan.joinLength++] = static_cast<char>(key);
                            lan.joinBuffer[lan.joinLength] = '\0';
                        }
                    }
                    key = GetCharPressed();
                }
                if (IsKeyPressed(KEY_BACKSPACE) && lan.joinLength > 0) lan.joinBuffer[--lan.joinLength] = '\0';

                bool connectRequested = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
                Rectangle connectButton = {screenWidth*0.5f - 130.0f, screenHeight*0.5f, 260.0f, 50.0f};
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(menuMouse, connectButton)) connectRequested = true;

                if (connectRequested && lan.joinLength > 0)
                {
                    if (!lan.active && !LanOpenSocket(lan, false))
                    {
                        snprintf(lan.statusLine, sizeof(lan.statusLine), "Could not open a UDP socket");
                    }
                    else
                    {
                        lan.localNetId = static_cast<uint8_t>(GetRandomValue(2, 250));
                        lan.localSpecIndex = selectedSpecIndex;
                        lan.peers.clear();
                        LanPeer hostPeer;
                        hostPeer.address = LanMakeAddress(lan.joinBuffer, kLanPort);
                        hostPeer.netId = 1;
                        hostPeer.connected = true;
                        lan.peers.push_back(hostPeer);
                        lanJoinResendTimer = 0.0;
                        snprintf(lan.statusLine, sizeof(lan.statusLine), "Connecting to %s ...", lan.joinBuffer);
                    }
                }

                // Re-send the join request until the host answers with a lobby state.
                if (lan.active && !lan.joined && !lan.peers.empty())
                {
                    lanJoinResendTimer -= dt;
                    if (lanJoinResendTimer <= 0.0)
                    {
                        lanJoinResendTimer = 0.6;
                        LanJoinPacket join;
                        join.netId = lan.localNetId;
                        join.specIndex = selectedSpecIndex;
                        LanFillJoinIdentity(join);
                        LanSendPacket(lan, &join, sizeof(join), lan.peers[0].address);
                    }
                }
            }
            else
            {
                // In the room. Host controls; clients wait.
                if (lan.isHost)
                {
                    lanLobbyBroadcastTimer -= dt;
                    if (lanLobbyBroadcastTimer <= 0.0)
                    {
                        lanLobbyBroadcastTimer = 0.5;
                        LanLobbyPacket lobby;
                        lobby.aiEnabled = lan.aiEnabled ? 1 : 0;
                        lobby.hostNetId = lan.localNetId;
                        lobby.players[0] = {lan.localNetId, lan.localSpecIndex};
                        lobby.playerCount = 1;
                        for (const LanPeer& peer : lan.peers)
                        {
                            if (peer.connected && lobby.playerCount < kMaxLanPlayers)
                            {
                                lobby.players[lobby.playerCount++] = {peer.netId, peer.specIndex};
                            }
                        }
                        lan.lastLobby = lobby;
                        LanBroadcastToClients(lan, &lobby, sizeof(lobby));
                    }

                    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                    {
                        if (CheckCollisionPointRec(menuMouse, GetLanAiToggleRect(screenWidth, screenHeight)))
                        {
                            lan.aiEnabled = !lan.aiEnabled;
                            lanLobbyBroadcastTimer = 0.0;
                        }
                        if (CheckCollisionPointRec(menuMouse, GetLanStartButtonRect(screenWidth, screenHeight)))
                        {
                            lan.battleStarted = true;
                            LanStartPacket start;
                            start.aiEnabled = lan.aiEnabled ? 1 : 0;
                            LanBroadcastToClients(lan, &start, sizeof(start));
                            lanStartRequested = true;
                        }
                    }
                }
            }

            BeginDrawing();
            ClearBackground({8, 14, 24, 255});
            DrawLanLobby(screenWidth, screenHeight, lan, selectedSpecIndex, lanChoosingRole);
            EndDrawing();

            if (lanStartRequested)
            {
                lanStartRequested = false;
                SetupLanBattle(aircraft, lan, selectedSpecIndex);
                bullets.clear();
                missiles.clear();
                flares.clear();
                effects.particles.clear();
                effects.debris.clear();
                score = 0;
                sortieMetal = 0;
                playerHitCount = 0;
                waveResetTimer = 0.0f;
                hitMarkerTimer = 0.0f;
                playerHitTimer = 0.0f;
                lossTimer = 0.0f;
                virtualMouse = {screenWidth*0.5f, screenHeight*0.5f};
                screen = GameScreen::Combat;
                DisableCursor();
            }
            continue;
        }

        if (screen == GameScreen::Debrief)
        {
            Vector2 menuMouse = GetMousePosition();
            bool multiplayerDebrief = armourMode
                ? (g_tankNetActive && lan.active && lan.tankMode)
                : (lan.active && !lan.tankMode);
            bool returnToHq = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
            bool retrySortie = CheckCollisionPointRec(menuMouse, GetRetryButtonRect(screenWidth, screenHeight)) && !multiplayerDebrief;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                if (CheckCollisionPointRec(menuMouse, GetHqButtonRect(screenWidth, screenHeight))) returnToHq = true;
                if (!multiplayerDebrief && CheckCollisionPointRec(menuMouse, GetRetryButtonRect(screenWidth, screenHeight))) retrySortie = true;
            }

            BeginDrawing();
            ClearBackground({18, 10, 13, 255});
            if (armourMode && !tanks.empty()) DrawTankDebriefMenu(screenWidth, screenHeight, tanks[0], score, sortieMetal, thunderMetal, multiplayerDebrief);
            else DrawDebriefMenu(screenWidth, screenHeight, aircraft[0], score, sortieMetal, thunderMetal, multiplayerDebrief);
            EndDrawing();

            if (returnToHq)
            {
                screen = armourMode ? GameScreen::TankSelect : GameScreen::TechTree;
                    lossTimer = 0.0f;
            }
            else if (retrySortie)
            {
                if (armourMode && !tanks.empty())
                {
                    int retrySpec = tanks[0].specIndex;
                    Nation retryNation = GetTankSpec(retrySpec).nation;
                    ResetTankScenario(tanks, retrySpec, retryNation);
                    tankShells.clear();
                    effects.particles.clear();
                    effects.debris.clear();
                    score = 0;
                    sortieMetal = 0;
                    playerHitCount = 0;
                    hitMarkerTimer = 0.0f;
                    playerHitTimer = 0.0f;
                    ricochetTimer = 0.0f;
                    lossTimer = 0.0f;
                    screen = GameScreen::Combat;
                    DisableCursor();
                }
                else startSortie();
            }

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        // ================= TANK BATTLE =================
        if (screen == GameScreen::Combat && armourMode && !tanks.empty())
        {
            Tank& playerTank = tanks[0];
            float dt = GetFrameTime();
            dt = std::min(dt, 0.05f);
            const bool tankMultiplayer = g_tankNetActive && lan.active && lan.tankMode;

            if (IsKeyPressed(KEY_ESCAPE)) break;
            // Instant mid-battle restarts were removed: losses flow through the
            // debrief screen, whose RETRY button is the single restart path.
            if (IsKeyPressed(KEY_T))
            {
                g_tutorial.active = false;
                screen = GameScreen::TankSelect;
                    continue;
            }

            if (IsKeyPressed(KEY_V)) tankFirstPerson = !tankFirstPerson;

            // --- Player driving input ---
            if (trackTestMode && !playerTank.wreck)
            {
                // Exercise forward, reverse and pivot phases so the harness can
                // verify independent left/right track odometers numerically.
                float drivePhase = screenshotFrame/60.0f;
                float throttle = drivePhase < 2.0f ? 1.0f : (drivePhase < 3.5f ? -1.0f : 0.0f);
                float steer = drivePhase >= 4.0f && drivePhase < 6.0f ? 1.0f : 0.0f;
                DriveTank(playerTank, throttle, steer, dt);
            }
            if (tankTestMode && !playerTank.wreck)
            {
                // Test autopilot: lay onto the nearest hostile with the same
                // ballistic solution the AI uses, and fire when ready.
                Tank* testTarget = nullptr;
                float testBest = 1e9f;
                for (Tank& other : tanks)
                {
                    if (!other.active || other.wreck || other.faction == playerTank.faction) continue;
                    float d = Vector3Distance(other.position, playerTank.position);
                    if (d < testBest) { testBest = d; testTarget = &other; }
                }
                if (testTarget != nullptr)
                {
                    const TankSpec& playerSpec = GetTankSpec(playerTank.specIndex);
                    Vector3 toTarget = testTarget->position - playerTank.position;
                    float desiredYaw = atan2f(toTarget.x, toTarget.z);
                    // Tutorial harness: during the aiming exercise the perfect
                    // autopilot aim would barely move the turret — swing the
                    // aim point in a wide sweep so the traverse accumulates the
                    // way a new player's mouse-work would.
                    if (tutorialTestMode && g_tutorial.active && g_tutorial.phase == 0 && g_tutorial.step == 2)
                        desiredYaw += sinf(static_cast<float>(GetTime())*1.6f)*0.9f;
                    float yawErr = desiredYaw - playerTank.turretYaw;
                    while (yawErr > PI) yawErr -= 2.0f*PI;
                    while (yawErr < -PI) yawErr += 2.0f*PI;
                    float step = playerSpec.turretTraverse*dt;
                    playerTank.turretYaw += std::clamp(yawErr, -step, step);
                    float ft = testBest/playerSpec.gun.muzzleVelocity;
                    float drop = 4.9f*ft*ft;
                    float hd = (testTarget->position.y + 0.62f) - (playerTank.position.y + 1.66f);
                    float elev = atan2f(hd + drop, testBest);
                    playerTank.gunElevation += (elev - playerTank.gunElevation)*std::min(dt*4.0f, 1.0f);
                    // In the tutorial harness the trigger is held until the
                    // exercise actually calls for fire — an early kill would
                    // remove the only aim target and deadlock the aiming step.
                    bool harnessHoldFire = tutorialTestMode && g_tutorial.active && g_tutorial.phase == 0 && g_tutorial.step < 3;
                    if (!harnessHoldFire && fabsf(yawErr) < 0.03f && fabsf(elev - playerTank.gunElevation) < 0.0025f && playerTank.reloadTimer <= 0.0f)
                        FireTankGun(playerTank, tankShells, effects, false, cannonSound);
                }
            }
            if (tutorialTestMode && g_tutorial.active && !playerTank.wreck)
            {
                // Harness driver: spiral forward until the drive and hull
                // rotation steps are done, then close with the dummy while the
                // tank-test autopilot works the turret and trigger.
                float steer = 0.55f;
                float throttle = 0.8f;
                // Keep spiralling through the aim step too: the hull rotation
                // forces the autopilot to keep re-tracking the turret, which is
                // what the step measures. A stationary aligned tank would
                // deadlock the exercise.
                if (g_tutorial.step >= 3 && tanks.size() > 1)
                {
                    Vector3 toDummy = tanks[1].position - playerTank.position;
                    float desiredYaw = atan2f(toDummy.x, toDummy.z);
                    float err = desiredYaw - playerTank.hullYaw;
                    while (err > PI) err -= 2.0f*PI;
                    while (err < -PI) err += 2.0f*PI;
                    steer = std::clamp(err*2.0f, -0.5f, 0.5f);
                }
                DriveTank(playerTank, throttle, steer, dt);
            }
            if (!tankTestMode && !playerTank.wreck)
            {
                // Command architecture: input gathering produces a command, the
                // simulation consumes it. Keys never touch sim state directly —
                // this is the same unit the network server will receive.
                TankCommand cmd;
                if (IsKeyDown(KEY_W)) cmd.throttle += 1.0f;
                if (IsKeyDown(KEY_S)) cmd.throttle -= 1.0f;
                if (IsKeyDown(KEY_A)) cmd.steer -= 1.0f;
                if (IsKeyDown(KEY_D)) cmd.steer += 1.0f;

                // Mouse moves the aim point instantly — the camera and crosshair
                // follow it. The turret itself is heavy steel: it slews toward the
                // aim at the real traverse rate, always trailing the camera.
                Vector2 mouseDelta = GetMouseDelta();
                cmd.aimYawDelta = -mouseDelta.x*0.0028f;
                cmd.aimElevationDelta = -mouseDelta.y*0.0022f;

                // Shell nature selection: 1 AP, 2 APCR, 3 HE.
                if (IsKeyPressed(KEY_ONE)) cmd.shellType = static_cast<int>(TankShellType::AP);
                if (IsKeyPressed(KEY_TWO)) cmd.shellType = static_cast<int>(TankShellType::APCR);
                if (IsKeyPressed(KEY_THREE)) cmd.shellType = static_cast<int>(TankShellType::HE);

                // Right click fires the main gun; SPACE hosing the coaxial
                // machine gun — the finisher for holed machines and tracks.
                cmd.fireMain = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
                cmd.fireMg = IsKeyDown(KEY_SPACE);
                ApplyTankCommand(playerTank, cmd, tankShells, effects, dt, true, cannonSound, machineGunSound);
                if (cmd.fireMg)
                {
                    static float mgAudioTimer = 0.0f;
                    mgAudioTimer -= dt;
                    if (mgAudioTimer <= 0.0f)
                    {
                        PlaySound(machineGunSound);
                        mgAudioTimer = 0.075f;
                    }
                }
            }

            // --- Simulation ---
            ResolveTankObstacleCollision(playerTank, tankObstacles);
            playerTank.reloadTimer = std::max(0.0f, playerTank.reloadTimer - dt);
            for (Tank& tank : tanks)
            {
                if (tank.remoteControlled) continue;  // state arrives over the wire
                if (!tank.player) tank.reloadTimer = std::max(0.0f, tank.reloadTimer - dt);
                // Training dummies are passive steel: no AI, no return fire.
                if (!(g_tutorial.active && !tank.player))
                    UpdateTankAI(tank, tanks, tankShells, effects, dt, cannonSound);
                UpdateTankPhysics(tank, dt);
                ResolveTankObstacleCollision(tank, tankObstacles);
                UpdateTankBurning(tank, effects, dt);

                // Dust kicked up behind the drive sprockets — the weight and
                // speed of thirty tons moving reads in the dirt it throws.
                if (!tank.wreck && fabsf(tank.speed) > 2.0f)
                {
                    tank.smokeAccumulator += dt*fabsf(tank.speed)*0.55f;
                    if (tank.smokeAccumulator >= 1.0f)
                    {
                        tank.smokeAccumulator = fmodf(tank.smokeAccumulator, 1.0f);
                        const TankSpec& dustSpec = GetTankSpec(tank.specIndex);
                        Vector3 back = TankHullForward(tank.hullYaw)*(-dustSpec.length*0.45f);
                        Vector3 right = {cosf(tank.hullYaw), 0.0f, -sinf(tank.hullYaw)};
                        // Both treads throw dirt — one plume per side per pulse.
                        for (float side : {-1.0f, 1.0f})
                        {
                            Vector3 at = tank.position + back + right*(side*dustSpec.width*0.42f) + Vector3{0.0f, 0.3f, 0.0f};
                            effects.SpawnSmoke(at, {RandomFloat(-0.8f, 0.8f), RandomFloat(1.2f, 2.4f), RandomFloat(-0.8f, 0.8f)},
                                               1.1f, RandomFloat(1.2f, 2.0f), {148, 128, 96, 110});
                        }
                    }
                }

                // Crude tank-vs-tank separation so they never overlap.
                for (Tank& other : tanks)
                {
                    if (other.id == tank.id || !other.active) continue;
                    Vector3 apart = tank.position - other.position;
                    apart.y = 0.0f;
                    float gap = Vector3Length(apart);
                    float minimum = 5.6f;
                    if (gap < minimum && gap > 0.01f)
                    {
                        tank.position += apart/gap*((minimum - gap)*0.5f);
                    }
                }
            }

            // Spotting: an enemy is marked only while someone in the player's
            // faction can actually see it — woodland and buildings hide tanks.
            // The mark lingers a couple of seconds after contact breaks.
            for (Tank& spotted : tanks)
            {
                if (spotted.faction == playerTank.faction || spotted.wreck || !spotted.active) continue;
                bool visible = false;
                for (const Tank& observer : tanks)
                {
                    if (observer.faction != playerTank.faction || observer.wreck || !observer.active) continue;
                    if (TankCanSpot(tankObstacles, observer.position, spotted.position, 950.0f))
                    {
                        visible = true;
                        break;
                    }
                }
                if (visible) spotted.spottedTimer = 2.5f;
                else spotted.spottedTimer = std::max(0.0f, spotted.spottedTimer - dt);
            }

            int tankPlayerScore = 0;
            UpdateTankShells(tankShells, tanks, effects, dt, explosionSound, hitMarkerTimer, playerHitTimer, playerHitCount,
                             score, tankPlayerScore, thunderMetal, sortieMetal, ricochetTimer);
            effects.Update(dt);

            // ═══ Multiplayer battle sync ═══
            if (tankMultiplayer)
            {
                mpStateTimer -= dt;
                if (mpStateTimer <= 0.0f)
                {
                    mpStateTimer = 1.0f/15.0f;
                    LanTankStatePacket pkt;
                    pkt.netId = lan.localNetId;
                    pkt.specIndex = playerTank.specIndex;
                    pkt.faction = playerTank.faction;
                    pkt.px = playerTank.position.x; pkt.py = playerTank.position.y; pkt.pz = playerTank.position.z;
                    pkt.hullYaw = playerTank.hullYaw;
                    pkt.turretYaw = playerTank.turretYaw;
                    pkt.speed = playerTank.speed;
                    pkt.hitpoints = playerTank.hitpoints;
                    pkt.wreck = playerTank.wreck ? 1 : 0;
                    pkt.lives = playerTank.lives;
                    pkt.kills = playerTank.mpKills;
                    LanBroadcastTankState(lan, pkt);
                }
                LanFlushTankHits(lan);
                processLanPackets();

                // Fire-event broadcast: reload jumping from zero means a shot.
                {
                    static float prevReload = 0.0f;
                    if (prevReload <= 0.0f && playerTank.reloadTimer > 0.5f && !playerTank.wreck)
                    {
                        LanTankFirePacket fire;
                        fire.netId = lan.localNetId;
                        Vector3 fwd = {sinf(playerTank.turretYaw)*cosf(playerTank.gunElevation),
                                       sinf(playerTank.gunElevation),
                                       cosf(playerTank.turretYaw)*cosf(playerTank.gunElevation)};
                        const TankSpec& fireSpec = GetTankSpec(playerTank.specIndex);
                        fire.px = playerTank.position.x + fwd.x*fireSpec.length*0.5f;
                        fire.py = playerTank.position.y + 1.8f;
                        fire.pz = playerTank.position.z + fwd.z*fireSpec.length*0.5f;
                        fire.dx = fwd.x; fire.dy = fwd.y; fire.dz = fwd.z;
                        LanBroadcastTankFire(lan, fire);
                    }
                    prevReload = playerTank.reloadTimer;
                }

                // Death accounting: a wreck transition costs a life and the
                // owner broadcasts the kill credit once.
                if (playerTank.wreck && !playerTank.wreckCounted)
                {
                    playerTank.wreckCounted = true;
                    playerTank.lives = std::max(0, playerTank.lives - 1);
                    LanTankHitPacket credit;
                    credit.victimNetId = lan.localNetId;
                    credit.shooterNetId = static_cast<uint8_t>(lastHitShooter);
                    credit.damage = 0.0f;
                    for (int i = 0; i < 3; ++i) LanBroadcastTankHit(lan, credit);
                    mpRespawnTimer = 0.0f;
                }
                if (playerTank.wreck && playerTank.lives > 0)
                {
                    mpRespawnTimer += dt;
                    if (mpRespawnTimer >= 4.0f)
                    {
                        mpRespawnTimer = 0.0f;
                        int keepLives = playerTank.lives;
                        int keepKills = playerTank.mpKills;
                        int spec = playerTank.specIndex;
                        int faction = playerTank.faction;
                        Vector3 spawn = {560.0f + RandomFloat(-140.0f, 140.0f), 0.0f, 340.0f + RandomFloat(-140.0f, 140.0f)};
                        ResetTank(playerTank, spawn, RandomFloat(-PI, PI), true, 1, faction, spec);
                        playerTank.netId = lan.localNetId;
                        playerTank.lives = keepLives;
                        playerTank.mpKills = keepKills;
                        lastHitShooter = 0;
                    }
                }

                // Win check: count players still standing by netId.
                int standingNet[16] = {};
                int standingCount = 0;
                int standingFaction[16] = {};
                for (const Tank& t : tanks)
                {
                    if (t.netId == 0 || t.lives <= 0) continue;
                    bool seen = false;
                    for (int i = 0; i < standingCount; ++i) if (standingNet[i] == t.netId) seen = true;
                    if (!seen && standingCount < 16)
                    {
                        standingNet[standingCount] = t.netId;
                        standingFaction[standingCount] = t.faction;
                        ++standingCount;
                    }
                }
                int totalPlayers = 0;
                {
                    int seen[16] = {};
                    for (const Tank& t : tanks)
                    {
                        if (t.netId == 0) continue;
                        bool dup = false;
                        for (int i = 0; i < totalPlayers; ++i) if (seen[i] == t.netId) dup = true;
                        if (!dup && totalPlayers < 16) seen[totalPlayers++] = t.netId;
                    }
                }
                if (mpTestMode)
            {
                static int lastRoster = -1;
                static bool roleLogged = false;
                if (lan.discoveryDone && !roleLogged)
                {
                    roleLogged = true;
                    printf("mp-test: role=%s netId=%d\n", lan.isHost ? "HOST" : "CLIENT", lan.localNetId);
                    fflush(stdout);
                }
                int rc = lan.isHost ? 1 + static_cast<int>(lan.peers.size()) : lan.lastLobby.playerCount;
                if (rc != lastRoster && lan.discoveryDone)
                {
                    lastRoster = rc;
                    printf("mp-test: roster=%d\n", rc);
                    fflush(stdout);
                }
            }
            int minPlayers = lan.ffaMode ? 3 : 2;
            if (mpTestMode) minPlayers = 2;  // two-instance harness
                if (totalPlayers >= minPlayers && mpResult == 0)
                {
                    bool decided = false;
                    bool iWon = false;
                    if (lan.ffaMode)
                    {
                        if (standingCount == 1)
                        {
                            decided = true;
                            iWon = standingNet[0] == lan.localNetId;
                        }
                    }
                    else
                    {
                        bool oneTeam = standingCount > 0;
                        for (int i = 1; i < standingCount; ++i)
                            if (standingFaction[i] != standingFaction[0]) oneTeam = false;
                        if (oneTeam && standingCount > 0)
                        {
                            decided = true;
                            for (int i = 0; i < standingCount; ++i)
                                if (standingNet[i] == lan.localNetId) iWon = true;
                        }
                    }
                    if (decided) mpResult = iWon ? 1 : 2;
                }
            }

            // Hits to Thunder Metal, era-scaled like the aircraft: a 2040s
            // vehicle earns double what a 1940 vehicle earns per hit. Training
            // hits pay nothing — the reward is the one-time completion bonus.
            if (playerHitCount > 0)
            {
                if (!g_tutorial.active)
                {
                    float tankEraScale = GetEraRewardScale(GetTankSpec(playerTank.specIndex).year);
                    int tankHitReward = static_cast<int>(playerHitCount*100*tankEraScale);
                    thunderMetal += tankHitReward;
                    sortieMetal += tankHitReward;
                    progressDirty = true;
                }
                playerHitCount = 0;
            }

            // Wave reinforcement: fresh enemy armour rolls in once the field is clear.
            int aliveEnemies = 0;
            for (const Tank& tank : tanks)
            {
                if (!tank.player && tank.faction == 1 && tank.active && !tank.wreck) ++aliveEnemies;
            }
            if (!g_tankNetActive && !g_tutorial.active && aliveEnemies < 4)
            {
                tankWaveTimer += dt;
                if (tankWaveTimer > 7.0f)
                {
                    tankWaveTimer = 0.0f;
                    Nation playerNation = GetTankSpec(playerTank.specIndex).nation;
                    int nextId = 100;
                    for (const Tank& tank : tanks) nextId = std::max(nextId, tank.id + 1);
                    for (int i = 0; i < 5; ++i)
                    {
                        Tank reinforcement;
                        float angle = RandomFloat(-0.9f, 0.9f);
                        int spec = PickEnemySpec(playerTank.specIndex, playerNation, GetRandomValue(-1, 1)*std::min(1, std::max(0, g_enemyTierOffset + 1)));
                        int faction = g_ffaMode ? (20 + nextId + i) : 1;
                        ResetTank(reinforcement, {playerTank.position.x - 160.0f + i*34.0f + angle*100.0f, 0.0f, playerTank.position.z - 460.0f - (i%2)*30.0f},
                                  0.0f, false, nextId + i, faction, spec);
                        // Face roughly toward the player.
                        Vector3 toPlayer = playerTank.position - reinforcement.position;
                        reinforcement.hullYaw = atan2f(toPlayer.x, toPlayer.z);
                        reinforcement.turretYaw = reinforcement.hullYaw;
                        tanks.push_back(reinforcement);
                    }
                }
            }
            else tankWaveTimer = 0.0f;

            // Throttled save, same as the aircraft pipeline.
            if (progressDirty)
            {
                saveTimer += dt;
                if (saveTimer > 1.0f)
                {
                    SaveProgress(thunderMetal, unlockedMask, tankMask);
                    progressDirty = false;
                    saveTimer = 0.0f;
                }
            }

            // --- Death and debrief ---
            if (playerTank.wreck && (!tankMultiplayer || playerTank.lives <= 0)) lossTimer += dt;
            else lossTimer = 0.0f;
            if (lossTimer > 1.9f)
            {
                if (progressDirty)
                {
                    SaveProgress(thunderMetal, unlockedMask, tankMask);
                    progressDirty = false;
                    saveTimer = 0.0f;
                }
                screen = GameScreen::Debrief;
                    continue;
            }

            hitMarkerTimer = std::max(0.0f, hitMarkerTimer - dt);
            playerHitTimer = std::max(0.0f, playerHitTimer - dt);
            ricochetTimer = std::max(0.0f, ricochetTimer - dt);
            g_killAnalysis.timer = std::max(0.0f, g_killAnalysis.timer - dt);

            // Cannon recoil: the reload timer jumping away from zero means
            // the main gun fired this frame — the whole world kicks once.
            // Nearby shells and exploding armour add their own rattle through
            // the shockwave scan, exactly as in the air war.
            {
                static float shakePrevReload = 0.0f;
                if (shakePrevReload <= 0.0f && playerTank.reloadTimer > 0.5f && !playerTank.wreck)
                    shake = std::max(shake, 0.10f);
                shakePrevReload = playerTank.reloadTimer;
            }
            for (const EffectSystem::Shockwave& wave : effects.shockwaves)
            {
                if (wave.life < wave.maxLife - dt*1.5f) continue;
                float distance = Vector3Distance(wave.position, playerTank.position);
                float reach = 120.0f + wave.maxRadius*3.0f;
                if (distance < reach)
                {
                    float blast = (1.0f - distance/reach)*std::min(1.0f, wave.maxRadius/55.0f);
                    shake = std::max(shake, blast*0.30f);
                }
            }
            if (playerHitTimer > 0.0f) shake = std::max(shake, 0.045f);
            shake = std::max(0.0f, shake - dt*0.22f);
            UpdateCombatTexts(dt);

            // --- Camera ---
            // The camera rides the aim point — it answers the mouse instantly.
            // The gun itself trails behind at the real traverse rate, so you
            // watch the barrel swing onto target like a gunner waiting on the
            // hydraulic drive.
            float elevationCos = cosf(playerTank.aimElevation);
            Vector3 gunDirection = {sinf(playerTank.aimYaw)*elevationCos, sinf(playerTank.aimElevation), cosf(playerTank.aimYaw)*elevationCos};
            Vector3 turretForward = {sinf(playerTank.aimYaw), 0.0f, cosf(playerTank.aimYaw)};
            float boreCos = cosf(playerTank.gunElevation);
            Vector3 boreDirection = {sinf(playerTank.turretYaw)*boreCos, sinf(playerTank.gunElevation), cosf(playerTank.turretYaw)*boreCos};
            Camera3D camera = {};
            if (tankFirstPerson)
            {
                // Gunner sight: perched at the turret roof, looking straight
                // down the bore. A tighter field of view, like a gunsight.
                camera.position = playerTank.position + turretForward*0.6f + Vector3{0.0f, 2.1f, 0.0f};
                camera.target = camera.position + gunDirection*30.0f;
                camera.fovy = 34.0f;
            }
            else if (tankTestMode && tankCloseup)
            {
                float orbit = static_cast<float>(GetTime())*0.3f;
                camera.position = playerTank.position + Vector3{sinf(orbit)*9.0f, 3.2f, cosf(orbit)*9.0f};
                camera.target = playerTank.position + Vector3{0.0f, 1.2f, 0.0f};
                camera.fovy = 50.0f;
            }
            else
            {
                camera.position = playerTank.position - turretForward*12.0f + Vector3{0.0f, 4.6f, 0.0f};
                camera.target = playerTank.position + gunDirection*24.0f + Vector3{0.0f, 1.2f, 0.0f};
                camera.fovy = 58.0f;
            }
            camera.up = {0.0f, 1.0f, 0.0f};
            camera.projection = CAMERA_PERSPECTIVE;
            // Recoil and blast shake: mostly a target jolt so the world shivers
            // without the camera itself sliding off the hull.
            if (shake > 0.0f)
            {
                camera.target.x += RandomFloat(-shake, shake)*2.6f;
                camera.target.y += RandomFloat(-shake, shake)*2.2f;
                camera.target.z += RandomFloat(-shake, shake)*2.6f;
            }

            // --- Render ---
            bool shadowsOk = SunShadowsReady();
            if (shadowsOk)
            {
                SetTerrainDepthShaderOverride(terrain, SunShadowDepthShader());
                SunShadowsBegin(camera.position, sunDirection);
                DrawTerrainCasterGeometry(terrain);
                DrawTankObstacles(tankObstacles, terrain);
                for (const Tank& tank : tanks)
                {
                    if (!tank.active) continue;
                    DrawTankVehicle(tank);
                }
                SunShadowsEnd();
                SetTerrainDepthShaderOverride(terrain, worldShader);
                SunShadowsApply(worldShader);
            }

            bool usePost = PostPipelineReady();
            if (usePost) PostSceneBegin();
            else BeginDrawing();
            ClearBackground({112, 169, 214, 255});
            BeginMode3D(camera);
            DrawSkyDome(camera.position, sunDirection);
            EndMode3D();
            float tankFogDensity = 0.00042f;
            SetShaderValue(worldShader, locFogDensity, &tankFogDensity, SHADER_UNIFORM_FLOAT);
            SetShaderValue(worldShader, locViewPos, &camera.position, SHADER_UNIFORM_VEC3);
            CollectSceneLights(effects, aircraft, &tanks, static_cast<float>(GetTime()));
            ApplySceneLights(worldShader);
            BeginShaderMode(worldShader);
            if (shadowsOk) SunShadowsBindDepthTexture();
            g_cameraPosition = camera.position;
            BeginMode3D(camera);
            DrawTerrain(trees, terrain, false);
            DrawAirfieldGuns();
            drawSpaceStationsUnlit(shadowsOk);
            DrawClouds(clouds, camera, particleTexture, sunDirection);
            DrawTankObstacles(tankObstacles, terrain);
            {
                float rimHigh = 1.0f;
                float rimLow = 0.30f;
                if (g_locRimBoost >= 0) SetShaderValue(worldShader, g_locRimBoost, &rimHigh, SHADER_UNIFORM_FLOAT);
                for (const Tank& tank : tanks)
                {
                    if (!tank.active) continue;
                    if (tankFirstPerson && tank.player) continue;
                    DrawTankVehicle(tank);
                }
                if (g_locRimBoost >= 0) SetShaderValue(worldShader, g_locRimBoost, &rimLow, SHADER_UNIFORM_FLOAT);
            }
            DrawTankShells(tankShells);
            // The kill shot leaves a lingering tracer — you watch the exact line
            // the shell took into the target while the banner is up.
            if (g_killAnalysis.timer > 0.5f)
            {
                float fade = std::clamp((g_killAnalysis.timer - 0.5f)/2.0f, 0.0f, 1.0f);
                Color beam = {255, 120, 60, static_cast<unsigned char>(190*fade)};
                Vector3 from = g_killAnalysis.muzzle;
                Vector3 to = g_killAnalysis.impact;
                for (int seg = 0; seg < 3; ++seg)
                {
                    float t0 = seg/3.0f;
                    float t1 = (seg + 0.72f)/3.0f;
                    Vector3 a = from + (to - from)*t0;
                    Vector3 b = from + (to - from)*t1;
                    DrawLine3D(a, b, beam);
                    DrawLine3D(a + Vector3{0.0f, 0.05f, 0.0f}, b + Vector3{0.0f, 0.05f, 0.0f}, beam);
                }
                DrawSphere(to, 0.35f, {255, 90, 50, static_cast<unsigned char>(230*fade)});
            }
            DrawEffects(effects, camera, particleTexture);
            EndMode3D();
            EndShaderMode();
            if (usePost)
            {
                PostSceneEnd();
                BeginDrawing();
                PostPresentScreen(screenWidth, screenHeight);
            }
            else DrawVignette(screenWidth, screenHeight, 0.8f);

            // Tank markers: same language as the air war - red diamonds hostile,
            // blue circles allied, integrity bars underneath.
            Vector3 cameraForward = SafeNormalize(camera.target - camera.position, {0.0f, 0.0f, -1.0f});
            for (const Tank& tank : tanks)
            {
                if (!tank.active || tank.player || tank.wreck) continue;
                bool hostileFaction = tank.faction != playerTank.faction;
                if (hostileFaction && tank.spottedTimer <= 0.0f) continue;
                Vector3 toTank = tank.position - camera.position;
                if (Vector3DotProduct(toTank, cameraForward) <= 0.0f) continue;
                float distance = Vector3Distance(tank.position, playerTank.position);
                if (distance > 1200.0f) continue;
                Vector2 screenPos = GetWorldToScreen(tank.position + Vector3{0.0f, 2.6f, 0.0f}, camera);
                int x = static_cast<int>(screenPos.x);
                int y = static_cast<int>(screenPos.y);
                if (x < 30 || x > screenWidth - 30 || y < 30 || y > screenHeight - 30) continue;
                bool hostile = tank.faction != playerTank.faction;
                bool flashing = hostile && playerHitTimer > 0.0f && hitMarkerTimer > 0.0f;
                Color markerColor = flashing ? Color{255, 240, 150, 255} : (hostile ? Color{235, 80, 70, 220} : Color{80, 140, 255, 220});
                if (hostile)
                {
                    DrawLine(x - 7, y, x, y - 7, markerColor);
                    DrawLine(x, y - 7, x + 7, y, markerColor);
                    DrawLine(x + 7, y, x, y + 7, markerColor);
                    DrawLine(x, y + 7, x - 7, y, markerColor);
                }
                else
                {
                    DrawCircleLines(x, y, 6, markerColor);
                    DrawCircleLines(x, y, 3, markerColor);
                }
                // Integrity bar.
                const TankSpec& markerSpec = GetTankSpec(tank.specIndex);
                float integrity = std::clamp(tank.hitpoints/markerSpec.hitpoints, 0.0f, 1.0f);
                if (hostile && distance < 900.0f)
                {
                    DrawRectangle(x - 16, y + 10, 32, 4, Color{0, 0, 0, 130});
                    Color hpColor = integrity > 0.55f ? Color{110, 220, 110, 230} : (integrity > 0.25f ? Color{230, 190, 80, 230} : Color{235, 90, 70, 230});
                    DrawRectangle(x - 16, y + 10, static_cast<int>(32*integrity), 4, hpColor);
                }
                if (distance < 700.0f)
                {
                    const char* label = TextFormat("%s %dm", hostile ? markerSpec.name : "ALLY", static_cast<int>(distance));
                    DrawText(label, x - MeasureText(label, 11)/2, y - 24, 11, markerColor);
                }
                // LAN nametag above remote player-controlled tanks, with the
                // golden #OWNER badge when that peer is the account owner.
                if (tank.remoteControlled && tank.netId > 0)
                {
                    const char* nameText = TextFormat("P%d", tank.netId);
                    int nameWidth = MeasureText(nameText, 12);
                    int nameY = y - 40;
                    DrawText(nameText, x - nameWidth/2, nameY, 12, Color{235, 235, 220, 230});
                    bool peerOwner = false;
                    for (const LanPeer& peer : lan.peers)
                    {
                        if (peer.netId == tank.netId && LanPeerIsOwner(peer)) { peerOwner = true; break; }
                    }
                    if (peerOwner) DrawOwnerBadge(x - nameWidth/2 - 4, nameY - 16, 11);
                }
            }

            // Crosshair with shell-drop reference ticks.
            int cx = screenWidth/2;
            int cy = screenHeight/2;

            // --- Minimap ---
            // Fixed extent over the battlefield, north up. Enemies appear only
            // while spotted — the map shows what your faction knows, not what
            // it guesses.
            {
                int mapSize = 132;
                int mapX = screenWidth - mapSize - 16;
                int mapY = 68;
                DrawRectangle(mapX - 2, mapY - 2, mapSize + 4, mapSize + 4, Color{8, 12, 8, 150});
                DrawRectangleLines(mapX - 2, mapY - 2, mapSize + 4, mapSize + 4, Color{160, 170, 150, 130});
                // World extent: x 180-680, z -340..+340.
                auto mapPoint = [&](float wx, float wz, int& sx, int& sy) {
                    sx = mapX + static_cast<int>((wx - 180.0f)/500.0f*mapSize);
                    sy = mapY + static_cast<int>((wz + 340.0f)/680.0f*mapSize);
                };
                for (const TankObstacle& obstacle : tankObstacles)
                {
                    int ox = 0;
                    int oy = 0;
                    mapPoint(obstacle.x, obstacle.z, ox, oy);
                    int ow = std::max(2, static_cast<int>(obstacle.w/500.0f*mapSize));
                    int od = std::max(2, static_cast<int>(obstacle.d/680.0f*mapSize));
                    Color oc = obstacle.kind == 2 ? Color{50, 110, 50, 170} : Color{130, 115, 95, 190};
                    DrawRectangle(ox - ow/2, oy - od/2, ow, od, oc);
                }
                for (const Tank& dot : tanks)
                {
                    if (!dot.active || dot.wreck) continue;
                    bool dotHostile = dot.faction != playerTank.faction;
                    if (dotHostile && dot.spottedTimer <= 0.0f) continue;
                    int dx = 0;
                    int dy = 0;
                    mapPoint(dot.position.x, dot.position.z, dx, dy);
                    if (dot.player)
                    {
                        // White wedge pointing along the hull.
                        float wy = dot.hullYaw;
                        Vector2 tip = {static_cast<float>(dx) + sinf(wy)*6.0f, static_cast<float>(dy) + cosf(wy)*6.0f};
                        Vector2 left = {static_cast<float>(dx) + sinf(wy + 2.5f)*4.5f, static_cast<float>(dy) + cosf(wy + 2.5f)*4.5f};
                        Vector2 right = {static_cast<float>(dx) + sinf(wy - 2.5f)*4.5f, static_cast<float>(dy) + cosf(wy - 2.5f)*4.5f};
                        DrawTriangle(tip, left, right, WHITE);
                    }
                    else
                    {
                        DrawCircle(dx, dy, 2.4f, dotHostile ? Color{235, 80, 70, 235} : Color{80, 140, 255, 235});
                    }
                }
            }

            // --- Penetration indicator ---
            // March the true ballistic arc of the currently selected shell and
            // find the first thing it would strike. If that's a tank, evaluate
            // the exact armour face the hit would land on — same maths as the
            // live resolution — and colour the verdict green or red.
            const TankSpec& aimSpec = GetTankSpec(playerTank.specIndex);
            Tank* aimedTank = nullptr;
            Vector3 aimedPoint = {0.0f, 0.0f, 0.0f};
            float aimedTravel = 0.0f;
            {
                float aimPen = 0.0f;
                float aimDamage = 0.0f;
                float aimVelocity = 0.0f;
                GetShellStats(aimSpec.gun, static_cast<TankShellType>(playerTank.shellType), aimPen, aimDamage, aimVelocity);
                Vector3 muzzle = playerTank.position + Vector3{0.0f, 1.66f, 0.0f} + boreDirection*(aimSpec.length*0.72f);
                Vector3 velocity = boreDirection*aimVelocity;
                Vector3 sample = muzzle;
                float stepTime = 0.011f;
                // The marcher now always lands somewhere: a tank, cover, the
                // dirt, or max travel — the crosshair projects wherever the
                // shell genuinely ends up instead of trusting screen centre.
                aimedPoint = muzzle + boreDirection*800.0f;
                aimedTravel = 800.0f;
                for (int step = 0; step < 160 && aimedTank == nullptr; ++step)
                {
                    velocity.y -= 9.8f*stepTime;
                    sample += velocity*stepTime;
                    aimedPoint = sample;
                    aimedTravel = Vector3Distance(sample, muzzle);
                    if (sample.y <= 0.0f) break;
                    bool blockedByCover = false;
                    for (const TankObstacle& obstacle : tankObstacles)
                    {
                        if (obstacle.kind == 2) continue;
                        if (TankPointInObstacle(obstacle, sample.x, sample.y, sample.z)) { blockedByCover = true; break; }
                    }
                    if (blockedByCover) break;
                    for (Tank& candidate : tanks)
                    {
                        if (!candidate.active || candidate.wreck || candidate.faction == playerTank.faction) continue;
                        Vector3 relative = sample - candidate.position;
                        float hitX = 0.0f;
                        float hitZ = 0.0f;
                        TankWorldToHull(candidate, relative, hitX, hitZ);
                        const TankSpec& candidateSpec = GetTankSpec(candidate.specIndex);
                        if (fabsf(hitX) > candidateSpec.width*0.68f || fabsf(hitZ) > candidateSpec.length*0.6f) continue;
                        if (relative.y < -0.1f || relative.y > 2.9f) continue;
                        aimedTank = &candidate;
                        break;
                    }
                }
            }

            bool penVerdictKnown = aimedTank != nullptr;
            bool penVerdictYes = false;
            const char* damageReadout = "";
            if (penVerdictKnown)
            {
                float pen = 0.0f;
                float damage = 0.0f;
                float velocityOut = 0.0f;
                GetShellStats(aimSpec.gun, static_cast<TankShellType>(playerTank.shellType), pen, damage, velocityOut);
                Vector3 shotDir = SafeNormalize(aimedPoint - (playerTank.position + Vector3{0.0f, 1.66f, 0.0f}));
                TankArmorProfile profile = EvaluateTankArmor(*aimedTank, shotDir, aimedPoint.y - aimedTank->position.y);
                float penAtRange = PenetrationAtRange(pen, aimedTravel);
                // The verdict uses the unlucky end of the scatter: green means
                // penetration is genuinely reliable, not a coin flip.
                penVerdictYes = penAtRange*0.92f >= profile.effectiveArmor;
                int faceBit = profile.turretHit ? 8 : (profile.frontHit ? 1 : (profile.sideHit ? 2 : 4));
                bool breached = (aimedTank->breachMask & faceBit) != 0;
                bool overmatched = aimSpec.tier >= GetTankSpec(aimedTank->specIndex).tier + 2;
                if (!penVerdictYes) damageReadout = "NO PEN";
                else if (profile.trackZone) damageReadout = "TRACK";
                else if (breached) damageReadout = "KILL - BREACHED";
                else if (overmatched) damageReadout = "KILL - OVERMATCH";
                else damageReadout = "PEN - LIKELY KILL";
            }

            Color crossColor = hitMarkerTimer > 0.0f ? Color{255, 240, 150, 255} : Color{235, 240, 235, 215};
            if (penVerdictKnown && hitMarkerTimer <= 0.0f)
                crossColor = penVerdictYes ? Color{90, 235, 110, 235} : Color{235, 70, 60, 235};

            // TRUE-AIM crosshair: projected where the shell actually lands —
            // bore direction, gravity drop, third-person parallax and the
            // turret's slew lag all accounted for. What you see is what you hit.
            int ax = cx;
            int ay = cy;
            {
                // GetWorldToScreen mirrors points behind the camera — gate on
                // the view-direction dot product before trusting the projection.
                Vector3 camForward = SafeNormalize(camera.target - camera.position, {0.0f, 0.0f, -1.0f});
                float ahead = Vector3DotProduct(aimedPoint - camera.position, camForward);
                if (ahead > 2.0f)
                {
                    Vector2 impactScreen = GetWorldToScreen(aimedPoint, camera);
                    if (impactScreen.x > -400.0f && impactScreen.x < screenWidth + 400.0f
                        && impactScreen.y > -400.0f && impactScreen.y < screenHeight + 400.0f)
                    {
                        ax = static_cast<int>(impactScreen.x);
                        ay = static_cast<int>(impactScreen.y);
                    }
                }
            }
            // Small camera-centre reference pip — where the turret is being
            // asked to go. The crosshair is where the gun currently IS.
            DrawCircle(cx, cy, 2.2f, Color{235, 240, 235, 110});
            DrawCircleLines(ax, ay, 12, crossColor);
            DrawLine(ax - 22, ay, ax - 7, ay, crossColor);
            DrawLine(ax + 7, ay, ax + 22, ay, crossColor);
            DrawLine(ax, ay - 22, ax, ay - 7, crossColor);
            DrawLine(ax, ay + 7, ax, ay + 22, crossColor);
            DrawCircle(ax, ay, 1.8f, crossColor);
            // Range readout to the real impact point — replaces the old fixed
            // drop ticks with the number that actually matters.
            DrawText(TextFormat("%dm", static_cast<int>(aimedTravel)), ax + 18, ay + 12, 13, Color{230, 235, 230, 140});
            if (penVerdictKnown && hitMarkerTimer <= 0.0f && ricochetTimer <= 0.0f)
            {
                int w = MeasureText(damageReadout, 15);
                DrawText(damageReadout, ax - w/2, ay + 46, 15, crossColor);
            }

            // --- Kill banner: big red TARGET DESTROYED plus the post-mortem of
            // exactly how the shell got through ---
            if (g_killAnalysis.timer > 0.0f)
            {
                float pulse = 1.0f + sinf(static_cast<float>(GetTime())*9.0f)*0.04f;
                const char* banner = "TARGET DESTROYED";
                int size = static_cast<int>(44*pulse);
                int bw = MeasureText(banner, size);
                float alpha = std::clamp(g_killAnalysis.timer, 0.0f, 1.0f);
                Color red = {235, 40, 30, static_cast<unsigned char>(255*alpha)};
                DrawText(banner, screenWidth/2 - bw/2 + 3, 103, size, Color{0, 0, 0, static_cast<unsigned char>(180*alpha)});
                DrawText(banner, screenWidth/2 - bw/2, 100, size, red);

                // The analysis panel: shell, target, face, armour vs penetration,
                // and the mechanism that finished it.
                int px = screenWidth/2 - 250;
                int py = 158;
                DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), 500.0f, 96.0f}, 0.09f, 8,
                                     Color{20, 8, 8, static_cast<unsigned char>(190*alpha)});
                const char* faceName = (g_killAnalysis.faceBit == 8) ? "turret" : (g_killAnalysis.faceBit == 1) ? "hull front" : (g_killAnalysis.faceBit == 2) ? "hull side" : "hull rear";
                const char* shellName = GetShellTypeName(static_cast<TankShellType>(g_killAnalysis.shellType));
                Color lineCol = {255, 200, 180, static_cast<unsigned char>(240*alpha)};
                DrawText(TextFormat("%s shell  ->  %s  %s", shellName, g_killAnalysis.targetName, faceName), px + 18, py + 10, 17, lineCol);
                DrawText(TextFormat("penetration %.0fmm   defeated   %.0fmm effective", g_killAnalysis.penetration, g_killAnalysis.armor),
                         px + 18, py + 36, 16, lineCol);
                DrawText(g_killAnalysis.cause, px + 18, py + 62, 18, {255, 90, 70, static_cast<unsigned char>(255*alpha)});
            }

            if (ricochetTimer > 0.0f)
            {
                const char* text = "RICOCHET";
                DrawText(text, cx - MeasureText(text, 20)/2, cy + 44, 20, Color{255, 210, 120, static_cast<unsigned char>(140 + ricochetTimer*100.0f)});
            }
            if (hitMarkerTimer > 0.0f)
            {
                const char* text = "PENETRATION";
                DrawText(text, cx - MeasureText(text, 18)/2, cy + 44, 18, Color{255, 240, 150, 230});
            }

            // HUD strip.
            DrawRectangle(0, screenHeight - 46, screenWidth, 46, Color{15, 18, 17, 210});
            const TankSpec& playerSpec = GetTankSpec(playerTank.specIndex);
            float hpFraction = std::clamp(playerTank.hitpoints/playerSpec.hitpoints, 0.0f, 1.0f);
            DrawText("HULL", 20, screenHeight - 35, 18, RAYWHITE);
            DrawRectangle(72, screenHeight - 33, 130, 14, Color{0, 0, 0, 130});
            DrawRectangle(72, screenHeight - 33, static_cast<int>(130*hpFraction), 14,
                          hpFraction > 0.55f ? Color{110, 220, 110, 255} : (hpFraction > 0.25f ? Color{230, 190, 80, 255} : Color{235, 90, 70, 255}));
            // Crew pips — each man still fighting. Under three the machine is lost.
            for (int man = 0; man < 6; ++man)
            {
                bool alive = man < playerTank.crew;
                Color manColor = playerTank.crew <= 3 ? Color{235, 90, 70, 255} : Color{255, 220, 140, 255};
                if (!alive) manColor = Color{60, 52, 48, 255};
                DrawCircle(207 + man*11, screenHeight - 26, 4.2f, manColor);
            }
            // Reload indicator.
            float reloadFraction = playerSpec.gun.reloadTime > 0.0f ? 1.0f - playerTank.reloadTimer/playerSpec.gun.reloadTime : 1.0f;
            DrawText("GUN", 296, screenHeight - 35, 18, RAYWHITE);
            DrawRectangle(340, screenHeight - 33, 110, 14, Color{0, 0, 0, 130});
            DrawRectangle(340, screenHeight - 33, static_cast<int>(110*std::clamp(reloadFraction, 0.0f, 1.0f)), 14,
                          reloadFraction >= 1.0f ? Color{120, 220, 255, 255} : Color{140, 150, 160, 255});
            if (reloadFraction >= 1.0f) DrawText("READY", 458, screenHeight - 35, 16, Color{120, 220, 255, 255});
            TankShellType loadedShell = static_cast<TankShellType>(playerTank.shellType);
            Color shellColor = loadedShell == TankShellType::APCR ? Color{255, 210, 120, 255} : (loadedShell == TankShellType::HE ? Color{255, 140, 90, 255} : Color{200, 220, 200, 255});
            DrawText(TextFormat("%s [1/2/3]", GetShellTypeName(loadedShell)), 510, screenHeight - 35, 16, shellColor);
            DrawText(TextFormat("SPD %02d km/h", static_cast<int>(fabsf(playerTank.speed)*3.6f)), 640, screenHeight - 35, 18, RAYWHITE);
            if (playerTank.trackDamage > 0.0f) DrawText("TRACK DAMAGED", 720, screenHeight - 35, 17, ORANGE);
            if (playerTank.gunDamage >= 1.0f) DrawText("GUN KNOCKED OUT", 860, screenHeight - 35, 17, RED);
            else if (playerTank.gunDamage > 0.0f) DrawText("GUN DAMAGED", 860, screenHeight - 35, 17, ORANGE);
            if (playerTank.burning > 0.0f) DrawText("FIRE", 1020, screenHeight - 35, 18, RED);
            int tankLabelWidth = MeasureText(playerSpec.name, 18);
            DrawText(playerSpec.name, screenWidth - tankLabelWidth - 20, screenHeight - 35, 18, GOLD);

            DrawText(TextFormat("ENEMY ARMOUR DESTROYED %d", score), screenWidth - 265, 20, 17, Color{255, 220, 130, 235});
            DrawText(TextFormat("SCORE %d", score), screenWidth - 265, 42, 15, GOLD);

            // Multiplayer battlegroup strip: lives, standings, banners.
            if (g_tankNetActive && lan.tankMode)
            {
                DrawText(TextFormat("LIVES %d", playerTank.lives), 20, 60, 19, playerTank.lives > 1 ? Color{150, 220, 140, 255} : Color{240, 110, 80, 255});
                DrawText(TextFormat("KILLS %d", playerTank.mpKills), 20, 84, 17, GOLD);
                int boardY = 60;
                for (const Tank& t : tanks)
                {
                    if (t.netId == 0 || t.netId == lan.localNetId) continue;
                    const TankSpec& ts = GetTankSpec(t.specIndex);
                    const char* boardText = TextFormat("P%d %s - %d lives, %d kills", t.netId, ts.name, t.lives, t.mpKills);
                    DrawText(boardText, screenWidth - 330, boardY, 14, t.lives > 0 ? Color{190, 175, 150, 235} : Color{120, 100, 90, 200});
                    // Golden #OWNER badge on the scoreboard row of the owner's tank.
                    bool rowOwner = false;
                    for (const LanPeer& peer : lan.peers)
                    {
                        if (peer.netId == t.netId && LanPeerIsOwner(peer)) { rowOwner = true; break; }
                    }
                    if (rowOwner) DrawOwnerBadge(screenWidth - 330 + MeasureText(boardText, 14) + 8, boardY + 1, 11);
                    boardY += 18;
                }
                if (playerTank.wreck && playerTank.lives > 0)
                {
                    const char* rt = TextFormat("RESPAWN IN %.0f", 4.0f - mpRespawnTimer);
                    DrawText(rt, screenWidth/2 - MeasureText(rt, 30)/2, screenHeight/2 - 60, 30, {235, 210, 160, 255});
                }
                if (playerTank.wreck && playerTank.lives <= 0 && mpResult == 0)
                {
                    const char* ot = "MACHINE LOST - BATTLE CONTINUES";
                    DrawText(ot, screenWidth/2 - MeasureText(ot, 24)/2, screenHeight/2 - 60, 24, {200, 120, 90, 255});
                }
                if (mpResult != 0)
                {
                    DrawRectangle(0, screenHeight/2 - 110, screenWidth, 130, {8, 7, 6, 215});
                    const char* bt = mpResult == 1 ? "VICTORY - LAST MACHINE STANDING" : "DEFEAT - THE FIELD IS LOST";
                    Color bc = mpResult == 1 ? Color{255, 215, 120, 255} : Color{220, 90, 70, 255};
                    DrawText(bt, screenWidth/2 - MeasureText(bt, 34)/2, screenHeight/2 - 76, 34, bc);
                    const char* xt = "ESC to withdraw";
                    DrawText(xt, screenWidth/2 - MeasureText(xt, 16)/2, screenHeight/2 - 24, 16, {170, 155, 130, 255});
                }
            }

            if (tankMultiplayer)
                DrawText("W/S drive | A/D steer hull | mouse turret+elevation | LMB fire | SPACE mg | V gunner sight | T menu | ESC quit", 20, 14, 16, RAYWHITE);
            else
                DrawText("W/S drive | A/D steer hull | mouse turret+elevation | LMB fire | SPACE mg | V gunner sight | T menu | ESC quit", 20, 14, 16, RAYWHITE);

            // ---- Interactive tutorial, phase 0: Tank Basics ----
            if (g_tutorial.active && g_tutorial.phase == 0)
            {
                TutorialState& tut = g_tutorial;
                auto wrappedDelta = [](float now, float before) {
                    float d = now - before;
                    while (d > PI) d -= 2.0f*PI;
                    while (d < -PI) d += 2.0f*PI;
                    return d;
                };
                if (tut.step == 1) tut.progress += fabsf(wrappedDelta(playerTank.hullYaw, tut.lastYaw));
                if (tut.step == 2) tut.progress += fabsf(wrappedDelta(playerTank.turretYaw, tut.lastTurretYaw));
                tut.lastYaw = playerTank.hullYaw;
                tut.lastTurretYaw = playerTank.turretYaw;

                auto advanceTankStep = [&]() {
                    tut.step += 1;
                    tut.progress = 0.0f;
                    tut.anchor = playerTank.position;
                    // Reused as the shot-counter baseline for the fire step.
                    tut.stepStartHp = static_cast<float>(g_dbgTankShotsFired);
                    if (tutorialTestMode) { printf("tutorial-test: tank step -> %d\n", tut.step); fflush(stdout); }
                };

                switch (tut.step)
                {
                case 0:  // drive 25 metres from the start line
                {
                    float dx = playerTank.position.x - tut.anchor.x;
                    float dz = playerTank.position.z - tut.anchor.z;
                    tut.progress = sqrtf(dx*dx + dz*dz);
                    if (tut.progress >= 25.0f) advanceTankStep();
                    break;
                }
                case 1:  // rotate the hull through 90 degrees of travel
                    if (tut.progress >= 1.6f) advanceTankStep();
                    break;
                case 2:  // swing the turret through ~45 degrees
                    if (tut.progress >= 0.8f) advanceTankStep();
                    break;
                case 3:  // fire the main gun at least once
                    if (g_dbgTankShotsFired > static_cast<int>(tut.stepStartHp)) advanceTankStep();
                    break;
                case 4:  // destroy the target dummy
                    if (tanks.size() > 1 && tanks[1].wreck) advanceTankStep();
                    break;
                default: break;
                }

                static const char* tankStepText[] = {
                    "STEP 1/5 - DRIVE: hold W or S and move 25 metres",
                    "STEP 2/5 - STEER: use A/D to turn the hull",
                    "STEP 3/5 - AIM: move the mouse to swing the turret",
                    "STEP 4/5 - FIRE: left click to fire the main gun",
                    "STEP 5/5 - DESTROY the target dummy ahead",
                };
                if (tut.step < 5)
                {
                    const char* stepText = tankStepText[tut.step];
                    DrawRectangle(0, 64, screenWidth, 52, {8, 10, 8, 190});
                    DrawText("TANK BASICS", 24, 78, 18, GOLD);
                    DrawText(stepText, screenWidth/2 - MeasureText(stepText, 20)/2, 76, 20, RAYWHITE);
                    if (tut.step == 0)
                    {
                        const char* driveMeter = TextFormat("%.0f / 25 m", tut.progress);
                        DrawText(driveMeter, screenWidth/2 - MeasureText(driveMeter, 14)/2, 98, 14, {200, 200, 170, 220});
                    }
                }
                else
                {
                    DrawRectangle(0, screenHeight/2 - 92, screenWidth, 128, {8, 10, 8, 215});
                    const char* done = "TANK BASICS COMPLETE";
                    DrawText(done, screenWidth/2 - MeasureText(done, 30)/2, screenHeight/2 - 72, 30, GOLD);
                    const char* cont = g_tutorial.singlePhase
                        ? (g_tutorialDone ? "ENTER - return to headquarters" : "ENTER - claim +250 THUNDER METAL and return to headquarters")
                        : "ENTER - continue to FLIGHT & STRIKE BASICS";
                    DrawText(cont, screenWidth/2 - MeasureText(cont, 18)/2, screenHeight/2 - 22, 18, RAYWHITE);
                    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || tutorialTestMode)
                    {
                        if (g_tutorial.singlePhase)
                        {
                            // Ground school only: pay the bonus and go home.
                            if (!g_tutorialDone)
                            {
                                g_tutorialDone = true;
                                thunderMetal += kTutorialBonus;
                                sortieMetal += kTutorialBonus;
                                progressDirty = true;
                                SaveProgress(thunderMetal, unlockedMask, tankMask);
                            }
                            g_tutorial.active = false;
                            screen = GameScreen::Tutorial;
                            EnableCursor();
                            continue;
                        }
                        // Phase transition: a fresh airfield, a fully loaded
                        // aircraft on the runway, and free training munitions.
                        if (tutorialTestMode) { printf("tutorial-test: entering flight phase\n"); fflush(stdout); }
                        armourMode = false;
                        g_tutorial.phase = 1;
                        g_tutorial.step = 0;
                        g_tutorial.progress = 0.0f;
                        g_tutorial.droneSpawned = 0;
                        ResetScenario(aircraft, selectedSpecIndex, true);
                        aircraft.resize(1);
                        aircraft[0].bombsCarried = kMaxBombsCarried;
                        aircraft[0].rocketsCarried = kMaxRocketsCarried;
                        effects.particles.clear();
                        effects.debris.clear();
                        score = 0;
                        playerHitCount = 0;
                        lossTimer = 0.0f;
                        hitMarkerTimer = 0.0f;
                        playerHitTimer = 0.0f;
                        if (GetAircraftSpec(aircraft[0].specIndex).year >= 2030)
                        {
                            airfields[0] = Airfield{{60.0f, kStationDeckY, 3400.0f}, 200.0f, 1600.0f, 1600.0f, aircraft[0].faction, false};
                            airfields[1] = Airfield{{-6800.0f, kStationDeckY + 260.0f, -5200.0f}, 220.0f, 2000.0f, 2000.0f, 1 - aircraft[0].faction, false};
                        }
                        else
                        {
                            airfields[0] = Airfield{{60.0f, 0.0f, 430.0f}, 170.0f, 1200.0f, 1200.0f, aircraft[0].faction, false};
                            airfields[1] = Airfield{{-6800.0f, 0.0f, -5200.0f}, 190.0f, 1400.0f, 1400.0f, 1 - aircraft[0].faction, false};
                        }
        ResetAirfieldGuns();
                        ordnance.clear();
                        bullets.clear();
                        missiles.clear();
                        flares.clear();
                        airfieldVictory = false;
                        airfieldVictoryTimer = 0.0f;
                    }
                }
            }

            // Once-per-second telemetry for the harness.
            static double lastTankTelemetry = 0.0;
            if (tankTestMode && GetTime() - lastTankTelemetry >= 1.0)
            {
                lastTankTelemetry = GetTime();
                int wrecks = 0;
                int hostiles = 0;
                float nearestEnemyHp = -1.0f;
                for (const Tank& tank : tanks)
                {
                    if (tank.faction == 1)
                    {
                        ++hostiles;
                        if (tank.wreck) ++wrecks;
                        if (nearestEnemyHp < 0.0f && !tank.wreck) nearestEnemyHp = tank.hitpoints;
                    }
                }
                float nearestDist = 1e9f;
                Vector3 nearestPos = {0.0f, 0.0f, 0.0f};
                float nearestSpd = 0.0f;
                float nearestStuck = 0.0f;
                float nearestRev = 0.0f;
                float nearestTrack = 0.0f;
                for (const Tank& tank : tanks)
                {
                    if (tank.faction == 1 && !tank.wreck)
                    {
                        float d = Vector3Distance(tank.position, playerTank.position);
                        if (d < nearestDist) { nearestDist = d; nearestPos = tank.position; nearestSpd = tank.speed; nearestStuck = tank.stuckTimer; nearestRev = tank.reverseTimer; nearestTrack = tank.trackDamage; }
                    }
                }
                printf("t=%02ds hull=%.1f speed=%.1f score=%d wrecks=%d hostiles=%d enemyHp=%.1f shells=%d playerPos=(%.0f,%.0f) enemyPos=(%.0f,%.0f) dist=%.0f allySpd=%.1f\n",
                       static_cast<int>(GetTime()), playerTank.hitpoints,
                       playerTank.speed, score, wrecks, hostiles, nearestEnemyHp, static_cast<int>(tankShells.size()),
                       playerTank.position.x, playerTank.position.z, nearestPos.x, nearestPos.z, nearestDist,
                       tanks.size() > 1 ? tanks[1].speed : 0.0f);
                printf("   odometer L=%.2f R=%.2f yaw=%.2f enemy spd=%.1f stuck=%.1f rev=%.1f track=%.1f\n",
                       playerTank.trackScrollL, playerTank.trackScrollR, playerTank.hullYaw,
                       nearestSpd, nearestStuck, nearestRev, nearestTrack);
                float enemyPool = 0.0f;
                float allyPool = 0.0f;
                for (const Tank& tank : tanks)
                {
                    if (tank.wreck) continue;
                    if (tank.faction == 1) enemyPool += tank.hitpoints;
                    else if (!tank.player) allyPool += tank.hitpoints;
                }
                printf("   dbg shots=%d (a%d/e%d) hits(a%d/e%d) pen(a%d/e%d) rico(a%d/e%d) enemyPool=%.0f allyPool=%.0f\n",
                       g_dbgTankShotsFired, g_dbgAllyShots, g_dbgEnemyShots, g_dbgAllyHits, g_dbgEnemyHits,
                       g_dbgAllyPens, g_dbgEnemyPens, g_dbgAllyRicos, g_dbgEnemyRicos, enemyPool, allyPool);
                fflush(stdout);
            }

            EndDrawing();

            if (screenshotMode)
            {
                ++screenshotFrame;
                if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
                if (screenshotFrame > screenshotCaptureFrame + 4) break;
            }
            continue;
        }

        Aircraft& player = aircraft[0];
        if (IsKeyPressed(KEY_ESCAPE)) break;

        // T no longer yanks the pilot back to the tech tree mid-sortie —
        // leaving a fight means ejecting, and ejecting is a decision with a
        // button and a consequence, not a stray keypress.
        if (IsKeyPressed(KEY_H) && player.active && !player.wreck && !player.grounded)
        {
            player.gearDown = !player.gearDown;
            g_gearToggleFlash = 1.6f;
        }

        // Lock-on exposure: any bandit with the player inside its forward
        // missile cone and range accumulates lock time; once the seeker
        // would plausibly be tone-locked the RWR screams. This is the warn-
        // before-the-warn — the launch itself is flagged in TryFireMissile.
        {
            bool exposed = false;
            for (const Aircraft& bandit : aircraft)
            {
                if (!bandit.active || bandit.wreck || bandit.player || bandit.faction == player.faction) continue;
                const AircraftSpec& banditSpec = GetAircraftSpec(bandit.specIndex);
                if (banditSpec.armament.missileCount <= 0) continue;
                Vector3 toPlayer = player.position - bandit.position;
                float distance = Vector3Length(toPlayer);
                if (distance > banditSpec.armament.missileRange || distance < 60.0f) continue;
                Basis banditBasis = GetBasis(bandit);
                float alignment = Vector3DotProduct(banditBasis.forward, toPlayer/distance);
                if (alignment > 0.55f) { exposed = true; break; }
            }
            if (exposed) g_lockOnExposure += dt; else g_lockOnExposure = std::max(0.0f, g_lockOnExposure - dt*2.0f);
            if (g_lockOnExposure > 8.0f) g_lockOnExposure = 8.0f;
        }

        if (IsKeyPressed(KEY_C)) cockpitView = !cockpitView;

        Vector2 mouseDelta = GetMouseDelta();
        virtualMouse.x = std::clamp(virtualMouse.x + mouseDelta.x, 0.0f, static_cast<float>(screenWidth));
        virtualMouse.y = std::clamp(virtualMouse.y + mouseDelta.y, 0.0f, static_cast<float>(screenHeight));

        if (!screenshotMode && player.active && !player.wreck)
        {
            Vector2 mouse = virtualMouse;
            float xInput = (mouse.x - screenWidth*0.5f)/(screenWidth*0.24f);
            float yInput = (mouse.y - screenHeight*0.5f)/(screenHeight*0.24f);
            player.controls.roll = ClampUnit(xInput);
            player.controls.pitch = ClampUnit(-yInput);
            player.controls.yaw = player.controls.roll*0.22f;

            if (IsKeyDown(KEY_A)) player.controls.yaw -= 0.75f;
            if (IsKeyDown(KEY_D)) player.controls.yaw += 0.75f;
            player.controls.yaw = ClampUnit(player.controls.yaw);

            if (IsKeyDown(KEY_W)) player.controls.throttle += 0.52f*dt;
            if (IsKeyDown(KEY_S)) player.controls.throttle -= 0.52f*dt;
            player.controls.throttle += GetMouseWheelMove()*0.08f;
            player.controls.throttle = std::clamp(player.controls.throttle, 0.0f, 1.0f);
            player.controls.firing = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
            player.controls.missileLaunch = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsKeyDown(KEY_M);
            player.controls.missileLaunchLong = IsKeyDown(KEY_N);
            if (IsKeyPressed(KEY_F))
            {
                FireFlares(player, flares, effects, &missiles);
                if (lan.active && player.flaresRemaining >= 0)
                {
                    LanFlarePacket flareBurst;
                    flareBurst.netId = lan.localNetId;
                    flareBurst.px = player.position.x; flareBurst.py = player.position.y; flareBurst.pz = player.position.z;
                    if (lan.isHost) LanBroadcastToClients(lan, &flareBurst, sizeof(flareBurst));
                    else if (!lan.peers.empty()) LanSendPacket(lan, &flareBurst, sizeof(flareBurst), lan.peers[0].address);
                }
            }
            if (IsKeyPressed(KEY_B)) DropBomb(player, ordnance);
            if (IsKeyPressed(KEY_G)) FireRocket(player, ordnance);
            if (IsKeyPressed(KEY_ONE)) player.shellType = ShellType::HE;
            if (IsKeyPressed(KEY_TWO)) player.shellType = ShellType::AP;
        }
        else if (player.active)
        {
            if (screenshotMode)
            {
                player.controls.pitch = 0.0f;
                player.controls.yaw = 0.0f;
                player.controls.roll = 0.0f;
                if (combatTestMode) player.controls.throttle = 1.0f;
                if (forceFieldTestMode) player.controls.throttle = 1.0f;
                if (maneuverTestMode)
                {
                    double elapsed = GetTime();
                    if (elapsed < 1.5) player.controls.pitch = 0.65f;
                    else if (elapsed < 4.5) player.controls.roll = 0.7f;
                }
                if (rollTestMode && GetTime() < 1.2) player.controls.roll = 0.7f;
                if (stallTestMode && GetTime() < 4.5) player.controls.pitch = 1.0f;
                if (takeoffTestMode)
                {
                    player.controls.throttle = 1.0f;
                    float groundSpeedNow = Vector3Length(player.velocity);
                    player.controls.pitch = groundSpeedNow > 24.0f ? 0.85f : 0.0f;
                    if (player.position.y > 60.0f) player.controls.pitch = 0.0f;
                }
                if (dogfightTestMode)
                {
                    const Aircraft* dfTarget = nullptr;
                    float dfBestDist = 1e9f;
                    for (const Aircraft& candidate : aircraft)
                    {
                        if (candidate.player || candidate.faction == player.faction || !candidate.active || candidate.wreck) continue;
                        float d = Vector3Distance(candidate.position, player.position);
                        if (d < dfBestDist) { dfBestDist = d; dfTarget = &candidate; }
                    }
                    player.controls.throttle = 1.0f;
                    if (dfTarget != nullptr)
                    {
                        Basis pb = GetBasis(player);
                        Vector3 aimPoint = dfTarget->position + dfTarget->velocity*(dfBestDist/380.0f);
                        Vector3 dir = SafeNormalize(aimPoint - player.position);
                        float rightErr = Vector3DotProduct(pb.right, dir);
                        float upErr = Vector3DotProduct(pb.up, dir);
                        player.controls.roll = std::clamp(-rightErr*2.0f, -1.0f, 1.0f);
                        player.controls.yaw = std::clamp(-rightErr*1.6f, -1.0f, 1.0f);
                        player.controls.pitch = std::clamp(upErr*2.2f, -1.0f, 1.0f);
                        float align = Vector3DotProduct(pb.forward, dir);
                        if (align > 0.988f && dfBestDist < 480.0f) player.controls.firing = true;
                        if (align > 0.9f && dfBestDist < 1400.0f) player.controls.missileLaunch = true;
                    }
                }
            }
            if (tutorialTestMode && g_tutorial.active && g_tutorial.phase == 1)
            {
                int fstep = g_tutorial.step;
                player.controls.throttle = 1.0f;
                if (fstep <= 1)
                {
                    // Takeoff and climb-out, same pattern as the takeoff harness.
                    float groundSpeedNow = Vector3Length(player.velocity);
                    player.controls.pitch = groundSpeedNow > 24.0f ? 0.8f : 0.0f;
                }
                else if (fstep == 2)
                {
                    player.controls.firing = true;
                    player.controls.pitch = 0.12f;
                }
                else if (fstep == 3)
                {
                    // Pursue the drone with the dogfight gun solution.
                    const Aircraft* dfTarget = nullptr;
                    float dfBestDist = 1e9f;
                    for (const Aircraft& candidate : aircraft)
                    {
                        if (candidate.player || !candidate.active || candidate.wreck) continue;
                        float d = Vector3Distance(candidate.position, player.position);
                        if (d < dfBestDist) { dfBestDist = d; dfTarget = &candidate; }
                    }
                    if (dfTarget != nullptr)
                    {
                        Basis pb = GetBasis(player);
                        Vector3 aimPoint = dfTarget->position + dfTarget->velocity*(dfBestDist/380.0f);
                        Vector3 dir = SafeNormalize(aimPoint - player.position);
                        float rightErr = Vector3DotProduct(pb.right, dir);
                        float upErr = Vector3DotProduct(pb.up, dir);
                        player.controls.roll = std::clamp(-rightErr*2.0f, -1.0f, 1.0f);
                        player.controls.yaw = std::clamp(-rightErr*1.6f, -1.0f, 1.0f);
                        player.controls.pitch = std::clamp(upErr*2.2f, -1.0f, 1.0f);
                        float align = Vector3DotProduct(pb.forward, dir);
                        if (align > 0.94f && dfBestDist < 700.0f) player.controls.firing = true;
                        if (align > 0.9f && dfBestDist < 1400.0f) player.controls.missileLaunch = true;
                    }
                }
                else if (fstep >= 4)
                {
                    // Level bombing run: hold altitude on the run-in — diving at
                    // a target kilometres away just crashes short of it — and
                    // release on a first-order ballistic solution, forward
                    // speed times fall time. The airfield is wide, so the
                    // estimate only needs to be honest, not exact.
                    Vector3 target = airfields[1].position;
                    float dx = player.position.x - target.x;
                    float dz = player.position.z - target.z;
                    float horizontal = sqrtf(dx*dx + dz*dz);
                    // Level flight all the way in: the release solution
                    // assumes horizontal flight, and a diving release throws
                    // the fall-time estimate off enough to miss the field.
                    // The run-in rides low: less fall time, less drag erosion
                    // of the throw, a more honest solution.
                    target.y = player.position.y;
                    if (player.position.y > 420.0f && horizontal < 6000.0f) target.y = 320.0f;
                    if (horizontal < 1400.0f) target.y = 320.0f;
                    Basis pb = GetBasis(player);
                    Vector3 dir = SafeNormalize(target - player.position);
                    float rightErr = Vector3DotProduct(pb.right, dir);
                    float upErr = Vector3DotProduct(pb.up, dir);
                    player.controls.roll = std::clamp(-rightErr*2.0f, -1.0f, 1.0f);
                    player.controls.yaw = std::clamp(-rightErr*1.6f, -1.0f, 1.0f);
                    player.controls.pitch = std::clamp(upErr*2.2f, -1.0f, 1.0f);
                    player.controls.throttle = 0.62f;
                    float horizontalSpeed = sqrtf(player.velocity.x*player.velocity.x + player.velocity.z*player.velocity.z);
                    // Solve the real ballistic quadratic: the bomb leaves with
                    // the carrier's vertical velocity, so a descending release
                    // arrives much sooner than sqrt(2h/g) suggests. Releasing
                    // on the level estimate while diving throws every bomb
                    // far beyond the aim point.
                    float dropHeight = std::max(50.0f, player.position.y);
                    float vy = player.velocity.y;
                    float fallTime = (vy + sqrtf(vy*vy + 2.0f*9.8f*dropHeight))/9.8f;
                    // Drag costs roughly 8-15% of the vacuum throw at these
                    // altitudes; the stick spread absorbs the rest.
                    float releaseDistance = horizontalSpeed*fallTime*0.85f;
                    // Stick bombing: one bomb per half second while inside the
                    // release window, so the four bombs string out along the
                    // run-in line instead of overlapping at a single point.
                    static float lastStickDrop = -10.0f;
                    if (fstep == 4 && player.bombsCarried > 0 && horizontal < releaseDistance
                        && (float)GetTime() - lastStickDrop > 0.5f)
                    {
                        DropBomb(player, ordnance);
                        lastStickDrop = (float)GetTime();
                    }
                    if (fstep == 5 && player.rocketsCarried > 0 && horizontal < 650.0f)
                        FireRocket(player, ordnance);
                }
            }
            if (combatTestMode) player.controls.firing = true;
            if (shieldTestMode && aircraft.size() > 1 && aircraft[1].shield < 10.0f) shieldTestHoldFire = true;
            if (shieldTestHoldFire) player.controls.firing = false;
            if (missileTestMode && !lrmTestMode) player.controls.missileLaunch = true;
            if (lrmTestMode) player.controls.missileLaunchLong = true;
        }

        if (lan.active)
        {
            processLanPackets();

            if (!lan.isHost && !lan.joined && !lan.peers.empty())
            {
                lanJoinResendTimer -= dt;
                if (lanJoinResendTimer <= 0.0)
                {
                    lanJoinResendTimer = 0.6;
                    LanJoinPacket join;
                    join.netId = lan.localNetId;
                    join.specIndex = selectedSpecIndex;
                    LanFillJoinIdentity(join);
                    LanSendPacket(lan, &join, sizeof(join), lan.peers[0].address);
                }
            }

            // Broadcast our own aircraft at 20 Hz; the host also streams every
            // AI aircraft it owns, then relays client states between clients.
            lanStateSendTimer -= dt;
            if (lanStateSendTimer <= 0.0)
            {
                lanStateSendTimer = 0.05;
                LanStatePacket statePacket;
                FillStatePacket(statePacket, player, lan.localNetId);
                if (lan.isHost) LanBroadcastToClients(lan, &statePacket, sizeof(statePacket));
                else if (!lan.peers.empty()) LanSendPacket(lan, &statePacket, sizeof(statePacket), lan.peers[0].address);

                if (lan.isHost && lan.aiEnabled)
                {
                    for (Aircraft& craft : aircraft)
                    {
                        if (craft.remoteControlled || craft.player || craft.netId < 100) continue;
                        LanStatePacket aiPacket;
                        FillStatePacket(aiPacket, craft, craft.netId);
                        LanBroadcastToClients(lan, &aiPacket, sizeof(aiPacket));
                    }
                }
            }
        }

        for (Aircraft& enemy : aircraft)
        {
            if (!enemy.player && !enemy.remoteControlled && !gunneryTestMode && !collisionTestMode)
            {
                enemy.currentTargetList = &aircraft;
                UpdateEnemyAI(enemy, PickAITarget(enemy, aircraft, dt), dt);
            }
            if (!enemy.player && missileTestMode)
            {
                enemy.controls.firing = false;
                enemy.controls.missileLaunch = false;
        enemy.controls.missileLaunchLong = false;
            }
        }

        for (Aircraft& craft : aircraft)
        {
            craft.machineGunCooldown = std::max(0.0f, craft.machineGunCooldown - dt);
            craft.cannonCooldown = std::max(0.0f, craft.cannonCooldown - dt);
            craft.missileCooldown = std::max(0.0f, craft.missileCooldown - dt);
            craft.collisionCooldown = std::max(0.0f, craft.collisionCooldown - dt);

            // Training drone: the AI's decisions are overridden after the AI
            // pass — a wide gentle circuit at half throttle, guns silent. This
            // is a target-tow, not a dogfight opponent.
            if (g_tutorial.active && g_tutorial.phase == 1 && !craft.player && !craft.remoteControlled)
            {
                craft.controls.firing = false;
                craft.controls.missileLaunch = false;
                craft.controls.missileLaunchLong = false;
                craft.controls.roll = 0.25f;
                // Banked flight sinks the nose, so without correction the tow
                // would spiral into the terrain before the trainee ever
                // engages. A simple altitude hold keeps the circuit flyable.
                craft.controls.pitch = craft.position.y < 280.0f ? 0.35f
                    : (craft.position.y > 560.0f ? -0.12f : 0.06f);
                craft.controls.yaw = 0.08f;
                craft.controls.throttle = 0.5f;
            }

            if (craft.remoteControlled)
            {
                // Network-owned aircraft: dead-reckon along velocity and pull
                // toward the latest broadcast position. No local physics. The
                // purely visual hit envelopes still decay locally; otherwise a
                // remote shield bubble or red hit flash would remain forever.
                craft.hitFlashTimer = std::max(0.0f, craft.hitFlashTimer - dt);
                craft.shieldHitTimer = std::max(0.0f, craft.shieldHitTimer - dt);
                craft.netTargetPosition += craft.velocity*dt;
                float correction = 1.0f - expf(-9.0f*dt);
                craft.position += (craft.netTargetPosition - craft.position)*correction;
                if (craft.controls.firing)
                {
                    size_t before = bullets.size();
                    FireWeapon(craft, bullets, effects, false, gunSound);
                    for (size_t i = before; i < bullets.size(); ++i) bullets[i].visualOnly = true;
                }
                UpdateAircraftEffects(craft, effects, dt);
                continue;
            }

            FireWeapon(craft, bullets, effects, craft.player, gunSound);
            TryFireMissile(craft, aircraft, missiles, effects);
            UpdateAircraftFlight(craft, dt);
            UpdateDamageAndFire(craft, dt);
            UpdateAircraftEffects(craft, effects, dt);
            HandleGroundCollision(craft, effects, explosionSound);
        }

        // AI aircraft pop flares when a missile is closing on them.
        for (Aircraft& bot : aircraft)
        {
            if (bot.player || !bot.active || bot.wreck) continue;
            bot.flareCooldown = std::max(0.0f, bot.flareCooldown - dt);
            if (bot.flaresRemaining > 0 && bot.flareCooldown <= 0.0f)
            {
                for (const Missile& missile : missiles)
                {
                    if (!missile.active || missile.targetId != bot.id) continue;
                    // Rare, late, panicked flare use - countermeasures should
                    // sometimes save the AI, not invalidate every missile.
                    if (Vector3Distance(missile.position, bot.position) < 170.0f && GetRandomValue(0, 1000) < 25)
                    {
                        FireFlares(bot, flares, effects, &missiles);
                        bot.flareCooldown = 3.0f;
                        break;
                    }
                }
            }
        }
        player.flareCooldown = std::max(0.0f, player.flareCooldown - dt);

        UpdateFlares(flares, effects, dt);
        UpdateBullets(bullets, aircraft, effects, dt, hitMarkerTimer, playerHitTimer, playerHitCount);
        UpdateAirfieldGuns(dt, aircraft, bullets, effects);
        if (stationTestMode && (static_cast<int>(GetTime()*60.0f) % 30) == 0)
        {
            const Aircraft& p = aircraft[0];
            printf("station-test t=%.1f y=%.0f z=%.0f grounded=%d spd=%.0f fuel=%.0f srm=%d\n",
                   GetTime(), p.position.y, p.position.z, p.grounded ? 1 : 0,
                   Vector3Length(p.velocity), p.fuel, p.missilesShort);
        }
        UpdateMissiles(missiles, aircraft, flares, effects, dt, explosionSound, hitMarkerTimer, playerHitTimer, playerHitCount);
        UpdateOrdnance(ordnance, aircraft, effects, dt, explosionSound, hitMarkerTimer, playerHitCount);
        if (tutorialTestMode)
        {
            // Harness diagnostics: count ordnance that detonated this frame by
            // diffing the vector before/after the update is fragile (the sim
            // erase-removes in place), so instead remember how many pieces we
            // saw and report net disappearances with rough positions.
            static size_t lastCount = 0;
            static Vector3 lastPos[16] = {};
            if (ordnance.size() > lastCount)
            {
                for (size_t oi = lastCount; oi < ordnance.size() && oi < 16; ++oi) lastPos[oi] = ordnance[oi].position;
            }
            for (size_t oi = 0; oi < ordnance.size() && oi < 16; ++oi) lastPos[oi] = ordnance[oi].position;
            lastCount = ordnance.size();
        }

        // ---- Interactive tutorial, phase 1: Flight & Strike Basics ----
        if (g_tutorial.active && g_tutorial.phase == 1)
        {
            TutorialState& tut = g_tutorial;
            // Training invulnerability: the airframe is constantly restored,
            // and a wreck or crash — a routine outcome while learning — resets
            // to straight and level flight high above the field instead of
            // ending the sortie. ResetAircraft revives the inactive airframe.
            player.damage.fuselage.integrity = 100.0f;
            player.damage.leftWing.integrity = 100.0f;
            player.damage.rightWing.integrity = 100.0f;
            player.damage.tail.integrity = 100.0f;
            player.damage.engine.integrity = 100.0f;
            player.damage.fireIntensity = 0.0f;
            player.damage.fuelLeak = false;
            if (player.wreck || !player.active)
            {
                Vector3 safePosition = {player.position.x, 1500.0f, player.position.z};
                int keepSpec = player.specIndex;
                int keepFaction = player.faction;
                ResetAircraft(player, safePosition, 0.0f, true, 0, keepFaction, keepSpec);
                player.throttle = 0.85f;
                player.controls.throttle = 0.85f;
                player.bombsCarried = kMaxBombsCarried;
                player.rocketsCarried = kMaxRocketsCarried;
            }

            auto advanceFlightStep = [&]() {
                tut.step += 1;
                tut.progress = 0.0f;
                tut.stepStartHp = airfields[1].hp;
                if (tutorialTestMode) { printf("tutorial-test: flight step -> %d\n", tut.step); fflush(stdout); }
            };

            switch (tut.step)
            {
            case 0:  // throttle up, rotate, wheels off the runway
                if (!player.grounded && player.position.y > 25.0f) advanceFlightStep();
                break;
            case 1:  // climb out above 250 metres
                if (player.position.y >= 250.0f) advanceFlightStep();
                break;
            case 2:  // guns: any round in the air is the player's own
                if (!bullets.empty()) advanceFlightStep();
                break;
            case 3:
            {
                // The patrol drone: a slow biplane on a wide circuit, spawning
                // as this step begins. Guns or a locked missile both count —
                // the point is the lock-on and launch experience.
                if (tut.droneSpawned == 0)
                {
                    Aircraft drone;
                    Basis pb = GetBasis(player);
                    Vector3 dronePos = player.position + pb.forward*1800.0f;
                    dronePos.y = std::max(300.0f, player.position.y);
                    ResetAircraft(drone, dronePos, 0.0f, false, 60, 1 - player.faction, 0);
                    drone.controls.throttle = 0.55f;
                    aircraft.push_back(drone);
                    tut.droneSpawned = 1;
                }
                // Completion is deliberately forgiving: a missile away, solid
                // hits on the drone, or its destruction all prove the engage-
                // ment. Starter aircraft without missiles are not soft-locked.
                bool droneDown = false;
                bool droneHit = false;
                for (const Aircraft& hostile : aircraft)
                {
                    if (hostile.player) continue;
                    if (!hostile.active || hostile.wreck) droneDown = true;
                    if (hostile.damagedByPlayer) droneHit = true;
                }
                if (droneDown || droneHit || !missiles.empty()) advanceFlightStep();
                break;
            }
            case 4:  // bombs on the target airfield
                if (airfields[1].hp < tut.stepStartHp - 20.0f) advanceFlightStep();
                break;
            case 5:  // rockets on the target airfield
                if (airfields[1].hp < tut.stepStartHp - 20.0f) advanceFlightStep();
                break;
            default: break;
            }
        }

        // Airfield victory: reducing the hostile complex ends the battle with
        // a massive era-scaled bonus. The fireball keeps burning while the
        // banner runs, then the debrief reports the strike.
        if (!airfieldVictory && airfields[1].destroyed && !lan.active && !g_tutorial.active)
        {
            airfieldVictory = true;
            airfieldVictoryTimer = 0.0f;
            float victoryScale = GetEraRewardScale(GetAircraftSpec(player.specIndex).year);
            int victoryBonus = static_cast<int>(1500*victoryScale);
            thunderMetal += victoryBonus;
            sortieMetal += victoryBonus;
            progressDirty = true;
            effects.SpawnExplosion(airfields[1].position + Vector3{0.0f, 6.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 5.0f);
            shake = std::max(shake, 0.3f);
        }
        if (airfieldVictory) airfieldVictoryTimer += dt;
        // Burning wreckage for a destroyed hostile field, visible for kilometres.
        if (airfields[1].destroyed && GetRandomValue(0, 100) < 30)
        {
            Vector3 burnPos = airfields[1].position + Vector3{RandomFloat(-80.0f, 80.0f), 4.0f, RandomFloat(-80.0f, 80.0f)};
            effects.SpawnFire(burnPos, {0.0f, 6.0f, 0.0f}, 2.2f, 0.4f);
            effects.SpawnSmoke(burnPos, {0.0f, 14.0f, 0.0f}, 3.0f, 3.0f, Color{30, 28, 26, 120});
        }
        HandleAircraftCollisions(aircraft, effects, explosionSound, dt);
        effects.Update(dt);
        hitMarkerTimer = std::max(0.0f, hitMarkerTimer - dt);
        playerHitTimer = std::max(0.0f, playerHitTimer - dt);

        // Airfield service: parked on or near the runway, the ground crew repairs
        // damage, refuels the tank and reloads missiles and flares.
        bool spaceEraNow = airfields[0].position.y > 100.0f;
        bool nearAirfield = std::fabs(player.position.x) < 130.0f && player.position.z > -340.0f && player.position.z < 840.0f;
        if (spaceEraNow)
        {
            // On or beside the friendly station deck: the deck crew is the same
            // ground crew, the strip is just five kilometres up.
            float deckDx = std::fabs(player.position.x - airfields[0].position.x);
            float deckDz = std::fabs(player.position.z - airfields[0].position.z);
            float deckDy = std::fabs(player.position.y - airfields[0].position.y);
            nearAirfield = deckDx < kStationDeckWidth && deckDz < kStationDeckLength*0.5f + 40.0f && deckDy < 24.0f;
        }
        float groundSpeed = Vector3Length(player.velocity);
        if (player.grounded && nearAirfield && groundSpeed < 8.0f && player.active && !player.wreck)
        {
            float repairRate = 7.0f*dt;
            for (int part = 0; part < 5; ++part)
            {
                DamagePart* damagePart = GetDamagePart(player.damage, part);
                if (!damagePart->detached) damagePart->integrity = std::min(100.0f, damagePart->integrity + repairRate);
            }
            // Detached components are structurally rebuilt, but slowly.
            for (int part = 0; part < 5; ++part)
            {
                DamagePart* damagePart = GetDamagePart(player.damage, part);
                if (damagePart->detached)
                {
                    damagePart->integrity += 2.5f*dt;
                    if (damagePart->integrity >= 35.0f) damagePart->detached = false;
                }
            }
            player.damage.fireIntensity = std::max(0.0f, player.damage.fireIntensity - dt*0.8f);
            player.damage.fuelLeak = false;
            // Energy shields are not instant ground-crew repairs: they use the
            // same four-second combat regeneration rule everywhere.
            player.fuel = std::min(3600.0f, player.fuel + 150.0f*dt);
            const AircraftSpec& playerSpec = GetAircraftSpec(player.specIndex);
            int shortMax = 0;
            int longMax = 0;
            GetMissileLoadout(playerSpec, shortMax, longMax);
            if ((static_cast<int>(GetTime()*2.0f) % 3) == 0 && player.missilesShort < shortMax) ++player.missilesShort;
            if ((static_cast<int>(GetTime()*2.0f) % 2) == 0 && player.missilesLong < longMax) ++player.missilesLong;
            int flareMax = playerSpec.propulsion == PropulsionType::Jet ? 24 : 0;
            if ((static_cast<int>(GetTime()*2.0f) % 2) == 0 && player.flaresRemaining < flareMax) ++player.flaresRemaining;
            // Ordnance reloads one piece at a time while the stockpile can
            // cover it — the ground crew cannot conjure unbought bombs.
            if ((static_cast<int>(GetTime()*2.0f) % 2) == 0)
            {
                if (player.bombsCarried < kMaxBombsCarried && (g_tutorial.active || player.bombsCarried < g_ordnanceBombs))
                    ++player.bombsCarried;
                else if (player.rocketsCarried < kMaxRocketsCarried && (g_tutorial.active || player.rocketsCarried < g_ordnanceRockets))
                    ++player.rocketsCarried;
            }
        }

        // Recovery away from base: a pilot who survives a landing (or a
        // survivable crash-landing) out in the countryside waits for the
        // patrol truck. When it arrives the pilot is taken home — the sortie
        // ends in a small rescue bonus rather than a death.
        static float rescueTimer = 0.0f;
        if (player.grounded && !nearAirfield && groundSpeed < 8.0f && player.active && g_ejectSequence <= 0.0f)
        {
            rescueTimer += dt;
        }
        else if (!player.grounded || groundSpeed >= 8.0f)
        {
            rescueTimer = 0.0f;
        }
        if (rescueTimer > 4.0f)
        {
            thunderMetal += player.wreck ? 12 : 30;   // intact arrivals are worth more than wrecks
            SaveProgress(thunderMetal, unlockedMask, tankMask);
            rescueTimer = 0.0f;
            g_rescueFade = 1.6f;   // seconds of fade before the screen change
        }
        if (g_rescueFade > 0.0f)
        {
            g_rescueFade -= dt;
            if (g_rescueFade <= 0.0f)
            {
                // Taken away: back to the home screen, airframe written off or recovered.
                screen = GameScreen::NationSelect;
                player.active = false;
                continue;
            }
        }

        // Every bullet or missile hit landed by the player is worth Thunder
        // Metal, scaled by the tech era of the machine being flown: a 2040
        // airframe pays double what a 1940 airframe pays.
        float eraScale = GetEraRewardScale(GetAircraftSpec(player.specIndex).year);
        if (playerHitCount > 0)
        {
            if (!g_tutorial.active)
            {
                int hitReward = static_cast<int>(playerHitCount*100*eraScale);
                thunderMetal += hitReward;
                sortieMetal += hitReward;
                progressDirty = true;
            }
            playerHitCount = 0;
        }

        int oldScore = score;
        for (Aircraft& enemy : aircraft)
        {
            if (!enemy.player && enemy.faction != player.faction && !enemy.scoreCounted && (!enemy.active || enemy.wreck))
            {
                enemy.scoreCounted = true;
                if (enemy.criticallyDamagedByPlayer)
                {
                    // Kill: the player inflicted the decisive damage - torn wing or
                    // tail, dead engine, serious fire. Whether the enemy came apart
                    // in the air or rode the damage into the ground, the kill is
                    // yours either way. One Thunder Metal. Training kills pay
                    // nothing — the reward is the completion bonus.
                    ++score;
                    if (!g_tutorial.active)
                    {
                        int killReward = static_cast<int>(100*eraScale);
                        thunderMetal += killReward;
                        sortieMetal += killReward;
                        progressDirty = true;
                    }
                }
                else if (enemy.damagedByPlayer && !g_tutorial.active)
                {
                    // Assist: the player hit the aircraft before or after, but the
                    // critical damage was someone else's work. Era-scaled Thunder
                    // Metal, no kill credit.
                    int assistReward = static_cast<int>(100*eraScale);
                    thunderMetal += assistReward;
                    sortieMetal += assistReward;
                    progressDirty = true;
                }
                else if (enemy.wreck)
                {
                    // Someone else (a wingman) scored this one: count it toward
                    // clearing the wave but not toward the player's wallet.
                    ++score;
                }
            }
        }
        if (score != oldScore) shake = std::max(shake, 0.12f);

        // Persist Thunder Metal at most once per second so a sudden quit keeps progress.
        if (progressDirty)
        {
            saveTimer += dt;
            if (saveTimer > 1.0f)
            {
                SaveProgress(thunderMetal, unlockedMask, tankMask);
                progressDirty = false;
                saveTimer = 0.0f;
            }
        }

        // Continuous AI reinforcement: the old wave rule waited for a total
        // wipe, so shooting down two or three attackers could leave long dead
        // air. Instead each empty hostile slot musters a replacement over its
        // own base after a short delay, one slot at a time, keeping the cap at
        // kEnemyCount without ever exceeding it. LAN clients never spawn local
        // bots; only solo play or the host's AI authority does.
        int livingEnemyAi = 0;
        int enemySlots = 0;
        Aircraft* reinforcement = nullptr;
        int reinforcementSlot = 0;
        for (Aircraft& enemy : aircraft)
        {
            if (enemy.player || enemy.remoteControlled || enemy.faction == player.faction) continue;
            if (enemy.active && !enemy.wreck) ++livingEnemyAi;
            else if (reinforcement == nullptr)
            {
                reinforcement = &enemy;
                reinforcementSlot = enemySlots;
            }
            ++enemySlots;
        }

        bool aiAuthority = !lan.active || (lan.isHost && lan.aiEnabled);
        if (!g_tutorial.active && aiAuthority && reinforcement != nullptr && livingEnemyAi < kEnemyCount)
        {
            waveResetTimer += dt;
            float reinforcementDelay = livingEnemyAi == 0 ? 3.0f : 5.0f;
            if (waveResetTimer >= reinforcementDelay)
            {
                bool spaceEra = airfields[1].position.y > 100.0f;
                int enemySpecIndex = PickOpponentSpec(selectedSpecIndex, reinforcementSlot);
                uint8_t keepNetId = reinforcement->netId;
                int keepFaction = reinforcement->faction;
                Vector3 spawn;
                Vector3 entryVelocity = {0.0f, 0.0f, 0.0f};
                float spawnYaw = PI;
                if (spaceEra)
                {
                    spawn = airfields[1].position + Vector3{
                        RandomFloat(-180.0f, 180.0f) + reinforcementSlot*55.0f,
                        RandomFloat(1800.0f, 3200.0f),
                        RandomFloat(-160.0f, 160.0f)};
                    float entrySpeed = 200.0f*GetAircraftSpec(enemySpecIndex).speedFactor;
                    entryVelocity = {0.0f, -entrySpeed*0.20f, entrySpeed*0.88f};
                }
                else
                {
                    // Replacements form up high over the hostile complex and dive
                    // toward the middle of the battlefield, rather than appearing
                    // magically in the player's gunsight.
                    spawn = airfields[1].position + Vector3{
                        -160.0f + reinforcementSlot*82.0f,
                        RandomFloat(850.0f, 1350.0f),
                        620.0f - reinforcementSlot*55.0f};
                    Vector3 toBattle = {-spawn.x, -spawn.y, -spawn.z};
                    spawnYaw = atan2f(-toBattle.x, -toBattle.z);
                }
                ResetAircraft(*reinforcement, spawn, spawnYaw, false, 20 + reinforcementSlot, keepFaction, enemySpecIndex);
                reinforcement->netId = keepNetId;
                reinforcement->shellType = ShellType::AP;
                reinforcement->controls.throttle = 0.95f;
                if (spaceEra) reinforcement->velocity = entryVelocity;
                if (aiReinforcementTestMode)
                {
                    printf("ai-reinforcement-probe respawn: slot=%d previousLiving=%d active=%d baseDistance=%.1f pos=%.1f,%.1f,%.1f\n",
                           reinforcementSlot, livingEnemyAi, reinforcement->active ? 1 : 0,
                           Vector3Distance(reinforcement->position, airfields[1].position),
                           reinforcement->position.x, reinforcement->position.y, reinforcement->position.z);
                }
                waveResetTimer = 0.0f;
            }
        }
        else
        {
            waveResetTimer = 0.0f;
        }

        if (debriefTestMode && GetTime() > 1.4) player.wreck = true;

        if ((player.wreck || !player.active) && (!screenshotMode || debriefTestMode)) lossTimer += dt;
        else lossTimer = 0.0f;

        if (lossTimer > 1.7f)
        {
            if (progressDirty)
            {
                SaveProgress(thunderMetal, unlockedMask, tankMask);
                progressDirty = false;
                saveTimer = 0.0f;
            }
            screen = GameScreen::Debrief;
            SetSoundVolume(engineSound, 0.0f);
            continue;
        }

        // A won battle still ends at the debrief: four seconds of banner while
        // the airfield complex burns, then the pilot files the report.
        if (airfieldVictory && airfieldVictoryTimer > 4.0f)
        {
            if (progressDirty)
            {
                SaveProgress(thunderMetal, unlockedMask, tankMask);
                progressDirty = false;
                saveTimer = 0.0f;
            }
            screen = GameScreen::Debrief;
            SetSoundVolume(engineSound, 0.0f);
            continue;
        }

        if (playerHitTimer > 0.0f) shake = std::max(shake, 0.05f);
        if (player.damage.fireIntensity > 0.0f) shake = std::max(shake, 0.025f*player.damage.fireIntensity);
        if (player.controls.firing) shake = std::max(shake, 0.018f);

        // Missile launch thump: count the player's own live missiles — a new
        // one appearing means a launch this frame, a heavy jolt either way.
        int liveMissiles = 0;
        for (const Missile& missile : missiles)
        {
            if (missile.active && missile.ownerId == player.id) ++liveMissiles;
        }
        if (liveMissiles > prevPlayerMissiles) shake = std::max(shake, 0.085f);
        prevPlayerMissiles = liveMissiles;

        // Nearby explosions rattle the airframe: every blast spawns a
        // shockwave ring, so freshly-born rings are exactly the set of new
        // explosions this frame. Shake scales with blast size and proximity.
        for (const EffectSystem::Shockwave& wave : effects.shockwaves)
        {
            if (wave.life < wave.maxLife - dt*1.5f) continue;
            float distance = Vector3Distance(wave.position, player.position);
            float reach = 260.0f + wave.maxRadius*4.0f;
            if (distance < reach)
            {
                float blast = (1.0f - distance/reach)*std::min(1.0f, wave.maxRadius/60.0f);
                shake = std::max(shake, blast*0.34f);
            }
        }
        shake = std::max(0.0f, shake - dt*0.18f);

        UpdateCombatTexts(dt);

        if (!IsSoundPlaying(engineSound)) PlaySound(engineSound);
        SetSoundVolume(engineSound, player.active ? 0.12f + player.throttle*0.13f : 0.0f);
        SetSoundPitch(engineSound, 0.72f + player.throttle*0.42f + std::min(Vector3Length(player.velocity), 100.0f)*0.0015f);

        Camera3D camera = cockpitView ? MakeCockpitCamera(player, shake) : MakeChaseCamera(player);
        // Speed-widened FOV: as the airframe winds toward its top end the
        // world visibly opens up, the oldest speed sensation trick in flight
        // sims. Smoothly eased in from 120 m/s so the Gladiator's cruise is
        // untouched but a Mach 2.5 dash feels genuinely fast.
        {
            float speed = Vector3Length(player.velocity);
            float widen = std::clamp((speed - 120.0f)/170.0f, 0.0f, 1.0f);
            camera.fovy += widen*widen*13.0f;
        }
        // Chase view gets the shake too, damped — the cockpit already jitters
        // through MakeCockpitCamera, but the loose external camera would
        // otherwise sit eerily still while the world explodes.
        if (!cockpitView && shake > 0.0f)
        {
            camera.target.x += RandomFloat(-shake, shake)*3.2f;
            camera.target.y += RandomFloat(-shake, shake)*3.2f;
            camera.target.z += RandomFloat(-shake, shake)*3.2f;
        }

        // The whole 3D scene renders offscreen at native framebuffer
        // resolution; the post chain (bloom, highlight compression, grading,
        // FXAA) composites it to the screen before the HUD goes on top. If
        // the post shaders ever fail to load the direct path below is the
        // exact pre-pipeline behaviour.
        bool usePost = PostPipelineReady();
        // Sun shadow depth pass: the terrain skin and every live aircraft
        // re-rendered into the light-space orthographic volume. Runs ahead of
        // the sky so the world pass can sample the finished depth texture.
        bool shadowsOk = SunShadowsReady();
        if (shadowsOk)
        {
            SetTerrainDepthShaderOverride(terrain, SunShadowDepthShader());
            SunShadowsBegin(camera.position, sunDirection);
            DrawTerrainCasterGeometry(terrain);
            for (const Aircraft& craft : aircraft)
            {
                if (!craft.active && !craft.wreck) continue;
                DrawAircraft(craft);
            }
            SunShadowsEnd();
            SetTerrainDepthShaderOverride(terrain, worldShader);
            SunShadowsApply(worldShader);
        }

        if (usePost) PostSceneBegin();
        else BeginDrawing();
        ClearBackground({112, 169, 214, 255});
        // True 3D sky dome: a camera-centred gradient sphere drawn in the
        // default shader ahead of the lit world pass. The horizon haze tone
        // matches the distance fog exactly, so terrain melts into sky.
        BeginMode3D(camera);
        DrawSkyDome(camera.position, sunDirection);
        EndMode3D();

        float airFogDensity = 0.000055f;
        SetShaderValue(worldShader, locFogDensity, &airFogDensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(worldShader, locViewPos, &camera.position, SHADER_UNIFORM_VEC3);
        CollectSceneLights(effects, aircraft, nullptr, static_cast<float>(GetTime()));
        ApplySceneLights(worldShader);
        BeginShaderMode(worldShader);
        if (shadowsOk) SunShadowsBindDepthTexture();
        g_cameraPosition = camera.position;
        BeginMode3D(camera);
        DrawTerrain(trees, terrain);
        DrawAirfieldGuns();
        if (airfieldDamageTestMode)
        {
            airfields[1].hp = airfields[1].maxHp*0.35f;
            airfields[0].hp = airfields[0].maxHp*0.75f;
        }
        EndShaderMode();
        DrawSpaceStations();
        // Station scars stay in the same unlit pass as the hull: the aircraft
        // shader's specular response otherwise turns smoke and scorch marks
        // into pale balloons, recreating the white-station problem through
        // the damage layer.
        for (const Airfield& field : airfields)
        {
            if (field.position.y > 100.0f) DrawAirfieldDamage(field, (float)GetTime());
        }
        DrawBattlefieldForceField(player.position, static_cast<float>(GetTime()));
        BeginShaderMode(worldShader);
        if (shadowsOk) SunShadowsBindDepthTexture();
        DrawClouds(clouds, camera, particleTexture, sunDirection);
        for (const Airfield& field : airfields)
        {
            if (field.position.y <= 100.0f) DrawAirfieldDamage(field, (float)GetTime());
        }

        {
            float rimHigh = 1.0f;
            float rimLow = 0.30f;
            if (g_locRimBoost >= 0) SetShaderValue(worldShader, g_locRimBoost, &rimHigh, SHADER_UNIFORM_FLOAT);
            for (const Aircraft& craft : aircraft)
            {
                if (cockpitView && craft.player) continue;
                DrawAircraft(craft);
            }
            if (g_locRimBoost >= 0) SetShaderValue(worldShader, g_locRimBoost, &rimLow, SHADER_UNIFORM_FLOAT);
        }
        // Contact shadows: soft silhouettes projected straight down onto the
        // terrain. Altitude judgement is life at treetop level, so the shadow
        // stays crisp near the ground and dissolves as the aircraft climbs —
        // by 140 m it is gone entirely. Wrecks on the deck keep full shadow.
        for (const Aircraft& craft : aircraft)
        {
            if (!craft.active && !craft.wreck) continue;
            float altitude = craft.position.y - TerrainHeight(craft.position.x, craft.position.z);
            float shadowAlpha = craft.wreck ? 0.85f : std::clamp(1.0f - altitude/140.0f, 0.0f, 1.0f)*0.8f;
            if (shadowAlpha > 0.02f)
            {
                Basis shadowBasis = GetBasis(craft);
                float yaw = atan2f(shadowBasis.forward.x, shadowBasis.forward.z);
                DrawBlobShadow({craft.position.x, TerrainHeight(craft.position.x, craft.position.z), craft.position.z}, 11.5f, 9.5f, yaw, shadowAlpha);
            }
        }

        DrawBullets(bullets);
        DrawMissiles(missiles);
        DrawOrdnance(ordnance);
        DrawEffects(effects, camera, particleTexture);
        EndMode3D();
        EndShaderMode();
        if (usePost)
        {
            PostSceneEnd();
            BeginDrawing();
            PostPresentScreen(screenWidth, screenHeight);
        }
        else DrawVignette(screenWidth, screenHeight, 0.8f);

        DrawTargetMarkers(camera, aircraft, screenWidth, screenHeight);
        DrawAirfieldMarkers(camera, airfields, player.faction, screenWidth, screenHeight);
        DrawCombatTexts(camera, screenWidth, screenHeight);
        if (cockpitView) DrawCockpitOverlay(screenWidth, screenHeight, player, virtualMouse);
        else
        {
            // Chase view: project the guns' convergence point far down the nose
            // line so the crosshair sits where bullets actually go, plus the
            // small steering circle at the mouse position.
            Basis aimBasis = GetBasis(player);
            Vector3 aimPoint = player.position + aimBasis.forward*700.0f;
            Vector2 aimScreen = GetWorldToScreen(aimPoint, camera);
            int ax = static_cast<int>(aimScreen.x);
            int ay = static_cast<int>(aimScreen.y);
            Color crossColor = {230, 240, 235, 200};
            DrawCircleLines(ax, ay, 10, crossColor);
            DrawLine(ax - 16, ay, ax - 5, ay, crossColor);
            DrawLine(ax + 5, ay, ax + 16, ay, crossColor);
            DrawLine(ax, ay - 16, ax, ay - 5, crossColor);
            DrawLine(ax, ay + 5, ax, ay + 16, crossColor);
            DrawCircle(ax, ay, 1.6f, crossColor);
            DrawCircleLines(static_cast<int>(virtualMouse.x), static_cast<int>(virtualMouse.y), 8, Color{255, 255, 255, 130});
        }
        // Force-field proximity annunciator: the shimmering wall is visible
        // in world space, but the pilot also needs an unambiguous cue when
        // the containment field has started pushing the airframe back.
        {
            float boundaryDistance = std::max(std::fabs(player.position.x), std::fabs(player.position.z));
            float softStart = kWorldSize*0.5f - kBattlefieldForceFieldMargin;
            if (boundaryDistance > softStart)
            {
                float pressure = std::clamp((boundaryDistance - softStart)/kBattlefieldForceFieldMargin, 0.0f, 1.0f);
                float pulse = 0.65f + 0.35f*sinf(static_cast<float>(GetTime())*(5.0f + pressure*7.0f));
                const char* fieldWarning = "FORCE FIELD - RETURN TO THE BATTLE";
                int fw = MeasureText(fieldWarning, 24);
                Color warningColor = {255, static_cast<unsigned char>(170 + 60*pressure), 70, static_cast<unsigned char>(190 + 65*pulse)};
                DrawText(fieldWarning, screenWidth/2 - fw/2, static_cast<int>(screenHeight*0.19f), 24, warningColor);
            }
        }

        // ---- RWR warnings: screaming red, impossible to miss by design ----
        g_missileInboundTimer = std::max(0.0f, g_missileInboundTimer - dt);
        g_gearToggleFlash = std::max(0.0f, g_gearToggleFlash - dt);
        {
            bool missileThreat = false;
            for (const Missile& missile : missiles)
                if (missile.active && !missile.targetIsStation && missile.targetId == player.id) { missileThreat = true; break; }
            if (missileThreat) g_missileInboundTimer = std::max(g_missileInboundTimer, 0.6f);

            float flashPhase = sinf(static_cast<float>(GetTime())*14.0f);
            bool flashOn = flashPhase > -0.2f;
            if (g_missileInboundTimer > 0.0f)
            {
                if (!IsSoundPlaying(missileWarningSound)) PlaySound(missileWarningSound);
                if (flashOn)
                {
                    const char* warn = "!!! MISSILE INBOUND - BREAK - FLARE [F] !!!";
                    int tw = MeasureText(warn, 34);
                    DrawText(warn, screenWidth/2 - tw/2 + 2, screenHeight*3/4 + 2, 34, Color{40, 0, 0, 235});
                    DrawText(warn, screenWidth/2 - tw/2, screenHeight*3/4, 34, Color{255, 30, 20, 255});
                }
            }
            else if (g_lockOnExposure > 1.1f)
            {
                if (!IsSoundPlaying(lockWarningSound)) PlaySound(lockWarningSound);
                if (flashOn)
                {
                    const char* warn = "!! LOCK ON WARNING - MANEUVER !!";
                    int tw = MeasureText(warn, 28);
                    DrawText(warn, screenWidth/2 - tw/2 + 2, screenHeight*3/4 + 2, 28, Color{40, 0, 0, 235});
                    DrawText(warn, screenWidth/2 - tw/2, screenHeight*3/4, 28, Color{255, 60, 30, 245});
                }
            }
            else
            {
                StopSound(lockWarningSound);
            }
            if (g_missileInboundTimer <= 0.0f) StopSound(missileWarningSound);
        }

        // Gear state annunciator
        if (player.active && !player.wreck)
        {
            const char* gearText = player.gearDown ? "GEAR DOWN [H]" : "GEAR UP [H]";
            Color gearColor = player.gearDown ? Color{120, 255, 140, 220} : Color{255, 200, 90, 220};
            if (g_gearToggleFlash > 0.0f || player.gearDown)
                DrawText(gearText, 18, screenHeight - 152, 15, gearColor);
        }

        // Eject button: the only honourable exit from a losing fight. Bottom
        // right of the HUD, deliberately small and out of the firing hand's
        // way — clicking it is never an accident.
        if (player.active && !player.wreck && !player.grounded && g_ejectSequence <= 0.0f)
        {
            Rectangle ejectButton = {static_cast<float>(screenWidth - 132), static_cast<float>(screenHeight - 64), 112.0f, 36.0f};
            bool ejectHover = CheckCollisionPointRec(GetMousePosition(), ejectButton);
            DrawRectangleRounded(ejectButton, 0.2f, 6, ejectHover ? Color{120, 30, 24, 220} : Color{64, 22, 18, 190});
            DrawRectangleRoundedLines(ejectButton, 0.2f, 6, Color{200, 80, 60, 220});
            DrawText("EJECT", static_cast<int>(ejectButton.x + 30), static_cast<int>(ejectButton.y) + 10, 16, RAYWHITE);
            if (ejectHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                g_ejectSequence = 2.8f;
                player.pilotEjected = true;
                player.controls.throttle = 0.0f;
                player.throttle = 0.0f;
            }
        }

        // Eject sequence: canopy blows, the aircraft drifts pilotless, the
        // screen fades to black and the sortie ends back at the home screen.
        if (g_ejectSequence > 0.0f)
        {
            g_ejectSequence -= dt;
            float fadeT = std::clamp((2.8f - g_ejectSequence)/2.2f, 0.0f, 1.0f);
            if (g_ejectSequence < 1.9f)
            {
                DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, fadeT*0.85f));
                const char* ejectText = "EJECTED - RECOVERY TEAM EN ROUTE";
                DrawText(ejectText, screenWidth/2 - MeasureText(ejectText, 22)/2, screenHeight/2 - 11, 22, Fade(RAYWHITE, fadeT));
            }
            if (g_ejectSequence <= 0.0f)
            {
                player.wreck = true;
                screen = GameScreen::NationSelect;
                SetSoundVolume(engineSound, 0.0f);
                continue;
            }
        }

        DrawRadarScope(screenWidth, screenHeight, player, aircraft);
        DrawHelpText(screenHeight, cockpitView);

        if (hitMarkerTimer > 0.0f)
        {
            int centerX = screenWidth/2;
            int centerY = screenHeight/2;
            Color hitColor = {255, 215, 70, 240};
            for (int offset = 0; offset < 2; ++offset)
            {
                DrawLine(centerX - 24 - offset, centerY - 24 - offset, centerX - 8, centerY - 8, hitColor);
                DrawLine(centerX + 24 + offset, centerY - 24 - offset, centerX + 8, centerY - 8, hitColor);
                DrawLine(centerX - 24 - offset, centerY + 24 + offset, centerX - 8, centerY + 8, hitColor);
                DrawLine(centerX + 24 + offset, centerY + 24 + offset, centerX + 8, centerY + 8, hitColor);
            }
        }

        if (playerHitTimer > 0.0f)
        {
            unsigned char alpha = static_cast<unsigned char>(120.0f*playerHitTimer/0.28f);
            DrawRectangle(0, 0, screenWidth, 18, Color{180, 0, 0, alpha});
            DrawRectangle(0, screenHeight - 18, screenWidth, 18, Color{180, 0, 0, alpha});
            DrawRectangle(0, 0, 18, screenHeight, Color{180, 0, 0, alpha});
            DrawRectangle(screenWidth - 18, 0, 18, screenHeight, Color{180, 0, 0, alpha});
        }

        int enemiesDown = 0;
        int totalEnemies = 0;
        for (const Aircraft& enemy : aircraft)
        {
            if (!enemy.player && enemy.faction != player.faction)
            {
                ++totalEnemies;
                if (!enemy.active || enemy.wreck) ++enemiesDown;
            }
        }
        DrawText(TextFormat("BANDITS DOWN %d/%d", enemiesDown, totalEnemies), screenWidth - 210, 15, 17, RAYWHITE);
        DrawText(TextFormat("SCORE %d", score), screenWidth - 210, 37, 17, GOLD);

        if (player.grounded)
        {
            bool nearAirfieldHud = std::fabs(player.position.x) < 130.0f && player.position.z > -340.0f && player.position.z < 840.0f;
            if (!nearAirfieldHud && player.grounded && Vector3Length(player.velocity) < 8.0f && player.active && g_rescueFade <= 0.0f)
            {
                const char* rescueText = player.wreck ? "WRECKED IN THE FIELD - recovery team inbound..." : "LANDED IN HOSTILE COUNTRY - recovery team inbound...";
                int rtw = MeasureText(rescueText, 18);
                DrawText(rescueText, screenWidth/2 - rtw/2, screenHeight - 180, 18, Color{255, 210, 120, 255});
            }
            if (g_rescueFade > 0.0f)
            {
                float fadeAmt = 1.0f - std::clamp(g_rescueFade/1.6f, 0.0f, 1.0f);
                DrawRectangle(0, 0, screenWidth, screenHeight, Color{0, 0, 0, static_cast<unsigned char>(fadeAmt*230)});
                const char* rescueOut = "RECOVERED - the patrol truck takes you home";
                int rw2 = MeasureText(rescueOut, 22);
                DrawText(rescueOut, screenWidth/2 - rw2/2, screenHeight/2 - 11, 22, Color{240, 220, 170, static_cast<unsigned char>(std::min(255.0f, fadeAmt*400.0f))});
            }
            if (nearAirfieldHud && Vector3Length(player.velocity) < 8.0f)
            {
                const char* serviceText = "GROUND CREW: REPAIRING - REFUELING - REARMING";
                DrawText(serviceText, screenWidth/2 - MeasureText(serviceText, 20)/2, 80, 20, Color{120, 230, 140, 255});
            }
            else
            {
                const char* groundText = "W throttle up to taxi - pull back at speed to rotate";
                DrawText(groundText, screenWidth/2 - MeasureText(groundText, 17)/2, 80, 17, Color{210, 220, 200, 220});
            }
        }

        if (airfieldVictory)
        {
            DrawRectangle(0, screenHeight/2 - 100, screenWidth, 120, Color{0, 0, 0, 150});
            const char* victoryText = airfields[1].position.y > 100.0f ? "ENEMY STATION DESTROYED" : "ENEMY AIRFIELD DESTROYED";
            DrawText(victoryText, screenWidth/2 - MeasureText(victoryText, 40)/2, screenHeight/2 - 70, 40, Color{255, 215, 90, 255});
            float victoryScale2 = GetEraRewardScale(GetAircraftSpec(player.specIndex).year);
            const char* bonusText = TextFormat("STRIKE BONUS +%d THUNDER METAL", static_cast<int>(1500*victoryScale2));
            DrawText(bonusText, screenWidth/2 - MeasureText(bonusText, 20)/2, screenHeight/2 - 18, 20, GOLD);
        }

        // Flight & Strike Basics: instruction banner and the completion award.
        if (g_tutorial.active && g_tutorial.phase == 1)
        {
            TutorialState& tut = g_tutorial;
            static const char* flightStepText[] = {
                "STEP 1/6 - TAKE OFF: hold W for full throttle, pull back at speed",
                "STEP 2/6 - CLIMB above 250 metres",
                "STEP 3/6 - GUNS: left click or SPACE to fire",
                "STEP 4/6 - INTERCEPT: destroy the patrol drone - centre it, wait for LOCK, press M",
                "STEP 5/6 - STRIKE: dive on the enemy airfield, press B to drop bombs",
                "STEP 6/6 - ROCKETS: press G for a precision strike on the airfield",
            };
            if (tut.step < 6)
            {
                const char* stepText = flightStepText[tut.step];
                DrawRectangle(0, 64, screenWidth, 52, {8, 10, 8, 190});
                DrawText("FLIGHT & STRIKE BASICS", 24, 78, 18, GOLD);
                DrawText(stepText, screenWidth/2 - MeasureText(stepText, 19)/2, 76, 19, RAYWHITE);
                if (tut.step == 1)
                {
                    const char* altMeter = TextFormat("ALT %.0f / 250 m", player.position.y);
                    DrawText(altMeter, screenWidth/2 - MeasureText(altMeter, 14)/2, 98, 14, {200, 200, 170, 220});
                }
                if (tut.step >= 4)
                {
                    const char* ordnanceMeter = TextFormat("bombs %d  rockets %d  -  airfield hp %.0f",
                                                           player.bombsCarried, player.rocketsCarried, airfields[1].hp);
                    DrawText(ordnanceMeter, screenWidth/2 - MeasureText(ordnanceMeter, 14)/2, 98, 14, {255, 200, 110, 220});
                }
            }
            else
            {
                DrawRectangle(0, screenHeight/2 - 96, screenWidth, 140, {8, 10, 8, 220});
                const char* done = "TRAINING COMPLETE";
                DrawText(done, screenWidth/2 - MeasureText(done, 34)/2, screenHeight/2 - 76, 34, GOLD);
                const char* award = g_tutorialDone ? "ENTER - return to headquarters"
                                                   : "ENTER - claim +250 THUNDER METAL and return to headquarters";
                DrawText(award, screenWidth/2 - MeasureText(award, 18)/2, screenHeight/2 - 24, 18, RAYWHITE);
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || tutorialTestMode)
                {
                    if (!g_tutorialDone)
                    {
                        g_tutorialDone = true;
                        thunderMetal += kTutorialBonus;
                        sortieMetal += kTutorialBonus;
                        progressDirty = true;
                        SaveProgress(thunderMetal, unlockedMask, tankMask);
                    }
                    if (tutorialTestMode) { printf("tutorial-test: TRAINING COMPLETE bonus=%d tutorialDone=%d\n", kTutorialBonus, g_tutorialDone ? 1 : 0); fflush(stdout); }
                    g_tutorial.active = false;
                    armourMode = false;
                    screen = GameScreen::NationSelect;
                    EnableCursor();
                    continue;
                }
            }
        }

        const char* restartText = "Loss recorded - proceeding to debrief";
        if (!player.active)
        {
            DrawRectangle(0, screenHeight/2 - 70, screenWidth, 130, Color{0, 0, 0, 145});
            DrawText("AIRCRAFT DESTROYED", screenWidth/2 - MeasureText("AIRCRAFT DESTROYED", 38)/2, screenHeight/2 - 40, 38, RED);
            DrawText(restartText, screenWidth/2 - MeasureText(restartText, 22)/2, screenHeight/2 + 15, 22, RAYWHITE);
        }
        else if (player.wreck)
        {
            DrawRectangle(0, screenHeight/2 - 55, screenWidth, 100, Color{0, 0, 0, 125});
            DrawText("AIRCRAFT CRITICAL - LOSS OF CONTROL", screenWidth/2 - MeasureText("AIRCRAFT CRITICAL - LOSS OF CONTROL", 30)/2, screenHeight/2 - 30, 30, ORANGE);
            DrawText(restartText, screenWidth/2 - MeasureText(restartText, 20)/2, screenHeight/2 + 12, 20, RAYWHITE);
        }

        EndDrawing();

        if (screenshotMode)
        {
            if (screenshotFrame % 60 == 0)
            {
                Basis debugBasis = GetBasis(player);
                int wreckedEnemies = 0;
                for (const Aircraft& enemy : aircraft)
                {
                    if (!enemy.player && (!enemy.active || enemy.wreck)) ++wreckedEnemies;
                }
                float enemyTail = aircraft.size() > 1 ? aircraft[1].damage.tail.integrity : -1.0f;
                float enemyHull = aircraft.size() > 1 ? aircraft[1].damage.fuselage.integrity : -1.0f;
                float enemyShield = aircraft.size() > 1 ? aircraft[1].shield : -1.0f;
                float playerShield = player.shield;
                float enemyFire = aircraft.size() > 1 ? aircraft[1].damage.fireIntensity : -1.0f;
                float enemy2Hull = aircraft.size() > 2 ? aircraft[2].damage.fuselage.integrity : -1.0f;
                float enemy3Hull = aircraft.size() > 3 ? aircraft[3].damage.fuselage.integrity : -1.0f;
                float net2Shield = -1.0f;
                for (const Aircraft& craft : aircraft)
                {
                    if (craft.remoteControlled && craft.netId == 2) net2Shield = craft.shield;
                }
                if (tutorialTestMode)
                {
                    float tdx = player.position.x - airfields[1].position.x;
                    float tdz = player.position.z - airfields[1].position.z;
                    printf("   tut-step=%d afDist=%.0f afHp=%.0f bombs=%d rkts=%d pos=(%.0f,%.0f) ordnance=%d\n",
                           g_tutorial.step, sqrtf(tdx*tdx + tdz*tdz), airfields[1].hp,
                           player.bombsCarried, player.rocketsCarried, player.position.x, player.position.z,
                           static_cast<int>(ordnance.size()));
                    for (size_t oi = 0; oi < ordnance.size() && oi < 3; ++oi)
                        if (ordnance[oi].active)
                            printf("   ord[%zu] pos=(%.0f,%.0f,%.0f) vel=(%.0f,%.0f,%.0f) life=%.1f\n", oi,
                                   ordnance[oi].position.x, ordnance[oi].position.y, ordnance[oi].position.z,
                                   ordnance[oi].velocity.x, ordnance[oi].velocity.y, ordnance[oi].velocity.z,
                                   ordnance[oi].life);
                }
                if (forceFieldTestMode)
                {
                    printf("forcefield-probe t=%02ds x=%.1f z=%.1f vx=%.1f vz=%.1f edgeExcess=%.1f\n",
                           screenshotFrame/60, player.position.x, player.position.z,
                           player.velocity.x, player.velocity.z,
                           std::max(std::fabs(player.position.x), std::fabs(player.position.z)) - kWorldSize*0.5f);
                }
                printf("t=%02ds alt=%.1f speed=%.1f vy=%.2f pitch=%.2f fx=%.2f fz=%.2f throttle=%.2f score=%d hits=%d wrecks=%d playerHull=%.1f playerShield=%.1f enemyHull=%.1f enemyShield=%.1f enemyTail=%.1f enemyFire=%.1f msl=%d h2=%.1f h3=%.1f n2sh=%.1f activeMsl=%d\n",
                       screenshotFrame/60, player.position.y, Vector3Length(player.velocity),
                       player.velocity.y, debugBasis.forward.y, debugBasis.forward.x, debugBasis.forward.z, player.throttle, score, playerHitCount, wreckedEnemies,
                       player.damage.fuselage.integrity, playerShield, enemyHull, enemyShield, enemyTail, enemyFire, player.missilesShort + player.missilesLong, enemy2Hull, enemy3Hull, net2Shield,
                       static_cast<int>(missiles.size()));
                for (const Aircraft& dbg : aircraft)
                {
                    if (!dbg.player && dbg.id >= 20)
                    {
                        printf("e%d alt=%.0f spd=%.0f grnd=%d\n", dbg.id, dbg.position.y, Vector3Length(dbg.velocity), dbg.grounded ? 1 : 0);
                        break;
                    }
                }
                int remoteCount = 0;
                for (const Aircraft& craft : aircraft)
                {
                    if (craft.remoteControlled) ++remoteCount;
                }
                printf("remote=%d\n", remoteCount);
            }
            ++screenshotFrame;
            if (screenshotFrame == screenshotCaptureFrame) TakeScreenshot(screenshotPath.c_str());
            if (screenshotFrame > screenshotCaptureFrame + 4) break;
        }
    }

    if (progressDirty) SaveProgress(thunderMetal, unlockedMask, tankMask);
    EnableCursor();
    UnloadTexture(logoTexture);
    UnloadShader(worldShader);
    UnloadSound(gunSound);
    UnloadSound(cannonSound);
    UnloadSound(machineGunSound);
    UnloadSound(explosionSound);
    UnloadSound(engineSound);
    if (streamedMusic)
    {
        UnloadMusicStream(menuMusic);
        UnloadMusicStream(combatMusic);
    }
    UnloadAudioStream(musicStream);
    UnloadTexture(particleTexture);
    UnloadTerrainVisuals(terrain);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
