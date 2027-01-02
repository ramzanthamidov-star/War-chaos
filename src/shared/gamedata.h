#pragma once

#include <version.h>  // CMake-generated single version source — see version.h.in
#include "raylib.h"
#define RAYMATH_STATIC_INLINE
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <cstring>
#ifdef _WIN32
    // The Win32 API claims names raylib also uses (CloseWindow, ShowCursor,
    // Rectangle, the PlaySound macro) and pollutes min/max. These guards keep
    // only the networking portions of windows.h.
    #define WIN32_LEAN_AND_MEAN
    #define NOUSER
    #define NOGDI
    #define NOSOUND
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using SocketHandle = SOCKET;
    constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
    inline void CloseSocket(SocketHandle fd) { closesocket(fd); }
    // Winsock needs one process-wide startup before any socket call.
    struct WsaLifetime
    {
        WsaLifetime() { WSADATA data; WSAStartup(MAKEWORD(2, 2), &data); }
        ~WsaLifetime() { WSACleanup(); }
    };
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <unistd.h>
    using SocketHandle = int;
    constexpr SocketHandle kInvalidSocket = -1;
    inline void CloseSocket(SocketHandle fd) { close(fd); }
#endif
#include <string>
#include <unordered_map>
#include <vector>
#include <filesystem>
#include <thread>
#include <atomic>
#include <sstream>
#include <cctype>

// Supabase cloud save configuration.
constexpr const char* kSupabaseUrl = "https://dcllqzgkkgrqeixirwkg.supabase.co";
constexpr const char* kSupabaseKey = "sb_publishable_Xr0o5pinXAQTOslpxlB2hA_hDXQpFIt";

// Join an application-relative path (e.g. "assets/shaders/warchaos.vs") with
// the executable directory (raylib's GetApplicationDirectory()), so client
// asset and config paths resolve relative to the executable instead of a
// hardcoded /Users/... location.
std::string AppRelativePath(const char* relative);

// Shell-quote a string for safe use inside a popen/curl command line.
std::string ShellQuote(const char* s);
// Run a shell command and capture stdout. Returns empty string on failure.
std::string CurlCapture(const std::string& cmd);

// ---- Cloud save / auth state (Supabase) ----
extern std::atomic<bool> gCloudLoggedIn; // true after a successful login/register
extern std::string gCloudCallsign;   // player's callsign (display name)
extern std::string gCloudUserId;     // Supabase auth user id (uuid)
extern std::string gCloudAccessToken; // JWT access token for authenticated requests
extern std::string gCloudRole;       // profile role ("owner", etc.)
extern std::atomic<bool> gCloudBusy; // true while a cloud request is in flight
extern std::atomic<bool> gCloudLoadDone;  // true once cloud save has been loaded
extern bool gCloudIsDeveloper;       // true when the loaded profiles row has is_dev=true

// Interactive tutorial: a two-phase guided training mission (Tank Basics,
// then Flight & Strike Basics) driven entirely inside the normal combat
// loops. Completion pays a one-time thunder_metal bonus, persisted so the
// bonus can never be claimed twice.
struct TutorialState
{
    bool active = false;
    int phase = 0;          // 0 = Tank Basics, 1 = Flight & Strike Basics
    int step = 0;
    Vector3 anchor{};       // position the current step measures from
    float progress = 0.0f;  // step-specific accumulator (distance, radians...)
    float lastYaw = 0.0f;
    float lastTurretYaw = 0.0f;
    float stepStartHp = 0.0f;   // airfield hp when an ordnance step began
    bool completionBanner = false;  // waiting for the pilot to acknowledge
    int droneSpawned = 0;     // flight phase: the patrol drone is in the air
    bool singlePhase = false; // pre-start hub launches ground/air training separately
};
extern TutorialState g_tutorial;
extern bool g_tutorialDone;        // one-time completion bonus already claimed
extern bool g_cloudHasTutorial;    // true when the profiles row exposes tutorial_done
constexpr int kTutorialBonus = 250;

// Ordnance inventory (purchased with thunder_metal, persisted in the optional
// profiles.ordnance text column as 6 digits: 3-digit bomb stock + 3-digit
// rocket stock). Counts are account-wide; each sortie draws from the stock.
extern int g_ordnanceBombs;        // bombs in the account stockpile
extern int g_ordnanceRockets;      // rockets in the account stockpile
extern int g_redDiamonds;          // premium currency — rare drops and custom vehicles
extern unsigned long long g_customMask; // ownership bits for the custom-vehicle line
extern bool g_cloudHasOrdnance;    // true when the profiles row exposes the ordnance column
extern bool g_cloudHasDiamonds;    // true when the profiles row exposes the red_diamonds column

// The game owner's fixed Supabase auth user id. This account always has every
// vehicle unlocked regardless of the stored bitmask.
inline const char* OwnerUserId()
{
    return "0114cc46-405a-48f4-a034-32a8926f6629";
}

// True when the logged-in account is the owner: server-side is_dev flag,
// profile role "owner", or the owner's fixed user id.
inline bool IsOwnerAccount()
{
    return gCloudLoggedIn &&
           (gCloudIsDeveloper || gCloudRole == "owner" || gCloudUserId == OwnerUserId());
}

// Dev / owner mode: the account owner (is_dev=true, role="owner", or the
// owner's user id) can test any vehicle immediately. This affects only what
// the UI treats as unlocked; the saved bitmasks are never rewritten.
inline bool DeveloperUnlockAll()
{
    return IsOwnerAccount();
}

void CloudSetStatus(const std::string& status);
std::string CloudGetStatus();

// Convert a callsign to a Supabase Auth email: lowercase + @warchaos.com
std::string CloudEmailForCallsign(const std::string& callsign);

// Asynchronous cloud operations (run on background std::thread).
void CloudLogin(const std::string& callsign, const std::string& password);
void CloudRegister(const std::string& callsign, const std::string& password);
void CloudRegisterWithEmail(const std::string& callsign, const std::string& email, const std::string& password);
void CloudSendRecovery(const std::string& emailOrCallsign);
std::string UserHomeDir();
bool CloudLoginWithRefreshToken(const std::string& refreshToken);
std::string CloudReadSessionCookie();
void CloudClearSessionCookie();
void CloudLoadProgress(int& thunderMetal, unsigned long long& unlockedMask, unsigned long long& tankMask);
void CloudSaveProgress(int thunderMetal, unsigned long long unlockedMask, unsigned long long tankMask);

extern Vector3 g_cameraPosition;
extern Shader g_worldShader;
extern int g_tankNetLocalId;   // 0 offline; otherwise this machine's netId
extern bool g_tankNetActive;
struct LanTankHitPacket;
void LanQueueTankHit(uint8_t victim, uint8_t shooter, float damage, Vector3 pos);
extern int g_locDetailAmount;
extern int g_locGroundAdjust;
extern int g_locRimBoost;
extern int g_locTankCamo;    // procedural camo branch toggle for scan tanks
extern int g_locCamoParams;  // vec4: style, scale, seed, dust
extern int g_locCamoA;       // base paint colour
extern int g_locCamoB;       // disruptive colour 1
extern int g_locCamoC;       // disruptive colour 2 / wear highlight
extern int g_locCamoFrame;   // vec4: world anchor xyz + hull yaw for primitive tanks
extern int g_locTreadActive;
extern int g_locUvOffL;
extern int g_locUvOffR;

// ---- Forward declarations ----
enum class GameScreen;
enum class LanPacketType : uint8_t;
enum class Nation;
enum class PropulsionType;
enum class ShellType;
enum class TankPenResult;
enum class TankShellType;
enum class WingPlanform;
struct Aircraft;
struct AircraftPaint;
struct AircraftSpec;
struct Airfield;
struct AirframeFeatures;
struct ArmamentSpec;
struct Basis;
struct Bullet;
struct Cloud;
struct ControlInput;
struct DamagePart;
struct DamageState;
struct DebrisPiece;
struct EffectSystem;
struct Flare;
struct GroundPatch;
struct HedgeRow;
struct HitZone;
struct LanFlarePacket;
struct LanHitPacket;
struct LanJoinPacket;
struct LanLobbyEntry;
struct LanLobbyPacket;
struct LanPeer;
struct LanSession;
struct LanStartPacket;
struct LanStatePacket;
struct Missile;
struct MusicNote;
struct Ordnance;
struct Particle;
struct Tank;
struct TankArmorProfile;
struct TankArmorSpec;
struct TankGunSpec;
struct TankKillAnalysis;
struct TankModelAsset;
struct TankObstacle;
struct TankShell;
struct TankSpec;
struct TankVisuals;
struct TerrainVisuals;
struct Tree;

// ---- Global state ----
extern LanSession* gLanSession;
extern TankKillAnalysis g_killAnalysis;
extern std::vector<TankObstacle>* gTankObstacles ;
extern int g_dbgTankShotsFired ;
extern int g_dbgTankHits ;
extern int g_dbgAllyPens ;
extern int g_dbgEnemyPens ;
extern int g_dbgAllyRicos ;
extern int g_dbgEnemyRicos ;
extern int g_dbgAllyHits ;
extern int g_dbgEnemyHits ;
extern int g_dbgAllyShots ;
extern int g_dbgEnemyShots ;
extern int g_dbgTankPens ;
extern int g_dbgTankRicochets ;
extern int g_dbgTankTracks ;
extern int g_enemyNationPick ;
extern int g_ffaMode;
extern float g_missileInboundTimer;
extern float g_lockOnExposure;
extern float g_gearToggleFlash;
extern float g_ejectSequence;   // >0 while the eject camera animation runs
extern int g_rescueOutcome;     // 0 none, 1 rescued, 2 captured, 3 died
extern int g_enemyTierOffset ;   // 0 equal, -1 weaker, -2 much weaker
extern bool g_wcHangarShadowSkip;   // hangar backdrop draws its own soft contact shadows
// Player upgrade investment: [specIndex][line] where line is 0 armor,
// 1 shells, 2 crew, 3 camo. Persisted in the save file.
extern unsigned char g_tankUpgrades[64][4];
int GetTankUpgradeCost(int specIndex, int line);

// Fighter upgrade investment: [specIndex][line] where line is
// 0 engine/compressor, 1 airframe/wing, 2 weapons/cooling, 3 countermeasures/avionics.
// Persisted in the save file (fighter_upgrades column).
extern unsigned char g_fighterUpgrades[64][5];
int GetFighterUpgradeCost(int specIndex, int line);

// ---- Function prototypes ----

// The command architecture: input devices never touch simulation state. Input
// gathering produces a command; the simulation consumes commands — locally for
// single player, or on the server once networked. This is the unit the server
// receives over the wire.
struct TankCommand
{
    float throttle = 0.0f;        // -1 reverse .. +1 forward
    float steer = 0.0f;           // -1 left .. +1 right
    float aimYawDelta = 0.0f;     // relative aim change this tick (mouse motion)
    float aimElevationDelta = 0.0f;
    bool fireMain = false;
    bool fireMg = false;
    int shellType = -1;           // -1 = no change requested
};


// 2040s shield economics are deliberately simple and legible: one bullet is
// one shield point, one missile is thirty, so a fresh bubble absorbs exactly
// sixty gun hits or two missiles before overflow reaches the airframe.
constexpr float kEnergyShieldMax = 60.0f;
constexpr float kEnergyShieldRegenDelay = 4.0f;
constexpr float kEnergyShieldRegenRate = 20.0f;
enum class AircraftDamageSource
{
    Generic,
    Bullet,
    Missile
};


const AircraftSpec& GetAircraftSpec(int index);
const char* GetNationName(Nation nation);
float RandomFloat(float minimum, float maximum);
// Rolling-hills terrain height field — deterministic world-space ground truth
// shared by the render mesh, collision logic, and prop placement.
struct LakeInfo
{
    float x;
    float z;
    float radius;
    float depth;
    float padding;
};
int GetLakeCount();
const LakeInfo* GetLake(int index);
float LakeWaterLevel(int index);
float TerrainHeight(float x, float z);
float TerrainHeightSlope(float x, float z, Vector3* outNormal);
float ClampUnit(float value);
Vector3 SafeNormalize(Vector3 value, Vector3 fallback = {0.0f, 0.0f, -1.0f});
Vector3 RandomVector(float magnitude);
Vector3 LocalToWorld(const Aircraft& aircraft, Vector3 local);
void GetMissileLoadout(const AircraftSpec& spec, int& shortRange, int& longRange);
float GetRadarRange(const AircraftSpec& spec);
float GetRadarDetectionRange(float radarRange, const AircraftSpec& targetSpec);
bool HasEnergyShield(const AircraftSpec& spec);
float GetAircraftShieldMax(const AircraftSpec& spec);
void ResetAircraft(Aircraft& aircraft, Vector3 position, float yaw, bool player, int id, int faction, int specIndex = 0);
bool SegmentSphere(Vector3 start, Vector3 end, Vector3 center, float radius, float& hitT);
const TankSpec& GetTankSpec(int index);
int TankUnlockBit(int specIndex);
int GetTankNationBase(Nation nation);
int GetTankNationCount(Nation nation);
int GetTankUnlockCost(const TankSpec& spec);
Vector3 TankHullForward(float yaw);
void ResetTank(Tank& tank, Vector3 position, float yaw, bool player, int id, int faction, int specIndex);
void TankWorldToHull(const Tank& tank, Vector3 world, float& outX, float& outZ);
void GetShellStats(const TankGunSpec& gun, TankShellType type, float& pen, float& damage, float& velocity);
const char* GetShellTypeName(TankShellType type);
float PenetrationAtRange(float penetration, float hitDistance);
Color GetTankNationColor(Nation nation);
void GetTankCamo(Nation nation, Color& base, Color& disruptive);
int GetAircraftUnlockCost(const AircraftSpec& spec);
bool IsAircraftUnlocked(int specIndex, unsigned long long unlockedMask);
bool IsTankUnlocked(int specIndex, unsigned long long tankMask);
void LoadProgress(int& thunderMetal, unsigned long long& unlockedMask, unsigned long long& tankMask);
void SaveProgress(int thunderMetal, unsigned long long unlockedMask, unsigned long long tankMask);
Color GetNationInterfaceColor(Nation nation);
Basis GetBasis(const Aircraft& aircraft);
DamagePart* GetDamagePart(DamageState& damage, int part);
const DamagePart* GetDamagePart(const DamageState& damage, int part);
void CheckCriticalDamage(Aircraft& aircraft);
void DetachPart(Aircraft& aircraft, int part, EffectSystem& effects);
float eraSpeedScaleGround(const AircraftSpec& spec);
void UpdateAircraftFlight(Aircraft& aircraft, float dt);
void FireWeapon(Aircraft& aircraft, std::vector<Bullet>& bullets, EffectSystem& effects, bool audible, Sound gunSound);
bool TestAircraftHit(const Aircraft& aircraft, Vector3 start, Vector3 end, int& hitPart, float& bestT);
void ApplyDamage(Aircraft& aircraft, int part, Vector3 hitPosition, EffectSystem& effects, float baseDamage, AircraftDamageSource source = AircraftDamageSource::Generic);
void ApplyRadialDamage(Vector3 center, float radius, float maxDamage, std::vector<Aircraft>& aircraft, int ownerFaction, EffectSystem& effects, AircraftDamageSource source = AircraftDamageSource::Generic, const Aircraft* skipTarget = nullptr);
void UpdateDamageAndFire(Aircraft& aircraft, float dt);
void UpdateAircraftEffects(Aircraft& aircraft, EffectSystem& effects, float dt);
bool IsAircraftCriticallyDamaged(const Aircraft& aircraft);
void UpdateBullets(std::vector<Bullet>& bullets, std::vector<Aircraft>& aircraft, EffectSystem& effects, float dt, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount);
float GetLongMissileRange(const AircraftSpec& spec);
int FindMissileTarget(const Aircraft& shooter, const std::vector<Aircraft>& aircraft, bool longRange);
const Aircraft* FindAircraftById(const std::vector<Aircraft>& aircraft, int id);
void TryFireMissile(Aircraft& shooter, const std::vector<Aircraft>& aircraft, std::vector<Missile>& missiles, EffectSystem& effects);
void ExplodeMissile(Missile& missile, std::vector<Aircraft>& aircraft, EffectSystem& effects, Sound explosionSound, float& hitMarkerTimer, float& playerHitTimer, Aircraft* directTarget, int hitPart, int& playerHitCount);
void FireFlares(Aircraft& aircraft, std::vector<Flare>& flares, EffectSystem& effects, std::vector<Missile>* missiles = nullptr);
void UpdateFlares(std::vector<Flare>& flares, EffectSystem& effects, float dt);
void UpdateMissiles(std::vector<Missile>& missiles, std::vector<Aircraft>& aircraft, std::vector<Flare>& flares, EffectSystem& effects, float dt, Sound explosionSound, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount);
float DamageAirfieldsAt(Vector3 point, float blastRadius, float maxDamage);
void DropBomb(Aircraft& aircraft, std::vector<Ordnance>& ordnance);
void FireRocket(Aircraft& aircraft, std::vector<Ordnance>& ordnance);
void UpdateOrdnance(std::vector<Ordnance>& ordnance, std::vector<Aircraft>& aircraft, EffectSystem& effects, float dt, Sound explosionSound, float& hitMarkerTimer, int& playerHitCount);
void HandleAircraftCollisions(std::vector<Aircraft>& aircraft, EffectSystem& effects, Sound explosionSound, float dt);
const Aircraft* PickAITarget(Aircraft& bot, std::vector<Aircraft>& aircraft, float dt);
void UpdateEnemyAI(Aircraft& enemy, const Aircraft* target, float dt);
void CrashAircraft(Aircraft& aircraft, EffectSystem& effects, Sound explosionSound);
void HandleGroundCollision(Aircraft& aircraft, EffectSystem& effects, Sound explosionSound);
AircraftPaint GetAircraftPaint(Nation nation);
Image LoadTerrainImage(const char* relativePath);
TerrainVisuals CreateTerrainVisuals();
Image CreateLogoImage();
float RenderMusicSample(long long sampleIndex);
Camera3D MakeCockpitCamera(const Aircraft& player, float shake);
Camera3D MakeChaseCamera(const Aircraft& player);
int PickOpponentSpec(int playerSpecIndex, int slot);
void ResetScenario(std::vector<Aircraft>& aircraft, int playerSpecIndex, bool groundStart = false);
Aircraft* FindNetworkAircraft(std::vector<Aircraft>& aircraft, uint8_t netId);
void FillStatePacket(LanStatePacket& packet, const Aircraft& aircraft, uint8_t netId);
void ApplyStatePacket(Aircraft& aircraft, const LanStatePacket& packet);
std::string GetSaveFilePath();
const char* GetNationSubtitle(int nation);
int ResolveEnemyNation(Nation playerNation);
int PickEnemySpec(int playerSpecIndex, Nation playerNation, int noise);
Rectangle GetStartButtonRect(int screenWidth, int screenHeight);
Rectangle GetResearchButtonRect(int screenWidth, int screenHeight);
Rectangle GetTechBackButtonRect();
Rectangle GetHqButtonRect(int screenWidth, int screenHeight);
Rectangle GetRetryButtonRect(int screenWidth, int screenHeight);
void DrawDoubleTriangle3D(Vector3 a, Vector3 b, Vector3 c, Color color);
void DrawQuad3D(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color);
void DrawWingPanel(float side, float innerX, float outerX, float innerLeadingZ, float innerTrailingZ, float outerLeadingZ, float outerTrailingZ, float thickness, Color color, float dihedral);
void DrawMainWingHalf(float side, WingPlanform planform, Color color, float dihedral, float integrity = 100.0f, bool forwardSwept = false);
void DrawTailplaneHalf(float side, WingPlanform planform, Color color, float dihedral);
void DrawVerticalTail(bool elliptical, Color color);
void DrawNationWingMarking(Nation nation, float side);
void DrawAircraft(const Aircraft& aircraft);
Texture2D LoadTerrainTexture(const char* relativePath);
Model CreateTexturedPlane(float width, float length, float repeatX, float repeatZ, Texture2D texture);
Model CreateTerrainHeightfield(float originX, float originZ, float tileSize, int segments,
                               float uvWorldScale, Texture2D texture);
Texture2D CreateFieldTexture(Image sourceImage, Color tint, int seed);
Model CreateTexturedFieldModel(float width, float length, Texture2D texture, int seed);
void UnloadTerrainVisuals(TerrainVisuals& terrain);
void DrawTerrain(const std::vector<Tree>& trees, const TerrainVisuals& terrain, bool includeBuildings = true);
void InitSunShadows();
bool SunShadowsReady();
void SunShadowsBegin(Vector3 cameraPosition, Vector3 sunDirection);
void SunShadowsEnd();
void SunShadowsApply(Shader worldShader);
void SunShadowsBindDepthTexture();
void SunShadowsClearActive(Shader worldShader);
Shader SunShadowDepthShader();
void SetTerrainDepthShaderOverride(TerrainVisuals& terrain, Shader shader);
void DrawTerrainCasterGeometry(const TerrainVisuals& terrain);
void DrawSkyDome(Vector3 cameraPosition, Vector3 sunDirection);
void DrawAirfieldDamage(const Airfield& field, float time);
void DrawClouds(const std::vector<Cloud>& clouds, Camera3D camera, Texture2D particleTexture, Vector3 sunDirection);
void DrawBullets(const std::vector<Bullet>& bullets);
void DrawMissiles(const std::vector<Missile>& missiles);
void DrawEffects(const EffectSystem& effects, Camera3D camera, Texture2D particleTexture);
Texture2D CreateParticleTexture();
void DrawDamageBar(const char* label, float integrity, int x, int y, Color overrideColor = BLANK);
void DrawCockpitOverlay(int screenWidth, int screenHeight, const Aircraft& player, Vector2 mousePosition);
void DrawTargetMarkers(Camera3D camera, const std::vector<Aircraft>& aircraft, int screenWidth, int screenHeight);
void DrawCombatTexts(Camera3D camera, int screenWidth, int screenHeight);
// Post-processing pipeline: bloom, highlight compression, grading, FXAA.
void InitPostPipeline();
bool PostPipelineReady();
void PostSceneBegin();
void PostSceneEnd();
void PostPresentScreen(int screenWidth, int screenHeight);
// Dynamic point lighting: scan live state for explosions/fires/muzzle flashes
// and upload the brightest sources to the world shader's light arrays.
void CollectSceneLights(const EffectSystem& effects, const std::vector<Aircraft>& aircraft,
                        const std::vector<Tank>* tanks, float time);
void ApplySceneLights(Shader shader);
void DrawRadarScope(int screenWidth, int screenHeight, const Aircraft& player, const std::vector<Aircraft>& aircraft);
void DrawHelpText(int screenHeight, bool cockpitView);
int DrawOwnerBadge(int x, int y, int fontSize);
void DrawOrdnance(const std::vector<Ordnance>& ordnance);
void DrawAirfieldMarkers(Camera3D camera, const std::vector<Airfield>& airfields, int playerFaction, int screenWidth, int screenHeight);
void DrawTankObstacles(const std::vector<TankObstacle>& obstacles, const TerrainVisuals& terrain);
void DrawMovingTracks(const Tank& tank, float width, float length);
void DrawVignette(int screenWidth, int screenHeight, float strength);
void DrawBlobShadow(Vector3 position, float width, float length, float yaw, float alphaScale);
void DrawTankVehicle(const Tank& tank);
void DrawTankShells(const std::vector<TankShell>& shells);
void DrawMenuStatBar(const char* label, float value, int x, int y, int width, float minimum = 0.7f, float maximum = 1.4f);
float MusicMidiToFreq(int midi);
float MusicNoise(unsigned long long index);
Sound CreateGunSound();
Sound CreateCannonSound();
Sound CreateMachineGunSound();
Sound CreateLockWarningSound();
Sound CreateMissileWarningSound();
Sound CreateExplosionSound();
Sound CreateEngineSound();
TankArmorProfile EvaluateTankArmor(const Tank& target, Vector3 shellDirection, float hitHeight);
TankPenResult ResolveTankHit(Tank& target, Vector3 shellDirection, Vector3 hitPosition, float penetration, float damage, float hitDistance, EffectSystem& effects, bool& outKilled, TankShellType shellType, int shooterTier = -1);
void UpdateTankPhysics(Tank& tank, float dt);
void ApplyTankCommand(Tank& tank, const TankCommand& cmd, std::vector<TankShell>& shells, EffectSystem& effects, float dt, bool audible, Sound fireSound, Sound mgSound);
void UpdateTankBurning(Tank& tank, EffectSystem& effects, float dt);
bool TankPointInObstacle(const TankObstacle& obstacle, float x, float y, float z);
void ResolveTankObstacleCollision(Tank& tank, const std::vector<TankObstacle>& obstacles);
bool TankLineOfSightBlocked(const std::vector<TankObstacle>& obstacles, Vector3 from, Vector3 to, bool includeGroves = false);
bool TankCanSpot(const std::vector<TankObstacle>& obstacles, Vector3 observer, Vector3 target, float maxRange);
std::vector<TankObstacle> BuildTankVillage();
TankVisuals GetTankVisuals(int specIndex);
TankModelAsset& GetTankModelAsset(const char* name);
void DriveTank(Tank& tank, float throttleInput, float steerInput, float dt);
void FireTankMachineGun(Tank& tank, std::vector<TankShell>& shells, EffectSystem& effects, float dt);
void FireTankGun(Tank& tank, std::vector<TankShell>& shells, EffectSystem& effects, bool audible, Sound gunSound);
void UpdateTankShells(std::vector<TankShell>& shells, std::vector<Tank>& tanks, EffectSystem& effects, float dt, Sound explosionSound, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount, int& score, int& playerScore, int& thunderMetal, int& sortieMetal, float& ricochetTimer);
void UpdateTankAI(Tank& tank, std::vector<Tank>& tanks, std::vector<TankShell>& shells, EffectSystem& effects, float dt, Sound gunSound);
void ResetTankScenario(std::vector<Tank>& tanks, int playerSpecIndex, Nation playerNation);
bool LanOpenSocket(LanSession& lan, bool host);
void LanClose(LanSession& lan);
void LanSendPacket(LanSession& lan, const void* packet, size_t size, const sockaddr_in& target);
void LanBroadcastToClients(LanSession& lan, const void* packet, size_t size);
void LanFillJoinIdentity(LanJoinPacket& join);
bool LanPeerIsOwner(const LanPeer& peer);
sockaddr_in LanMakeAddress(const std::string& ip, int port);
void LanReportHit(LanSession& lan, const Aircraft& victim, int part, float damage, Vector3 hitPosition, AircraftDamageSource source = AircraftDamageSource::Generic);
Rectangle GetLanHostButtonRect(int screenWidth, int screenHeight);
Rectangle GetLanJoinButtonRect(int screenWidth, int screenHeight);
Rectangle GetLanStartButtonRect(int screenWidth, int screenHeight);
Rectangle GetLanAiToggleRect(int screenWidth, int screenHeight);
void SetupLanBattle(std::vector<Aircraft>& aircraft, LanSession& lan, int playerSpecIndex);
float GetTechTreeTop(int screenHeight);
float GetTechTreeViewportBottom(int screenHeight);
float GetTechTreeWidth(int screenWidth);
Rectangle GetTechSidebarRect(int screenWidth, int screenHeight);
float GetTechNodeStep(int screenHeight);
float GetTechNodeHeight(int screenHeight);
float GetTechTreeMaxScroll(int screenWidth, int screenHeight);
Rectangle GetNationCardRect(int nation, int screenWidth, int screenHeight);
int GetTankNodeLane(int row);
Rectangle GetTankRowRect(int row, int screenWidth, int screenHeight, float scroll);
float GetTankTreeMaxScroll(int screenWidth, int screenHeight);
Rectangle GetClassTabRect(int tab, int screenWidth);
void DrawTankSelectMenu(int screenWidth, int screenHeight, Nation nation, int selectedRow, int thunderMetal, unsigned long long tankMask, float scroll, bool previewMode);
void DrawTankLobby(int screenWidth, int screenHeight, int playerSpecIndex, Nation playerNation, int thunderMetal);
// Hangar / tech-tree shared glass UI helpers.
void DrawGlassPanel(Rectangle rect, float roundness, Color border);
void DrawThunderMetalIcon(float x, float y, float size);
void DrawRedDiamondIcon(float x, float y, float size);
float GetAircraftBattleRating(int specIndex);
float GetTankBattleRating(int specIndex);
Color GetBattleRatingColor(float br);
Rectangle GetPreviewToggleRect(int screenWidth);
Rectangle GetTechNationTabRect(int nation, int screenWidth);
Rectangle GetTechTypeTabRect(int tab, int screenWidth);
Rectangle GetTankPremiumRect(int premiumIndex, int screenWidth, int screenHeight, float scroll);
Rectangle GetTankMultiplayerButtonRect(int screenWidth, int screenHeight);
Rectangle GetUpgradeButtonRect(int screenWidth, int screenHeight, int line);
Rectangle GetFighterUpgradeButtonRect(int screenWidth, int screenHeight, int line);
Rectangle GetOrdnanceButtonRect(int screenWidth, int screenHeight, int line);
void DrawNationSelectMenu(int screenWidth, int screenHeight, int selectedNation, int thunderMetal, Texture2D logoTexture, const std::string& callsign, bool armourMode);
int GetTechNodeLane(int row);
Rectangle GetTechNodeRect(int specIndex, int screenWidth, int screenHeight, float scroll);
Rectangle GetTankNodeRect(int specIndex, int screenWidth, int screenHeight, float scroll);
float GetPremiumStripWidth(int screenWidth);
Rectangle GetLanTreeButtonRect(int screenWidth, int screenHeight);
Rectangle GetCustomNodeRect(int customIndex, int screenWidth, int screenHeight, float scroll);
void DrawTechTreeMenu(int screenWidth, int screenHeight, int selectedSpecIndex, int thunderMetal, unsigned long long unlockedMask, float treeScroll, int menuNation, bool previewMode);
void DrawLanLobby(int screenWidth, int screenHeight, const LanSession& lan, int selectedSpecIndex, bool choosingRole);
void DrawTankDebriefMenu(int screenWidth, int screenHeight, const Tank& playerTank, int sortieKills, int sortieMetal, int thunderMetal, bool multiplayer);
void DrawDebriefMenu(int screenWidth, int screenHeight, const Aircraft& player, int sortieKills, int sortieMetal, int thunderMetal, bool multiplayer);

// ---- Type and constant definitions ----

constexpr float kGravity = 9.81f;

constexpr float kBulletSpeed = 650.0f;

constexpr float kWorldSize = 50000.0f;
constexpr float kBattlefieldForceFieldMargin = 1800.0f;

constexpr unsigned char kSmokeAlpha = 82;


enum class ShellType { HE, AP };


constexpr float kHEExplosionRadius = 3.5f;


enum class Nation
{
    Britain = 0,
    UnitedStates = 1,
    SovietUnion = 2,
    Axis = 3
};


enum class WingPlanform
{
    Elliptical,
    Angular,
    Broad,
    Short,
    Swept,
    Delta
};


enum class PropulsionType
{
    Piston,
    Jet
};


struct ArmamentSpec
{
    int machineGunCount;
    float machineGunDamage;
    float machineGunRpm;
    float machineGunSpeed;
    bool machineGunsNoseMounted;
    int cannonCount;
    float cannonDamage;
    float cannonRpm;
    float cannonSpeed;
    bool cannonsNoseMounted;
    const char* description;
    int missileCount = 0;
    float missileSpeed = 0.0f;
    float missileTurnRate = 0.0f;
    float missileRange = 0.0f;
    float missileDamage = 0.0f;
};


// Distinctive airframe traits so different aircraft are visually recognizable:
// a Gladiator really is a biplane, a P-38 really has twin booms, a Me 262
// really carries its engines under the wings, and so on.
struct AirframeFeatures
{
    bool biplane = false;
    bool twinBoom = false;
    bool wingEngines = false;
    bool twinTail = false;
    bool noseIntake = false;
    bool tailplaneAnhedral = false;
};


struct AircraftSpec
{
    const char* name;
    Nation nation;
    int tier;
    const char* role;
    int year;
    bool fictional;
    float speedFactor;
    float agilityFactor;
    float toughnessFactor;
    float firepowerFactor;
    WingPlanform planform;
    PropulsionType propulsion;
    ArmamentSpec armament;
    AirframeFeatures airframe = {};
};


// Contiguous entries per nation, ending at the 2040 row. Britain, the USA, and
// the USSR follow real service aircraft into the 2020s; the 2040 concepts and
// everything past the Me 262 in the Axis tree are fictional and marked as such.
constexpr AircraftSpec kAircraftSpecs[] = {
    // Britain.
    {"Gloster Gladiator", Nation::Britain, 1, "Biplane fighter", 1937, false, 0.82f, 1.16f, 0.82f, 0.62f, WingPlanform::Short, PropulsionType::Piston,
        {4, 3.2f, 1100.0f, 760.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x .303 Browning"}, {1,0,0,0,0,0}},
    {"Hurricane Mk II", Nation::Britain, 2, "Sturdy fighter", 1941, false, 0.94f, 0.98f, 1.08f, 0.86f, WingPlanform::Angular, PropulsionType::Piston,
        {8, 3.4f, 1150.0f, 760.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "8x .303 Browning"}},
    {"Spitfire Mk IX", Nation::Britain, 3, "High fighter", 1942, false, 1.08f, 1.14f, 0.96f, 1.03f, WingPlanform::Elliptical, PropulsionType::Piston,
        {4, 3.4f, 1150.0f, 760.0f, false, 2, 27.0f, 650.0f, 840.0f, false, "2x 20mm Hispano + 4x .303"}},
    {"Tempest Mk V", Nation::Britain, 4, "Fast interceptor", 1944, false, 1.17f, 0.94f, 1.08f, 1.22f, WingPlanform::Angular, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 27.0f, 600.0f, 840.0f, false, "4x 20mm Hispano"}},
    {"Meteor F.3", Nation::Britain, 5, "First jet fighter", 1944, false, 1.42f, 0.93f, 0.98f, 1.22f, WingPlanform::Angular, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 27.0f, 600.0f, 840.0f, true, "4x 20mm Hispano"}, {0,0,1,0,0,0}},
    {"Vampire FB.5", Nation::Britain, 6, "Early jet fighter", 1946, false, 1.38f, 0.96f, 0.92f, 1.2f, WingPlanform::Short, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 27.0f, 600.0f, 840.0f, true, "4x 20mm Hispano"}, {0,1,0,0,0,0}},
    {"Hunter F.6", Nation::Britain, 7, "Transonic fighter", 1954, false, 1.62f, 1.0f, 0.98f, 1.45f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 38.0f, 1200.0f, 790.0f, true, "4x 30mm ADEN"}},
    {"Lightning F.6", Nation::Britain, 8, "Supersonic interceptor", 1965, false, 2.2f, 0.94f, 1.0f, 1.55f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 2, 38.0f, 1100.0f, 790.0f, true, "2x 30mm ADEN + Firestreak/Red Top", 2, 430.0f, 1.7f, 3200.0f, 90.0f}, {0,0,0,0,1,0}},
    {"Phantom FG.1", Nation::Britain, 9, "Fleet interceptor", 1969, false, 2.2f, 0.86f, 1.1f, 1.7f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 24.0f, 6000.0f, 1030.0f, true, "SUU-23 gun pod + Sky Flash/AIM-9", 6, 450.0f, 1.9f, 4200.0f, 88.0f}, {0,0,0,0,0,1}},
    {"Tornado F.3", Nation::Britain, 10, "1980s interceptor", 1985, false, 2.35f, 0.9f, 1.08f, 1.75f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 32.0f, 1700.0f, 1025.0f, true, "1x 27mm Mauser + Sky Flash/AIM-9", 6, 470.0f, 2.0f, 4600.0f, 90.0f}},
    {"Typhoon F.2", Nation::Britain, 11, "2000s delta-canard fighter", 2003, false, 2.6f, 1.08f, 1.08f, 1.9f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 1900.0f, 1035.0f, true, "1x 27mm Mauser + advanced AAMs", 8, 510.0f, 2.6f, 6200.0f, 95.0f}, {0,0,0,0,0,0}},
    {"F-35B Bolt", Nation::Britain, 12, "2010s stealth strike fighter", 2018, false, 2.5f, 1.02f, 1.12f, 2.0f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 30.0f, 2100.0f, 1030.0f, true, "1x 25mm cannon + internal AAMs", 8, 520.0f, 2.7f, 6800.0f, 100.0f}, {0,0,0,0,0,0}},
    {"Tempest F.1", Nation::Britain, 13, "2020s sixth-generation concept", 2026, false, 2.85f, 1.12f, 1.15f, 2.1f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 32.0f, 2200.0f, 1040.0f, true, "1x cannon + hypersonic AAMs", 10, 540.0f, 2.9f, 7600.0f, 105.0f}, {0,0,0,1,0,0}},
    {"Tempest F.2", Nation::Britain, 14, "2030s sixth-generation fighter", 2031, false, 2.92f, 1.13f, 1.16f, 2.15f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 32.0f, 2250.0f, 1042.0f, true, "1x cannon + hypersonic AAMs", 11, 545.0f, 2.95f, 7900.0f, 108.0f}, {0,0,0,1,0,0}},
    {"Tempest F.2A", Nation::Britain, 15, "2030s strike fighter variant", 2033, true, 2.95f, 1.11f, 1.19f, 2.20f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2280.0f, 1044.0f, true, "1x cannon + hypersonic AAMs", 11, 550.0f, 3.00f, 8100.0f, 110.0f}, {0,0,0,1,0,0}},
    {"Tempest F.3", Nation::Britain, 16, "2030s interceptor variant", 2036, true, 3.00f, 1.16f, 1.15f, 2.22f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2320.0f, 1046.0f, true, "1x cannon + hypersonic AAMs", 12, 555.0f, 3.05f, 8400.0f, 112.0f}, {0,0,0,1,0,0}},
    {"GCAP-X Tempest", Nation::Britain, 17, "2030s air dominance prototype", 2038, true, 3.03f, 1.17f, 1.17f, 2.28f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2360.0f, 1048.0f, true, "1x cannon + hypersonic AAMs", 12, 558.0f, 3.08f, 8600.0f, 114.0f}, {0,0,0,1,0,0}},
    {"Estriple-1", Nation::Britain, 18, "2040s air dominance concept", 2040, true, 3.05f, 1.16f, 1.18f, 2.25f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2400.0f, 1050.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 560.0f, 3.1f, 8800.0f, 115.0f}, {0,0,0,1,0,0}},
    {"Estriple-1A", Nation::Britain, 19, "2040s stealth interceptor variant", 2042, true, 3.12f, 1.18f, 1.2f, 2.32f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2500.0f, 1055.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 575.0f, 3.2f, 9200.0f, 120.0f}, {0,0,0,1,0,0}},
    {"Estriple-2 Sovereign", Nation::Britain, 20, "2040s air dominance variant", 2045, true, 3.22f, 1.22f, 1.24f, 2.42f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 35.0f, 2600.0f, 1060.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 14, 590.0f, 3.35f, 9800.0f, 125.0f}, {0,0,0,1,0,0}},
    // United States.
    {"P-40C Warhawk", Nation::UnitedStates, 1, "Tough fighter", 1941, false, 0.96f, 0.92f, 1.12f, 0.9f, WingPlanform::Angular, PropulsionType::Piston,
        {4, 5.4f, 850.0f, 820.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "2x .50 nose + 2x .30 wing"}},
    {"P-38F Lightning", Nation::UnitedStates, 2, "Twin-engine fighter", 1942, false, 1.08f, 0.95f, 1.08f, 1.05f, WingPlanform::Angular, PropulsionType::Piston,
        {4, 7.2f, 800.0f, 820.0f, true, 1, 24.0f, 650.0f, 850.0f, true, "1x 20mm AN-M2 + 4x .50"}, {0,1,0,0,0,0}},
    {"P-47D Thunderbolt", Nation::UnitedStates, 3, "Heavy interceptor", 1943, false, 1.1f, 0.84f, 1.32f, 1.22f, WingPlanform::Broad, PropulsionType::Piston,
        {8, 7.2f, 800.0f, 820.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "8x .50 AN/M2"}},
    {"P-51D Mustang", Nation::UnitedStates, 4, "Escort fighter", 1944, false, 1.16f, 1.03f, 0.98f, 1.05f, WingPlanform::Angular, PropulsionType::Piston,
        {6, 7.2f, 800.0f, 820.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "6x .50 AN/M2"}},
    {"P-80C Shooting Star", Nation::UnitedStates, 5, "First jet fighter", 1945, false, 1.45f, 0.94f, 0.98f, 1.0f, WingPlanform::Angular, PropulsionType::Jet,
        {6, 7.2f, 800.0f, 820.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "6x .50 AN/M2"}},
    {"F-86F Sabre", Nation::UnitedStates, 6, "Korean War fighter", 1952, false, 1.58f, 1.06f, 0.96f, 1.0f, WingPlanform::Swept, PropulsionType::Jet,
        {6, 7.2f, 800.0f, 820.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "6x .50 AN/M2"}, {0,0,0,0,1,0}},
    {"F-100D Super Sabre", Nation::UnitedStates, 7, "Supersonic fighter", 1956, false, 1.85f, 0.93f, 1.02f, 1.3f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 24.0f, 1500.0f, 1000.0f, true, "4x 20mm M39"}, {0,0,0,0,1,0}},
    {"F-4E Phantom II", Nation::UnitedStates, 8, "Missile interceptor", 1967, false, 2.2f, 0.88f, 1.12f, 1.7f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 24.0f, 6000.0f, 1030.0f, true, "1x 20mm M61 + Sparrow/Sidewinder", 6, 450.0f, 1.9f, 4200.0f, 88.0f}, {0,0,0,0,0,1}},
    {"F-14A Tomcat", Nation::UnitedStates, 9, "Fleet interceptor", 1974, false, 2.3f, 0.95f, 1.1f, 1.75f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 24.0f, 6000.0f, 1030.0f, true, "1x 20mm M61 + Phoenix/Sparrow/Sidewinder", 6, 480.0f, 1.8f, 5000.0f, 92.0f}, {0,0,0,1,0,0}},
    {"F-16C Fighting Falcon", Nation::UnitedStates, 10, "1980s multirole fighter", 1984, false, 2.25f, 1.12f, 0.95f, 1.65f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 24.0f, 6000.0f, 1030.0f, true, "1x 20mm M61 + AIM-9L/M", 5, 460.0f, 2.2f, 3800.0f, 86.0f}, {0,0,0,0,1,0}},
    {"F-15E War Eagle", Nation::UnitedStates, 11, "1990s heavy strike fighter", 1989, false, 2.55f, 0.95f, 1.3f, 1.9f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2000.0f, 1035.0f, true, "1x 20mm M61A1 + advanced AAMs", 8, 505.0f, 2.5f, 6100.0f, 95.0f}, {0,0,0,1,0,0}},
    {"F-22B Raptor", Nation::UnitedStates, 12, "2000s air dominance stealth", 2005, false, 2.75f, 1.15f, 1.1f, 2.0f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2100.0f, 1040.0f, true, "1x 20mm M61A2 + internal AAMs", 8, 525.0f, 2.8f, 7000.0f, 100.0f}, {0,0,0,1,0,0}},
    {"F-35A Lightning", Nation::UnitedStates, 13, "2020s multirole stealth", 2024, false, 2.5f, 1.05f, 1.12f, 2.05f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 30.0f, 2200.0f, 1035.0f, true, "1x 25mm cannon + internal AAMs", 10, 535.0f, 2.85f, 7500.0f, 105.0f}, {0,0,0,1,0,0}},
    {"F-40A", Nation::UnitedStates, 14, "2030s NGAD air dominance fighter", 2031, false, 2.75f, 1.10f, 1.13f, 2.15f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 32.0f, 2250.0f, 1040.0f, true, "1x cannon + hypersonic AAMs", 11, 545.0f, 2.95f, 7900.0f, 108.0f}, {0,0,0,1,0,0}},
    {"F-40C", Nation::UnitedStates, 15, "2030s multirole stealth variant", 2034, true, 2.85f, 1.12f, 1.14f, 2.20f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2300.0f, 1044.0f, true, "1x cannon + hypersonic AAMs", 11, 550.0f, 3.00f, 8200.0f, 110.0f}, {0,0,0,1,0,0}},
    {"F-42E", Nation::UnitedStates, 16, "2030s long-range interceptor variant", 2036, true, 2.95f, 1.15f, 1.13f, 2.25f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 33.0f, 2340.0f, 1047.0f, true, "1x cannon + hypersonic AAMs", 12, 555.0f, 3.05f, 8500.0f, 112.0f}, {0,0,0,1,0,0}},
    {"XF-44 Ghost", Nation::UnitedStates, 17, "2030s stealth prototype", 2038, true, 3.05f, 1.18f, 1.12f, 2.28f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2380.0f, 1049.0f, true, "1x cannon + hypersonic AAMs", 12, 560.0f, 3.10f, 8800.0f, 114.0f}, {0,0,0,1,0,0}},
    {"F-46", Nation::UnitedStates, 18, "2040s air dominance fighter", 2040, true, 3.1f, 1.2f, 1.15f, 2.3f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2400.0f, 1050.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 565.0f, 3.15f, 9000.0f, 115.0f}, {0,0,0,1,0,0}},
    {"XF-47 Spectre", Nation::UnitedStates, 19, "2040s stealth fighter variant", 2042, true, 3.18f, 1.2f, 1.22f, 2.35f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2500.0f, 1055.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 580.0f, 3.25f, 9400.0f, 120.0f}, {0,0,0,1,0,0}},
    {"F-50A Phoenix", Nation::UnitedStates, 20, "2040s air dominance variant", 2045, true, 3.28f, 1.24f, 1.25f, 2.48f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 35.0f, 2650.0f, 1065.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 14, 600.0f, 3.4f, 10000.0f, 128.0f}, {0,0,0,1,0,0}},
    // Soviet Union.
    {"I-16 Type 24", Nation::SovietUnion, 1, "Light turnfighter", 1939, false, 0.86f, 1.18f, 0.84f, 0.72f, WingPlanform::Short, PropulsionType::Piston,
        {4, 3.8f, 1800.0f, 780.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x 7.62mm ShKAS"}},
    {"Yak-1B", Nation::SovietUnion, 2, "Frontline fighter", 1942, false, 0.98f, 1.08f, 0.9f, 0.88f, WingPlanform::Angular, PropulsionType::Piston,
        {1, 8.5f, 1000.0f, 800.0f, true, 1, 24.0f, 800.0f, 790.0f, true, "1x 20mm ShVAK + 1x 12.7mm UBS"}},
    {"La-5FN", Nation::SovietUnion, 3, "Low-alt fighter", 1943, false, 1.06f, 1.02f, 1.04f, 1.0f, WingPlanform::Broad, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 2, 24.0f, 800.0f, 790.0f, true, "2x 20mm ShVAK"}},
    {"La-7", Nation::SovietUnion, 4, "Late-war fighter", 1944, false, 1.1f, 1.05f, 1.0f, 1.05f, WingPlanform::Broad, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 2, 24.0f, 800.0f, 790.0f, true, "2x 20mm ShVAK"}},
    {"MiG-15", Nation::SovietUnion, 5, "First jet fighter", 1949, false, 1.5f, 1.0f, 0.95f, 1.45f, WingPlanform::Swept, PropulsionType::Jet,
        {2, 15.0f, 850.0f, 690.0f, true, 1, 55.0f, 400.0f, 690.0f, true, "1x 37mm N-37 + 2x 23mm NR-23"}, {0,0,0,0,1,0}},
    {"MiG-17F", Nation::SovietUnion, 6, "Transonic fighter", 1952, false, 1.55f, 1.05f, 0.95f, 1.45f, WingPlanform::Swept, PropulsionType::Jet,
        {2, 15.0f, 850.0f, 690.0f, true, 1, 55.0f, 400.0f, 690.0f, true, "1x 37mm N-37 + 2x 23mm NR-23"}, {0,0,0,0,1,0}},
    {"MiG-19S", Nation::SovietUnion, 7, "Supersonic fighter", 1955, false, 1.85f, 0.95f, 1.0f, 1.5f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 3, 40.0f, 900.0f, 780.0f, true, "3x 30mm NR-30"}, {0,0,0,0,1,0}},
    {"MiG-21bis", Nation::SovietUnion, 8, "Delta interceptor", 1972, false, 2.1f, 1.0f, 0.92f, 1.55f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 26.0f, 3000.0f, 850.0f, true, "1x 23mm GSh-23 + R-3/R-13/R-60", 4, 440.0f, 1.8f, 3600.0f, 88.0f}, {0,0,0,0,1,0}},
    {"MiG-23MLD", Nation::SovietUnion, 9, "Swing-wing interceptor", 1976, false, 2.25f, 0.9f, 1.05f, 1.7f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 26.0f, 3000.0f, 850.0f, true, "1x 23mm GSh-23L + R-24/R-60", 5, 460.0f, 1.9f, 4300.0f, 90.0f}},
    {"MiG-29 9-12", Nation::SovietUnion, 10, "1980s air-superiority fighter", 1983, false, 2.25f, 1.12f, 1.0f, 1.75f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 38.0f, 1500.0f, 860.0f, true, "1x 30mm GSh-30-1 + R-27/R-73", 6, 470.0f, 2.1f, 4700.0f, 92.0f}, {0,0,0,1,0,0}},
    {"MiG-31BM Foxhound", Nation::SovietUnion, 11, "1990s high-speed interceptor", 1991, false, 2.9f, 0.82f, 1.35f, 1.9f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 1900.0f, 1045.0f, true, "1x 23mm GSh-6-23 + long-range AAMs", 8, 515.0f, 2.4f, 6500.0f, 100.0f}, {0,0,0,1,0,0}},
    {"Su-35S Super Flanker", Nation::SovietUnion, 12, "2010s super-maneuverable fighter", 2014, false, 2.6f, 1.18f, 1.15f, 2.0f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2100.0f, 1045.0f, true, "1x 30mm GSh-30-1 + advanced AAMs", 10, 525.0f, 2.75f, 7000.0f, 100.0f}, {0,0,0,1,0,0}},
    {"Su-57A Felon", Nation::SovietUnion, 13, "2020s stealth fighter", 2025, false, 2.8f, 1.12f, 1.1f, 2.1f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2200.0f, 1050.0f, true, "1x 30mm cannon + internal AAMs", 10, 535.0f, 2.85f, 7500.0f, 105.0f}, {0,0,0,1,0,0}},
    {"Su-67", Nation::SovietUnion, 14, "2030s stealth superfighter", 2031, false, 2.90f, 1.12f, 1.13f, 2.15f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 2250.0f, 1052.0f, true, "1x 30mm cannon + hypersonic AAMs", 11, 545.0f, 2.90f, 7900.0f, 108.0f}, {0,0,0,1,0,0}},
    {"Su-67M", Nation::SovietUnion, 15, "2030s strike fighter variant", 2034, true, 2.98f, 1.11f, 1.16f, 2.20f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 35.0f, 2300.0f, 1054.0f, true, "1x 30mm cannon + hypersonic AAMs", 11, 550.0f, 2.95f, 8200.0f, 110.0f}, {0,0,0,1,0,0}},
    {"Su-71", Nation::SovietUnion, 16, "2030s super-interceptor variant", 2036, true, 3.08f, 1.13f, 1.15f, 2.24f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 35.0f, 2340.0f, 1056.0f, true, "1x 30mm cannon + hypersonic AAMs", 12, 555.0f, 3.00f, 8600.0f, 112.0f}, {0,0,0,1,0,0}},
    {"Su-109E", Nation::SovietUnion, 17, "2030s interceptor prototype", 2038, true, 3.15f, 1.10f, 1.18f, 2.28f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 36.0f, 2380.0f, 1058.0f, true, "1x 30mm cannon + hypersonic AAMs", 12, 560.0f, 3.05f, 8900.0f, 114.0f}, {0,0,0,1,0,0}},
    {"Su-109", Nation::SovietUnion, 18, "2040s super-interceptor", 2040, true, 3.2f, 1.1f, 1.2f, 2.25f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 36.0f, 2400.0f, 1055.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 12, 560.0f, 3.0f, 9200.0f, 115.0f}, {0,0,0,1,0,0}},
    {"Su-75 Checkmate-X", Nation::SovietUnion, 19, "2040s stealth fighter variant", 2042, true, 3.12f, 1.19f, 1.21f, 2.32f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 36.0f, 2500.0f, 1060.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 575.0f, 3.15f, 9400.0f, 120.0f}, {0,0,0,1,0,0}},
    {"Su-109M2", Nation::SovietUnion, 20, "2040s super-interceptor variant", 2045, true, 3.24f, 1.23f, 1.25f, 2.45f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 37.0f, 2600.0f, 1065.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 14, 595.0f, 3.3f, 9900.0f, 126.0f}, {0,0,0,1,0,0}},
    // Axis.
    {"Bf 109 E-4", Nation::Axis, 1, "Energy fighter", 1939, false, 1.0f, 1.02f, 0.92f, 0.92f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 4.8f, 1200.0f, 760.0f, true, 2, 24.0f, 540.0f, 600.0f, false, "2x 20mm MG FF + 2x MG 17"}},
    {"A6M3 Zero", Nation::Axis, 2, "Light turnfighter", 1942, false, 0.96f, 1.23f, 0.76f, 0.9f, WingPlanform::Elliptical, PropulsionType::Piston,
        {2, 4.8f, 900.0f, 750.0f, true, 2, 22.0f, 500.0f, 600.0f, false, "2x 20mm Type 99 + 2x 7.7mm"}},
    {"Fw 190 A-8", Nation::Axis, 3, "Heavy interceptor", 1944, false, 1.12f, 0.92f, 1.12f, 1.28f, WingPlanform::Broad, PropulsionType::Piston,
        {2, 8.5f, 900.0f, 710.0f, true, 4, 28.0f, 750.0f, 720.0f, false, "4x 20mm MG 151 + 2x MG 131"}},
    {"Me 262 A-1a", Nation::Axis, 4, "First jet fighter", 1944, false, 1.55f, 0.85f, 0.95f, 1.5f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 40.0f, 650.0f, 540.0f, true, "4x 30mm MK 108"}, {0,0,1,0,0,0}},
    {"Ta 283 Eule", Nation::Axis, 5, "Alt-history jet fighter", 1946, true, 1.58f, 0.95f, 0.92f, 1.42f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 2, 38.0f, 900.0f, 760.0f, true, "[ALT] 2x 30mm MK 213 + 2x MG 151", 0, 0.0f, 0.0f, 0.0f, 0.0f}, {0,0,0,0,1,0}},
    {"Fw 900A Sturmvogel", Nation::Axis, 6, "Alt-history swept fighter", 1952, true, 1.75f, 0.98f, 0.98f, 1.5f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 40.0f, 1000.0f, 820.0f, true, "[ALT] 4x 30mm MK 213"}, {0,0,1,0,0,0}},
    {"Fw 900B Nachtjäger", Nation::Axis, 7, "Alt-history all-weather fighter", 1958, true, 1.95f, 0.95f, 1.0f, 1.58f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 2, 40.0f, 1100.0f, 840.0f, true, "[ALT] 2x 30mm MK 213 + early AAMs", 2, 420.0f, 1.5f, 2800.0f, 88.0f}, {0,0,0,1,0,0}},
    {"Me 462 Drache", Nation::Axis, 8, "Alt-history missile interceptor", 1968, true, 2.15f, 0.92f, 1.05f, 1.65f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 1800.0f, 900.0f, true, "[ALT] 1x 30mm cannon + AAMs", 4, 450.0f, 1.8f, 3900.0f, 90.0f}, {0,1,0,0,0,0}},
    {"Fw 900D Donner", Nation::Axis, 9, "Alt-history air-superiority fighter", 1978, true, 2.25f, 1.02f, 1.0f, 1.7f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 34.0f, 1800.0f, 950.0f, true, "[ALT] 1x 30mm cannon + radar/IR AAMs", 6, 470.0f, 2.0f, 4500.0f, 92.0f}, {0,0,0,0,1,1}},
    {"Fw 900X Adler", Nation::Axis, 10, "Alt-history 1980s superfighter", 1986, true, 2.4f, 1.1f, 1.05f, 1.85f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 38.0f, 2000.0f, 980.0f, true, "[ALT] 1x 30mm cannon + advanced AAMs", 8, 490.0f, 2.3f, 5200.0f, 95.0f}, {0,0,0,1,1,0}},
    {"Fw 900E Blitzadler", Nation::Axis, 11, "[ALT] 1990s strike fighter", 1994, true, 2.6f, 1.0f, 1.15f, 1.9f, WingPlanform::Swept, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 36.0f, 2000.0f, 1040.0f, true, "[ALT] 1x 27mm cannon + advanced AAMs", 8, 510.0f, 2.5f, 6300.0f, 95.0f}, {0,0,0,1,1,0}},
    {"Me 562 Nachtfalke", Nation::Axis, 12, "[ALT] 2000s stealth hunter", 2008, true, 2.75f, 1.08f, 1.1f, 2.0f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 38.0f, 2150.0f, 1045.0f, true, "[ALT] 1x 30mm cannon + internal AAMs", 8, 525.0f, 2.75f, 7100.0f, 100.0f}, {0,0,0,1,1,0}},
    {"Fw 1000 Wotan", Nation::Axis, 13, "[ALT] 2020s air dominance fighter", 2026, true, 2.9f, 1.14f, 1.12f, 2.15f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 40.0f, 2300.0f, 1050.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 10, 540.0f, 2.9f, 7800.0f, 110.0f}, {0,0,0,1,1,0}},
    {"Fw 1100 Adler", Nation::Axis, 14, "[ALT] 2030s air dominance fighter", 2031, true, 2.95f, 1.15f, 1.13f, 2.18f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 40.0f, 2320.0f, 1052.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 11, 548.0f, 2.95f, 8000.0f, 110.0f}, {0,0,0,1,1,0}},
    {"Fw 1100A Adler", Nation::Axis, 15, "[ALT] 2030s strike fighter variant", 2034, true, 3.00f, 1.16f, 1.14f, 2.22f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 41.0f, 2360.0f, 1054.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 11, 552.0f, 3.00f, 8300.0f, 112.0f}, {0,0,0,1,1,0}},
    {"Ta 900 Kranich", Nation::Axis, 16, "[ALT] 2030s high-speed interceptor variant", 2036, true, 3.05f, 1.18f, 1.13f, 2.26f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 41.0f, 2400.0f, 1056.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 12, 556.0f, 3.05f, 8600.0f, 113.0f}, {0,0,0,1,1,0}},
    {"FT-0 Versuchstiger", Nation::Axis, 17, "[ALT] 2030s air dominance prototype", 2038, true, 3.10f, 1.20f, 1.14f, 2.29f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 42.0f, 2430.0f, 1058.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 12, 560.0f, 3.10f, 8800.0f, 115.0f}, {0,0,0,1,1,0}},
    {"FT1 Flying Tiger", Nation::Axis, 18, "[ALT] 2040s air dominance fighter", 2040, true, 3.15f, 1.22f, 1.15f, 2.3f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 38.0f, 2450.0f, 1050.0f, true, "[ALT] 1x 30mm cannon + hypersonic AAMs", 12, 565.0f, 3.2f, 9000.0f, 118.0f}, {0,0,0,1,1,0}},
    {"FT1A Flying Tiger", Nation::Axis, 19, "[ALT] 2040s stealth fighter variant", 2042, true, 3.15f, 1.21f, 1.2f, 2.36f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 38.0f, 2550.0f, 1055.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 12, 580.0f, 3.3f, 9300.0f, 122.0f}, {0,0,0,1,1,0}},
    {"FT2 Tigerclaw", Nation::Axis, 20, "[ALT] 2040s air dominance variant", 2045, true, 3.3f, 1.25f, 1.24f, 2.5f, WingPlanform::Delta, PropulsionType::Jet,
        {0, 0.0f, 0.0f, 0.0f, false, 1, 39.0f, 2700.0f, 1065.0f, true, "[ALT] 1x cannon + hypersonic AAMs", 14, 610.0f, 3.45f, 10000.0f, 130.0f}, {0,0,0,1,1,0}},

    // ---- Custom vehicles: hand-tuned variants of tech-tree machines, bought
    // with Red Diamonds on the custom line below the tree. They sit outside
    // the nation blocks (indices 80+) so the braid layout never sees them;
    // the tech tree draws them on its own row. ----
    // ---- 1939-era line starters: five more per nation so every nation opens
    // with six machines. All tier 1 — always unlocked, never consume research bits.
    // Britain.
    {"Hurricane Mk I", Nation::Britain, 1, "Early monoplane fighter", 1938, false, 0.85f, 1.12f, 0.88f, 0.68f, WingPlanform::Angular, PropulsionType::Piston,
        {8, 3.2f, 1150.0f, 740.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "8x .303 Browning"}},
    {"Spitfire Mk I", Nation::Britain, 1, "Early elliptical-wing fighter", 1939, false, 0.9f, 1.2f, 0.78f, 0.7f, WingPlanform::Elliptical, PropulsionType::Piston,
        {8, 3.2f, 1150.0f, 745.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "8x .303 Browning"}},
    {"Defiant Mk I", Nation::Britain, 1, "Turret fighter", 1939, false, 0.78f, 0.9f, 0.85f, 0.75f, WingPlanform::Angular, PropulsionType::Piston,
        {4, 3.6f, 1150.0f, 730.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x .303 in powered turret"}},
    {"Blenheim Mk IVF", Nation::Britain, 1, "Twin-engine heavy fighter", 1939, false, 0.76f, 0.7f, 1.0f, 0.72f, WingPlanform::Broad, PropulsionType::Piston,
        {4, 3.2f, 900.0f, 720.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "4x .303 Browning"}, {0,0,1,0,0,0}},
    {"Whirlwind Mk I", Nation::Britain, 1, "Twin-engine cannon fighter", 1940, false, 0.92f, 0.95f, 0.9f, 1.05f, WingPlanform::Broad, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 18.0f, 700.0f, 760.0f, true, "4x 20mm Hispano"}, {0,0,1,1,0,0}},
    // United States.
    {"P-36 Hawk 75", Nation::UnitedStates, 1, "Radial interwar fighter", 1938, false, 0.84f, 1.12f, 0.82f, 0.62f, WingPlanform::Broad, PropulsionType::Piston,
        {2, 4.2f, 900.0f, 730.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "1x .50 + 1x .30"}},
    {"F2A Buffalo", Nation::UnitedStates, 1, "Stubby carrier fighter", 1939, false, 0.82f, 1.05f, 0.85f, 0.68f, WingPlanform::Broad, PropulsionType::Piston,
        {4, 4.2f, 850.0f, 740.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "4x .50 M2"}},
    {"F4F-3 Wildcat", Nation::UnitedStates, 1, "Tough carrier fighter", 1940, false, 0.83f, 0.98f, 1.1f, 0.78f, WingPlanform::Broad, PropulsionType::Piston,
        {4, 4.6f, 850.0f, 750.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x .50 M2"}},
    {"P-39D Airacobra", Nation::UnitedStates, 1, "Mid-engine cannon fighter", 1941, false, 0.92f, 1.0f, 0.85f, 1.0f, WingPlanform::Angular, PropulsionType::Piston,
        {4, 3.4f, 1000.0f, 750.0f, false, 1, 22.0f, 600.0f, 780.0f, true, "1x 37mm through spinner + 4x mg"}},
    {"Seversky P-35", Nation::UnitedStates, 1, "Interwar radial interceptor", 1937, false, 0.82f, 1.08f, 0.8f, 0.6f, WingPlanform::Elliptical, PropulsionType::Piston,
        {2, 4.0f, 900.0f, 725.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "1x .50 + 1x .30"}},
    // Soviet Union.
    {"I-153 Chaika", Nation::SovietUnion, 1, "Gull-wing biplane fighter", 1939, false, 0.78f, 1.3f, 0.7f, 0.6f, WingPlanform::Short, PropulsionType::Piston,
        {4, 3.6f, 1800.0f, 760.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x 7.62mm ShKAS"}, {1,0,0,0,0,0}},
    {"I-15bis", Nation::SovietUnion, 1, "Biplane dogfighter", 1937, false, 0.74f, 1.32f, 0.68f, 0.55f, WingPlanform::Short, PropulsionType::Piston,
        {4, 3.4f, 1800.0f, 750.0f, false, 0, 0.0f, 0.0f, 0.0f, false, "4x 7.62mm"}, {1,0,0,0,0,0}},
    {"LaGG-3", Nation::SovietUnion, 1, "Wooden monoplane fighter", 1941, false, 0.9f, 0.95f, 0.9f, 0.85f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 4.0f, 1000.0f, 770.0f, true, 1, 20.0f, 800.0f, 790.0f, true, "1x 20mm ShVAK + 2x mg"}},
    {"MiG-3", Nation::SovietUnion, 1, "High-altitude interceptor", 1941, false, 0.98f, 0.9f, 0.82f, 0.8f, WingPlanform::Angular, PropulsionType::Piston,
        {3, 4.2f, 950.0f, 760.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "1x 12.7mm + 2x 7.62mm"}},
    {"Yak-1", Nation::SovietUnion, 1, "Early frontline fighter", 1940, false, 0.9f, 1.1f, 0.85f, 0.82f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 3.8f, 1000.0f, 765.0f, true, 1, 20.0f, 800.0f, 790.0f, true, "1x 20mm ShVAK + 2x 7.62mm"}},
    // Axis.
    {"Bf 110 C-4", Nation::Axis, 1, "Twin-engine zerstorer", 1939, false, 0.88f, 0.72f, 1.0f, 1.1f, WingPlanform::Broad, PropulsionType::Piston,
        {4, 3.6f, 1000.0f, 760.0f, true, 2, 22.0f, 540.0f, 780.0f, true, "2x 20mm MG FF + 4x MG 17"}, {0,0,1,1,0,0}},
    {"Fw 190 A-1", Nation::Axis, 1, "Early radial fighter", 1941, false, 0.98f, 0.95f, 1.05f, 0.9f, WingPlanform::Broad, PropulsionType::Piston,
        {4, 4.0f, 1050.0f, 770.0f, true, 2, 20.0f, 700.0f, 780.0f, false, "2x 20mm + 4x MG 17"}},
    {"C.202 Folgore", Nation::Axis, 1, "Italian inline fighter", 1941, false, 0.92f, 1.15f, 0.8f, 0.62f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 4.4f, 900.0f, 750.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "2x 12.7mm Breda"}},
    {"Ki-43-I Hayabusa", Nation::Axis, 1, "Army light turnfighter", 1941, false, 0.86f, 1.28f, 0.68f, 0.55f, WingPlanform::Elliptical, PropulsionType::Piston,
        {2, 4.2f, 850.0f, 745.0f, true, 0, 0.0f, 0.0f, 0.0f, false, "2x 12.7mm Ho-103"}},
    {"He 112 B", Nation::Axis, 1, "Interwar inline fighter", 1938, false, 0.86f, 1.1f, 0.78f, 0.66f, WingPlanform::Elliptical, PropulsionType::Piston,
        {2, 3.6f, 950.0f, 735.0f, true, 2, 16.0f, 600.0f, 760.0f, false, "2x 20mm + 2x mg"}},
    {"Spitfire Mk IXe Custom", Nation::Britain, 3, "Custom fighter variant", 1943, false, 1.16f, 1.22f, 1.0f, 1.12f, WingPlanform::Elliptical, PropulsionType::Piston,
        {4, 3.6f, 1180.0f, 770.0f, false, 2, 27.0f, 650.0f, 840.0f, false, "2x 20mm Hispano + 2x .50 cal"}, {1,0,0,0,0,0}},
    {"P-51D-30 Custom", Nation::UnitedStates, 4, "Custom fighter variant", 1944, false, 1.22f, 1.08f, 1.02f, 1.1f, WingPlanform::Angular, PropulsionType::Piston,
        {6, 3.6f, 1250.0f, 780.0f, false, 2, 27.0f, 650.0f, 840.0f, false, "6x .50 cal + rockets"}, {0,1,0,0,0,0}},
    {"Yak-3U Custom", Nation::SovietUnion, 4, "Custom fighter variant", 1944, false, 1.18f, 1.24f, 0.94f, 1.06f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 3.8f, 1200.0f, 775.0f, false, 2, 27.0f, 640.0f, 845.0f, false, "2x 20mm ShVAK + 1x 23mm"}, {0,0,1,0,0,0}},
    {"Bf 109 K-4 Custom", Nation::Axis, 4, "Custom fighter variant", 1944, false, 1.2f, 1.12f, 0.98f, 1.14f, WingPlanform::Angular, PropulsionType::Piston,
        {2, 3.7f, 1190.0f, 770.0f, false, 2, 27.0f, 645.0f, 850.0f, false, "1x 30mm MK 108 + 2x 13mm"}, {0,0,0,1,0,0}},
    {"Tempest Mk V Custom", Nation::Britain, 5, "Custom interceptor variant", 1944, false, 1.26f, 1.0f, 1.12f, 1.3f, WingPlanform::Angular, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 4, 28.0f, 620.0f, 845.0f, false, "4x 20mm Hispano Mk V"}, {1,0,0,0,0,0}},
    {"La-7R Custom", Nation::SovietUnion, 6, "Custom rocket-boosted variant", 1945, false, 1.34f, 1.08f, 1.0f, 1.16f, WingPlanform::Angular, PropulsionType::Piston,
        {0, 0.0f, 0.0f, 0.0f, false, 3, 28.0f, 630.0f, 850.0f, false, "3x 20mm ShVAK"}, {0,1,0,0,0,0}},
};


constexpr int kAircraftsPerNation = 20;

// Custom vehicles live past the nation blocks; ownership comes from the Red
// Diamond custom mask, never from thunder-metal research.
constexpr int kCustomSpecBase = 100;
constexpr int kCustomSpecCount = 6;
// Red Diamond price of each custom vehicle, in line order — the ladder
// climbs so later prizes cost more.
constexpr int kCustomVehicleCost[kCustomSpecCount] = {2, 3, 4, 5, 6, 8};
// The tech-tree machine each custom is a variant of (for the family label).
constexpr int kCustomVehicleBase[kCustomSpecCount] = {2, 23, 43, 60, 3, 43};

inline bool IsCustomVehicle(int specIndex)
{
    return specIndex >= kCustomSpecBase && specIndex < kCustomSpecBase + kCustomSpecCount;
}

// Premium tanks: appended past the tree machines, bought with Red Diamonds
// only. Bits 8+ of the custom mask — never colliding with aircraft customs.
constexpr int kPremiumTankBase = 100;
constexpr int kPremiumTankCount = 4;
constexpr int kPremiumTankCost[kPremiumTankCount] = {3, 4, 5, 6};
inline bool IsPremiumTank(int specIndex)
{
    return specIndex >= kPremiumTankBase && specIndex < kPremiumTankBase + kPremiumTankCount;
}

constexpr int kAircraftSpecCount = static_cast<int>(sizeof(kAircraftSpecs)/sizeof(kAircraftSpecs[0]));
static_assert(kAircraftSpecCount == 106, "20 per nation across 4 nations plus 20 starters and 6 customs");

// Unlock-bit mapping: bits are a save-file resource and stay stable across
// roster edits. The original 64 aircraft keep bit == their original table
// index. The 2030s insertion reuses the four spare bits of the tier-1
// starters (always unlocked, never consulted) for the four 2030s primaries;
// the 2030s variants share their primary's bit so a single research unlocks
// the whole family, and upgrade levels are keyed by bit as well.
constexpr unsigned char kAircraftUnlockBits[kAircraftSpecCount] = {
    0,1,2,3,4,5,6,7,8,9,10,11,12,0,0,0,0,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,16,16,16,16,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,32,32,32,32,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,48,48,48,48,61,62,63,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  // 1939 starters: tier 1, always unlocked
    0,0,0,0,0,0  // custom vehicles: thunder-metal bits never consulted
};
constexpr int kAircraftVariantOwners[kAircraftSpecCount] = {
    -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,13,13,13,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,33,33,33,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,53,53,53,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,73,73,73,-1,-1,-1,
    -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,  // 1939 starters: primaries
    2,23,43,60,3,43  // custom vehicles: variants of these tree machines
};


// ---- War-Thunder-style tree topology: six converging lines per nation ----
// Lane is a fractional column 0..5 (x position), rank the row. Parents are
// spec indices; a merged machine lists two and either one satisfies the
// research prerequisite. Starters (rank 0) have no parents and fly free.
constexpr float kAircraftTreeLane[kAircraftSpecCount] = {0.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,1.50f,3.00f,1.75f,2.75f,0.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,1.50f,3.00f,1.75f,2.75f,0.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,1.50f,3.00f,1.75f,2.75f,0.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,1.50f,3.00f,1.75f,2.75f,1.00f,2.00f,3.00f,4.00f,5.00f,1.00f,2.00f,3.00f,4.00f,5.00f,1.00f,2.00f,3.00f,4.00f,5.00f,1.00f,2.00f,3.00f,4.00f,5.00f,0.00f,0.00f,0.00f,0.00f,0.00f,0.00f};
constexpr signed char kAircraftTreeRank[kAircraftSpecCount] = {0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,-1,-1,-1,-1,-1,-1};
constexpr signed char kAircraftTreeParent1[kAircraftSpecCount] = {-1,0,80,81,83,1,2,3,4,5,6,8,9,10,12,13,14,15,16,17,-1,20,85,86,88,21,22,23,24,25,26,28,29,30,32,33,34,35,36,37,-1,40,90,91,93,41,42,43,44,45,46,48,49,50,52,53,54,55,56,57,-1,60,95,96,98,61,62,63,64,65,66,68,69,70,72,73,74,75,76,77,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
constexpr signed char kAircraftTreeParent2[kAircraftSpecCount] = {-1,-1,-1,82,84,-1,-1,-1,-1,-1,7,-1,-1,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,87,89,-1,-1,-1,-1,-1,27,-1,-1,31,-1,-1,-1,-1,-1,-1,-1,-1,-1,92,94,-1,-1,-1,-1,-1,47,-1,-1,51,-1,-1,-1,-1,-1,-1,-1,-1,-1,97,99,-1,-1,-1,-1,-1,67,-1,-1,71,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};

// The 25 machines forming a nation's converging tree: the 20-slot nation
// block plus its five appended 1939 starters. Count is fixed — callers may
// size arrays with kNationTreeSize.
constexpr int kNationTreeSize = 25;
inline int GetNationTreeIndices(int nation, int* out)
{
    int count = 0;
    int base = nation*kAircraftsPerNation;
    for (int i = 0; i < kAircraftsPerNation; ++i) out[count++] = base + i;
    for (int s = 0; s < 5; ++s) out[count++] = 80 + nation*5 + s;
    return count;
}

// War Thunder research rule: a machine may be researched only when at least
// one of its parent machines is already unlocked. Starters have no parents.
inline bool CanResearchAircraft(int specIndex, unsigned long long unlockedMask)
{
    if (specIndex < 0 || specIndex >= kAircraftSpecCount) return false;
    int pa = kAircraftTreeParent1[specIndex];
    int pb = kAircraftTreeParent2[specIndex];
    if (pa < 0 && pb < 0) return true;
    if (pa >= 0 && IsAircraftUnlocked(pa, unlockedMask)) return true;
    if (pb >= 0 && IsAircraftUnlocked(pb, unlockedMask)) return true;
    return false;
}

inline int AircraftUnlockBit(int specIndex)
{
    return kAircraftUnlockBits[std::clamp(specIndex, 0, kAircraftSpecCount - 1)];
}

inline int AircraftVariantOwner(int specIndex)
{
    return kAircraftVariantOwners[std::clamp(specIndex, 0, kAircraftSpecCount - 1)];
}


struct Basis
{
    Vector3 right;
    Vector3 up;
    Vector3 forward;
};


struct DamagePart
{
    float integrity = 100.0f;
    bool detached = false;
};


struct DamageState
{
    DamagePart fuselage;
    DamagePart leftWing;
    DamagePart rightWing;
    DamagePart tail;
    DamagePart engine;
    float fireIntensity = 0.0f;
    bool fuelLeak = false;
};


struct ControlInput
{
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float throttle = 0.72f;
    bool firing = false;
    bool missileLaunch = false;
    bool missileLaunchLong = false;
};

// Unpowered or rocket-boosted ground ordnance. Bombs are pure ballistic
// drops; rockets fly shallow, fast, motor-assisted lines. Both end in a
// blast that is the only meaningful threat to airfield structures.
struct Ordnance
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 previous = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float damage = 200.0f;        // peak blast damage at the centre
    float blastRadius = 34.0f;    // metres of meaningful destruction
    float airfieldDamage = 170.0f;// structural damage dealt to an airfield in radius
    float life = 30.0f;
    int ownerId = -1;
    int faction = 0;
    bool rocket = false;          // rockets keep motor thrust; bombs only fall
    bool active = true;
};

// A team airfield with real structural hit points. Guns chip it; bombs and
// rockets demolish it. Losing the field loses the battle.
struct Airfield
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    float radius = 150.0f;        // horizontal extent that counts as a hit
    float hp = 1200.0f;
    float maxHp = 1200.0f;
    int faction = 0;
    bool destroyed = false;
};

// Airfield flak battery: a light AA emplacement that defends its strip.
// Deliberately moderate — tracers you can see and dodge, not a death wall.
// Levitating space-station airfields (2030+ era): the deck dimensions every
// system agrees on — physics for landing, rendering for the hull, service
// zones for rearming. The deck runs along z like the ground runway does.
constexpr float kStationDeckY = 100000.0f;
constexpr float kStationDeckLength = 300.0f;
constexpr float kStationDeckWidth = 70.0f;

struct AirfieldGun
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    int airfieldIndex = 0;
    int faction = 0;
    float cooldown = 0.0f;
    float burstLeft = 0.0f;      // shots remaining in the current burst
    float burstTimer = 0.0f;
    Vector3 aimPoint = {0.0f, 0.0f, 0.0f};
    bool firing = false;
    bool active = true;
};
extern std::vector<AirfieldGun>* gAirfieldGuns;
void UpdateAirfieldGuns(float dt, std::vector<Aircraft>& aircraft, std::vector<Bullet>& bullets, EffectSystem& effects);
void ResetAirfieldGuns();
void DrawAirfieldGuns();
void DrawSpaceStations();
void DrawBattlefieldForceField(Vector3 focus, float time);

// Live airfields for the running sortie, indexed [0]=friendly [1]=hostile.
// The sim touches them through this pointer, the same pattern as gLanSession,
// so UpdateBullets/UpdateOrdnance stay free of menu-state includes.
extern std::vector<Airfield>* gAirfields;

// Ordnance economy: bombs and rockets are bought in packs with Thunder Metal
// and drawn down as sorties are flown.
constexpr int kBombPackSize = 4;      // bombs per purchase
constexpr int kBombPackCost = 320;    // Thunder Metal per pack
constexpr int kRocketPackSize = 6;
constexpr int kRocketPackCost = 300;
constexpr int kMaxBombsCarried = 4;   // per-sortie aircraft loadout
constexpr int kMaxRocketsCarried = 6;

// Era-scaled progression: a 2040 machine earns twice the rewards of a 1940
// machine, linear in between. Applies to Thunder Metal and score alike.
inline float GetEraRewardScale(int year)
{
    return 1.0f + static_cast<float>(std::clamp(year, 1940, 2040) - 1940)/100.0f;
}


struct Aircraft
{
    int id = 0;
    int faction = 0;
    int specIndex = 0;
    bool player = false;
    bool bankCommand = false;
    bool active = true;
    bool wreck = false;
    bool crashed = false;
    bool scoreCounted = false;
    bool damagedByPlayer = false;
    bool criticallyDamagedByPlayer = false;
    float hitFlashTimer = 0.0f;
    float shield = 0.0f;          // 2040s regenerative energy-shield hit points
    float shieldMax = 0.0f;       // upgraded capacity — countermeasures line lifts it
    float shieldRegenDelay = 0.0f; // counts down from 4 s after the last shield impact
    float shieldHitTimer = 0.0f;   // impact flash envelope for the blue shield bubble
    Vector3 shieldHitLocal = {0.0f, 1.0f, 0.0f};  // normalized direction of the last shield impact

    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    Vector3 angularRates = {0.0f, 0.0f, 0.0f};
    Quaternion orientation = {0.0f, 0.0f, 0.0f, 1.0f};

    ControlInput controls;
    float throttle = 0.72f;
    float fuel = 3600.0f;  // seconds of full-throttle burn: one hour endurance
    bool grounded = false;
    bool gearDown = true;
    float gearTransition = 1.0f;   // 0 fully retracted, 1 fully deployed — animates
    bool pilotEjected = false;
    int flaresRemaining = 0;
    float flareCooldown = 0.0f;
    int aiTargetId = -1;
    float aiRetargetTimer = 0.0f;
    const std::vector<Aircraft>* currentTargetList = nullptr;
    bool remoteControlled = false;
    uint8_t netId = 0;
    Vector3 netTargetPosition = {0.0f, 0.0f, 0.0f};
    float propellerAngle = 0.0f;
    bool fireLeftGun = false;
    float machineGunCooldown = 0.0f;
    float cannonCooldown = 0.0f;
    float missileCooldown = 0.0f;
    int missilesShort = 0;
    int missilesLong = 0;
    int bombsCarried = 0;      // ordnance loaded for this sortie, drawn from the stockpile
    int rocketsCarried = 0;
    float collisionCooldown = 0.0f;
    float smokeAccumulator = 0.0f;
    float vaporAccumulator = 0.0f;
    float fireEffectAccumulator = 0.0f;
    float exhaustAccumulator = 0.0f;
    float vortexAccumulator = 0.0f;
    float aiPhase = 0.0f;
    float aiSkill = 0.65f;
    ShellType shellType = ShellType::HE;

    DamageState damage;
};


struct Particle
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    Color color = WHITE;
    float life = 1.0f;
    float maxLife = 1.0f;
    float size = 1.0f;
    float growth = 0.0f;
    float drag = 0.0f;
    float gravity = 0.0f;
    bool additive = false;
};


struct DebrisPiece
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    Vector3 size = {1.0f, 1.0f, 1.0f};
    Vector3 axis = {0.0f, 1.0f, 0.0f};
    Color color = DARKGRAY;
    float angle = 0.0f;
    float spin = 0.0f;
    float life = 8.0f;
    bool smoking = true;
};


struct EffectSystem
{
    std::vector<Particle> particles;
    std::vector<DebrisPiece> debris;

    void SpawnParticle(Vector3 position, Vector3 velocity, Color color, float life, float size,
                       float growth, float drag, float gravity, bool additive)
    {
        if (particles.size() > 1400) particles.erase(particles.begin());
        particles.push_back({position, velocity, color, life, life, size, growth, drag, gravity, additive});
    }

    void SpawnSmoke(Vector3 position, Vector3 velocity, float size, float life, Color color)
    {
        SpawnParticle(position, velocity + RandomVector(2.0f), color, life, size, size*0.75f,
                      0.55f, 0.7f, false);
    }

    void SpawnFire(Vector3 position, Vector3 velocity, float size, float life)
    {
        SpawnParticle(position, velocity + RandomVector(4.0f), ORANGE, life, size, -size*0.35f,
                      1.0f, 0.0f, true);
    }

    void SpawnSpark(Vector3 position, Vector3 velocity)
    {
        SpawnParticle(position, velocity + RandomVector(18.0f), YELLOW, RandomFloat(0.15f, 0.4f),
                      RandomFloat(0.18f, 0.36f), -0.1f, 0.2f, -kGravity*0.7f, true);
    }

    struct Shockwave
    {
        Vector3 position;
        float radius = 1.0f;
        float maxRadius = 30.0f;
        float life = 0.6f;
        float maxLife = 0.6f;
    };
    std::vector<Shockwave> shockwaves;

    void SpawnDebris(Vector3 position, Vector3 velocity, Vector3 size, Color color, bool smoking)
    {
        debris.push_back({
            position,
            velocity + RandomVector(9.0f),
            size,
            SafeNormalize(RandomVector(1.0f), {0.0f, 1.0f, 0.0f}),
            color,
            RandomFloat(0.0f, 360.0f),
            RandomFloat(-420.0f, 420.0f),
            RandomFloat(5.0f, 9.0f),
            smoking
        });
    }

    void SpawnExplosion(Vector3 position, Vector3 inheritedVelocity, float intensity)
    {
        for (int i = 0; i < static_cast<int>(22.0f*intensity); ++i)
        {
            SpawnFire(position + RandomVector(2.0f), inheritedVelocity*0.25f + RandomVector(30.0f*intensity),
                      RandomFloat(2.0f, 4.5f)*intensity, RandomFloat(0.35f, 0.8f));
        }

        for (int i = 0; i < static_cast<int>(18.0f*intensity); ++i)
        {
            Color smokeColor = {35, 35, 35, kSmokeAlpha};
            SpawnSmoke(position + RandomVector(3.0f), inheritedVelocity*0.2f + RandomVector(15.0f),
                       RandomFloat(3.0f, 6.0f)*intensity, RandomFloat(2.0f, 4.8f), smokeColor);
        }

        for (int i = 0; i < static_cast<int>(28.0f*intensity); ++i)
        {
            SpawnSpark(position, RandomVector(65.0f*intensity));
        }

        for (int i = 0; i < static_cast<int>(6.0f*intensity); ++i)
        {
            SpawnDebris(position, inheritedVelocity*0.55f + RandomVector(22.0f),
                        {RandomFloat(0.3f, 1.5f), RandomFloat(0.08f, 0.3f), RandomFloat(0.4f, 1.8f)},
                        DARKGRAY, true);
        }

        // Expanding pressure ring — the fast white halo that sells a real
        // shockwave before the fireball even finishes forming.
        if (intensity >= 0.7f)
        {
            shockwaves.push_back({
                position + Vector3{0.0f, 0.8f, 0.0f},
                1.5f,
                (18.0f + 26.0f*intensity),
                0.55f + 0.25f*intensity,
                0.55f + 0.25f*intensity
            });
        }
    }

    void Update(float dt)
    {
        for (Particle& particle : particles)
        {
            particle.life -= dt;
            particle.velocity.y += particle.gravity*dt;
            particle.velocity = particle.velocity*std::max(0.0f, 1.0f - particle.drag*dt);
            particle.position += particle.velocity*dt;
            particle.size = std::max(0.05f, particle.size + particle.growth*dt);
        }

        particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& particle) {
            return particle.life <= 0.0f;
        }), particles.end());

        for (Shockwave& wave : shockwaves)
        {
            wave.life -= dt;
            float t = 1.0f - std::clamp(wave.life/wave.maxLife, 0.0f, 1.0f);
            // Ease-out expansion: fast initial crack, slowing as it dissolves.
            wave.radius = wave.maxRadius*(1.0f - (1.0f - t)*(1.0f - t));
        }
        shockwaves.erase(std::remove_if(shockwaves.begin(), shockwaves.end(), [](const Shockwave& wave) {
            return wave.life <= 0.0f;
        }), shockwaves.end());

        for (DebrisPiece& piece : debris)
        {
            piece.life -= dt;
            piece.velocity.y -= kGravity*0.75f*dt;
            piece.velocity = piece.velocity*(1.0f - 0.08f*dt);
            piece.position += piece.velocity*dt;
            piece.angle += piece.spin*dt;

            if (piece.smoking && piece.life > 1.0f && GetRandomValue(0, 100) < 20)
            {
                Color smokeColor = {30, 30, 30, 65};
                SpawnSmoke(piece.position, piece.velocity*0.2f, 1.2f, 1.5f, smokeColor);
            }

            if (piece.position.y < 0.2f)
            {
                piece.position.y = 0.2f;
                piece.velocity.y = std::fabs(piece.velocity.y)*0.25f;
                piece.velocity.x *= 0.5f;
                piece.velocity.z *= 0.5f;
                piece.spin *= 0.45f;
            }
        }

        debris.erase(std::remove_if(debris.begin(), debris.end(), [](const DebrisPiece& piece) {
            return piece.life <= 0.0f;
        }), debris.end());
    }
};


// Floating combat text: short-lived world-anchored labels (SHIELD HIT, CRIT,
// AIRFIELD HIT) that rise, fade, and die. The sim writes events wherever
// damage is applied; the client projects and draws them in screen space.
struct CombatTextEvent
{
    Vector3 position;
    char text[24] = {};
    Color color = WHITE;
    float life = 1.15f;
    float maxLife = 1.15f;
};

void AddCombatText(Vector3 position, const char* text, Color color);
void UpdateCombatTexts(float dt);
const std::vector<CombatTextEvent>& GetCombatTexts();


struct LanSession;


struct Bullet
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 previous = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float life = 2.0f;
    int ownerId = -1;
    int faction = 0;
    bool active = true;
    ShellType shellType = ShellType::HE;
    bool isHeavy = false;
    float damage = 12.0f;
    bool tracer = true;
    bool explosive = false;
    float explosionRadius = 0.0f;
    int pierceRemaining = 0;
    // Network replicas of a remote player's fire: drawn so tracers are visible,
    // but they never apply damage here - the shooter's machine owns hit detection.
    bool visualOnly = false;
};


struct Flare
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float life = 0.0f;
    int faction = 0;
    bool active = false;
};


struct Missile
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 previous = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float maxSpeed = 450.0f;
    float turnRate = 1.8f;
    float damage = 90.0f;
    float life = 10.0f;
    float smokeAccumulator = 0.0f;
    float spiralPhase = 0.0f;
    int ownerId = -1;
    int faction = 0;
    int targetId = -1;
    bool targetIsStation = false;
    Vector3 stationAimPoint = {};
    // 1.0 for the player: crisp seeker. Lower for the AI: sluggish, easily
    // out-turned, with a smaller proximity fuse and worse lead prediction.
    float guidance = 1.0f;
    // Rolled once at launch. Seekers with vulnerability >= 0.55 reject flares
    // entirely; the rest can be seduced. Countermeasures therefore sometimes
    // save the target instead of invalidating every missile.
    float flareVulnerability = 1.0f;
    bool longRange = false;
    bool active = true;
};


struct HitZone
{
    int part;
    Vector3 localCenter;
    float radius;
};


constexpr HitZone kHitZones[] = {
    {4, {0.0f, 0.0f, -2.8f}, 1.35f},
    {0, {0.0f, 0.0f, 0.4f}, 2.0f},
    {1, {-2.55f, 0.0f, 0.0f}, 2.0f},
    {2, {2.55f, 0.0f, 0.0f}, 2.0f},
    {3, {0.0f, 0.35f, 3.45f}, 1.55f}
};


struct AircraftPaint
{
    Color main;
    Color wing;
    Color underside;
    Color spinner;
};


struct Tree
{
    Vector3 position;
    float height;
    int species = 0;       // 0 oak, 1 beech, 2 birch, 3 conifer
    unsigned seed = 0;
};


struct Cloud
{
    Vector3 position;
    float size;
};


struct GroundPatch
{
    Model model = {};
    Texture2D texture = {};
    Vector3 position = {0.0f, 0.0f, 0.0f};
    float rotation = 0.0f;
    Color tint = WHITE;
};


struct HedgeRow
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    float rotation = 0.0f;
    float length = 1.0f;
};


enum BuildingModelType
{
    BuildingHangar = 0,
    BuildingRadarTower = 1,
    BuildingBunker = 2,
    BuildingCityBlock = 3,
    BuildingFactory = 4,
    BuildingModelCount = 5
};


struct BuildingInstance
{
    Vector3 position = {0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;       // degrees, matching DrawModelEx
    Vector3 size = {1.0f, 1.0f, 1.0f};
    int type = BuildingHangar;
    Color tint = WHITE;
};


struct TerrainVisuals
{
    Texture2D grassTexture = {};
    Texture2D soilTexture = {};
    Texture2D runwayTexture = {};
    Model grassModel = {};
    // Rolling-hills ground: a regular lattice of heightfield tiles covering
    // the world. Replaces the single flat grass plane once built.
    std::vector<Model> grassTiles;
    int grassTileCount = 0;        // tiles per side
    float grassTileSize = 0.0f;    // world metres per tile
    Model runwayModel = {};
    Model hedgeModel = {};
    std::vector<GroundPatch> patches;
    std::vector<HedgeRow> hedgerows;
    Model buildingModels[BuildingModelCount] = {};
    std::vector<BuildingInstance> buildings;
    // Ground-detail geometry: several randomised chunk variations full of
    // grass blades, pebbles and dirt clods as REAL triangles. Tiled around
    // the camera at short range — granularity no mip chain can blur away,
    // because it is geometry rather than texture.
    std::vector<Model> clutterChunks;
    float clutterChunkSize = 40.0f;
    bool loaded = false;
};


// ---------------------------------------------------------------------------
// War Chaos logo: polished pixel art based on the player's reference image -
// a tracer-blue beam rising from a symmetric explosion. Authored as a 32x48
// character map so it stays crisp when scaled with point filtering.
// ---------------------------------------------------------------------------
constexpr int kLogoWidth = 32;

constexpr int kLogoHeight = 48;

inline const char* kLogoPixelRows[kLogoHeight] = {
    "................................",
    "...............bb...............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB..............",
    "..............BLLB....O.........",
    "..............BLLBo.............",
    ".............boLLBb.............",
    "..........O..bBLLBb.............",
    ".............bBLLBb.o...........",
    "............obBLLBb.............",
    ".............bBLLBb.............",
    ".............bBLLBb.............",
    ".............bBLLBb....o........",
    ".........o...bBLLBb.............",
    ".............bORROb.............",
    ".............oORROo.............",
    "..........o..oORROo..o.....o....",
    "..........O.oORRRROo.O..........",
    ".....o..o..oOORRRROOo..o........",
    "........O.oOORRRRRROOo.O........",
    "........OoOOORRRRRROOOoO........",
    ".....o..ooOORRRRRRRROOoo..o.....",
    ".....O.ooOOORRRRRRRROOOoo.O.....",
    ".....OooOOORRRRRRRRRROOOooO.....",
    "...o.ooOOORRRRRRRRRRRROOOoo.o...",
    "...OooOOORRRRRRRRRRRRRROOOooO...",
    "...OooOOORRRYYYYYYYYRRROOOooO...",
    "...oooOOORRRYYYYYYYYRRROOOooo...",
    "..oooOOORRRRYYYYYYYYRRRROOOooo..",
    "..oooOOORRRRYYYYYYYYRRRROOOooo..",
    ".oooOOOORRRYYYYYYYYYYRRROOOOooo.",
    ".oooOOOORRRYYYYYYYYYYRRROOOOooo.",
    ".oooOOOORRRYYYYYYYYYYRRROOOOooo.",
};


// ---------------------------------------------------------------------------
// Procedural background music. A looping minor-key march sequenced entirely in
// code and streamed as raw PCM so the prototype needs no audio assets.
// ---------------------------------------------------------------------------
constexpr float kMusicSampleRate = 22050.0f;

constexpr float kMusicBeatLength = 0.54f;   // ~111 BPM

constexpr int kMusicBarCount = 8;


struct MusicNote
{
    int bar;
    float beat;
    float length;
    int midi;
};


// A simple heroic minor-key phrase over Am Am F G Am Am E Am.
constexpr MusicNote kMusicMelody[] = {
    {0, 0.0f, 1.0f, 69}, {0, 1.0f, 1.0f, 72}, {0, 2.0f, 2.0f, 76},
    {1, 0.0f, 1.0f, 74}, {1, 1.0f, 1.0f, 72}, {1, 2.0f, 2.0f, 69},
    {2, 0.0f, 1.0f, 65}, {2, 1.0f, 1.0f, 69}, {2, 2.0f, 2.0f, 72},
    {3, 0.0f, 1.0f, 67}, {3, 1.0f, 1.0f, 71}, {3, 2.0f, 2.0f, 74},
    {4, 0.0f, 1.0f, 76}, {4, 1.0f, 1.0f, 72}, {4, 2.0f, 2.0f, 69},
    {5, 0.0f, 1.0f, 74}, {5, 1.0f, 1.0f, 72}, {5, 2.0f, 2.0f, 69},
    {6, 0.0f, 1.0f, 64}, {6, 1.0f, 1.0f, 68}, {6, 2.0f, 2.0f, 71},
    {7, 0.0f, 3.5f, 69},
};


// Chord tones per bar: root (bass), then the triad used for the pad.
constexpr int kMusicChords[8][4] = {
    {33, 57, 60, 64},   // Am
    {33, 57, 60, 64},   // Am
    {29, 53, 57, 60},   // F
    {31, 55, 59, 62},   // G
    {33, 57, 60, 64},   // Am
    {33, 57, 60, 64},   // Am
    {28, 52, 56, 59},   // E
    {33, 57, 60, 64},   // Am
};


constexpr int kEnemyCount = 5;

constexpr int kAllyCount = 2;


// ---------------------------------------------------------------------------
// LAN multiplayer. Star topology over UDP: clients talk only to the host, and
// the host relays state, hit and event packets so every peer converges on the
// same battle. Each aircraft is authoritative on the machine that controls it:
// players own their own fighter, the host owns the AI. Everything here is plain
// LAN-scale - no encryption, no NAT traversal, no endianness handling.
// ---------------------------------------------------------------------------
constexpr int kLanPort = 43134;

constexpr int kMaxLanPlayers = 6;

constexpr int kMaxLanAircraft = 20;


enum class LanPacketType : uint8_t
{
    Join = 1,
    Lobby = 2,
    Start = 3,
    State = 4,
    Hit = 5,
    Quit = 6,
    FlareBurst = 7,
    TankState = 8,
    TankHit = 9,
    TankFire = 10
};


// The full dynamic state of one tank, broadcast by its owner at ~15 Hz. On a
// LAN everything goes to the broadcast address so no relay topology is needed.
struct LanTankStatePacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::TankState);
    uint8_t netId = 0;
    int specIndex = 0;
    int faction = 0;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    float hullYaw = 0.0f;
    float turretYaw = 0.0f;
    float speed = 0.0f;
    float hitpoints = 100.0f;
    uint8_t wreck = 0;
    uint8_t activeFlag = 1;
    int lives = 3;
    int kills = 0;
};


// A shell-impact report: everyone hears it, only the victim's owner applies
// the damage — owner-authoritative consistency without a server.
struct LanTankHitPacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::TankHit);
    uint8_t victimNetId = 0;
    uint8_t shooterNetId = 0;
    float damage = 0.0f;
    float hx = 0.0f, hy = 0.0f, hz = 0.0f;
};


// Muzzle blast event so remote machines show fire and noise from other tanks.
struct LanTankFirePacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::TankFire);
    uint8_t netId = 0;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    float dx = 0.0f, dy = 0.0f, dz = 1.0f;
};

// One-button tank multiplayer: broadcast-socket autodiscovery and the wire
// functions for lobby beacons, tank state, fire and hit traffic.
bool LanOpenBroadcastSocket(LanSession& lan);
sockaddr_in LanBroadcastAddress();
void LanSendBroadcast(LanSession& lan, const void* packet, int size);
void LanSendLobbyBeacon(LanSession& lan);
void LanBroadcastTankState(LanSession& lan, const LanTankStatePacket& packet);
void LanBroadcastTankFire(LanSession& lan, const LanTankFirePacket& packet);
void LanBroadcastTankHit(LanSession& lan, const LanTankHitPacket& packet);
void LanFlushTankHits(LanSession& lan);


struct LanJoinPacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::Join);
    uint8_t netId = 0;
    int specIndex = 0;
    uint8_t isDev = 0;         // sender's dev/owner flag
    char role[32] = {};        // sender's role ("owner", etc.)
};


struct LanLobbyEntry
{
    uint8_t netId = 0;
    int specIndex = 0;
};


struct LanLobbyPacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::Lobby);
    int playerCount = 0;
    LanLobbyEntry players[kMaxLanPlayers] = {};
    uint8_t aiEnabled = 1;
    uint8_t hostNetId = 1;
    uint8_t ffaMode = 1;
    // Random per-instance host identity. Everyone binds the same well-known
    // port, so sender addresses cannot distinguish two hosts (on one machine
    // they are literally identical); the token can, and it breaks the tie when
    // two players click multiplayer inside the same discovery window.
    uint32_t hostToken = 0;
};


struct LanStartPacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::Start);
    uint8_t aiEnabled = 1;
    uint8_t yourNetId = 0;
    uint8_t ffaMode = 1;
};


// The full dynamic state of one aircraft. Players send their own at 20 Hz and
// the host additionally streams every AI aircraft it owns.
struct LanStatePacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::State);
    uint8_t netId = 0;
    int specIndex = 0;
    int faction = 0;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    float qx = 0.0f, qy = 0.0f, qz = 0.0f, qw = 1.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float throttle = 0.0f;
    float fuel = 0.0f;
    float hull[5] = {};
    uint8_t detached = 0;
    uint8_t wreck = 0;
    uint8_t activeFlag = 1;
    uint8_t firing = 0;
    uint8_t firingCannon = 0;
    uint8_t grounded = 0;
    float propellerAngle = 0.0f;
    float shield = 0.0f;
};
static_assert(sizeof(LanStatePacket) == 96, "LAN aircraft state keeps a fixed wire layout");


struct LanHitPacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::Hit);
    uint8_t victimNetId = 0;
    uint8_t damageSource = 0;   // AircraftDamageSource: 0 generic, 1 bullet, 2 missile
    uint8_t reserved = 0;
    int part = 0;
    float damage = 0.0f;
    float hx = 0.0f, hy = 0.0f, hz = 0.0f;
};
static_assert(sizeof(LanHitPacket) == 24, "LAN hit packets keep their compact wire layout");


struct LanFlarePacket
{
    uint8_t type = static_cast<uint8_t>(LanPacketType::FlareBurst);
    uint8_t netId = 0;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
};



// ============================= ARMOUR =============================
// Tank combat. Armour values are historically accurate effective thicknesses
// in mm (slope already factored where significant), and gun penetration is the
// mm of flat plate defeated at 500m - both from published references. The
// armour layout matters: a Panther's glacis is nearly impervious while its
// side is thin, a Churchill is the reverse of a glass cannon, and hitting the
// rear of anything is exactly as healthy for it as it was in 1944.
struct TankArmorSpec
{
    float hullFront;
    float hullSide;
    float hullRear;
    float turretFront;
    float turretSide;
    float turretRear;
};


struct TankGunSpec
{
    float penetration;    // mm of flat armour defeated at 500m
    float damage;         // hitpoints of damage on a penetrating hit
    float reloadTime;     // seconds between shots
    float muzzleVelocity; // m/s
};


struct TankSpec
{
    const char* name;
    Nation nation;
    int tier;
    int year;
    float hitpoints;
    float maxSpeed;      // forward m/s
    float reverseSpeed;  // reverse m/s
    float hullTraverse;  // hull turn rate rad/s
    float turretTraverse;// turret turn rate rad/s (AI; the player aims freely)
    TankArmorSpec armor;
    TankGunSpec gun;
    float length;        // hull length in metres, for rendering and hit tests
    float width;
    int rrw;             // rounds that wreck: penetrating hits a crew survives
    float weakGlacis;    // lower-glacis armour multiplier — the classic weak strip
    float weakMantlet;   // lower-mantlet multiplier — shot traps and thin rings
    const char* modelId; // shared scan mesh family reused by closely related variants
    int camoVariant;     // selects tint and procedural-pattern variation
};


constexpr TankSpec kTankSpecs[] = {
    // Britain.
    {"Cruiser Mk I (A9)", Nation::Britain, 1, 1939, 75.0f, 11.0f, 4.0f, 1.05f, 2.4f,
        {14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f}, {40.0f, 22.0f, 3.2f, 792.0f}, 5.8f, 2.6f, 1, 0.7f, 1.0f, "cruiser", 0},
    {"Cruiser Mk IV", Nation::Britain, 1, 1940, 95.0f, 13.0f, 4.5f, 1.1f, 2.6f,
        {30.0f, 20.0f, 20.0f, 30.0f, 20.0f, 20.0f}, {52.0f, 26.0f, 3.4f, 780.0f}, 6.0f, 2.9f, 1, 0.65f, 1.0f, "cruiser", 0},
    {"Matilda II", Nation::Britain, 2, 1940, 175.0f, 5.8f, 2.4f, 0.8f, 2.0f,
        {78.0f, 55.0f, 55.0f, 75.0f, 55.0f, 55.0f}, {55.0f, 26.0f, 3.8f, 760.0f}, 6.0f, 2.8f, 2, 0.6f, 1.0f, "cruiser", 1},
    {"Valentine Mk III", Nation::Britain, 3, 1941, 125.0f, 6.5f, 2.5f, 0.9f, 2.4f,
        {60.0f, 55.0f, 55.0f, 65.0f, 60.0f, 55.0f}, {52.0f, 26.0f, 3.6f, 780.0f}, 5.9f, 2.8f, 2, 0.65f, 1.0f, "cruiser", 2},
    {"Churchill Mk VII", Nation::Britain, 4, 1943, 290.0f, 5.5f, 2.2f, 0.85f, 2.2f,
        {152.0f, 95.0f, 50.0f, 95.0f, 95.0f, 95.0f}, {68.0f, 32.0f, 4.4f, 760.0f}, 7.4f, 3.3f, 3, 0.55f, 1.0f, "cruiser", 3},
    {"Cromwell Mk IV", Nation::Britain, 5, 1944, 135.0f, 15.0f, 5.5f, 1.2f, 2.8f,
        {76.0f, 43.0f, 32.0f, 76.0f, 55.0f, 43.0f}, {68.0f, 32.0f, 4.2f, 760.0f}, 6.4f, 2.9f, 2, 0.65f, 1.0f, "cruiser", 4},
    {"Sherman Firefly", Nation::Britain, 6, 1944, 150.0f, 11.5f, 4.2f, 1.1f, 2.4f,
        {90.0f, 38.0f, 38.0f, 76.0f, 51.0f, 51.0f}, {130.0f, 46.0f, 5.6f, 880.0f}, 6.5f, 3.0f, 2, 0.7f, 1.0f, "sherman", 0},
    {"Comet Mk I", Nation::Britain, 7, 1944, 165.0f, 14.0f, 5.0f, 1.2f, 2.8f,
        {102.0f, 55.0f, 43.0f, 102.0f, 64.0f, 55.0f}, {110.0f, 40.0f, 4.6f, 800.0f}, 6.6f, 3.0f, 3, 0.7f, 1.0f, "cruiser", 1},
    {"A30 Challenger", Nation::Britain, 8, 1944, 155.0f, 14.0f, 5.0f, 1.18f, 2.6f,
        {63.0f, 43.0f, 32.0f, 76.0f, 51.0f, 38.0f}, {140.0f, 46.0f, 5.0f, 880.0f}, 6.6f, 3.0f, 2, 0.7f, 1.0f, "cruiser", 2},
    {"Centurion Mk I", Nation::Britain, 9, 1945, 210.0f, 10.5f, 4.4f, 1.0f, 2.5f,
        {120.0f, 65.0f, 45.0f, 152.0f, 89.0f, 63.0f}, {135.0f, 48.0f, 4.8f, 850.0f}, 7.6f, 3.4f, 3, 0.7f, 0.9f, "cruiser", 3},
    {"Centurion Mk III", Nation::Britain, 10, 1946, 225.0f, 11.0f, 4.5f, 1.05f, 2.55f,
        {127.0f, 70.0f, 48.0f, 158.0f, 92.0f, 66.0f}, {150.0f, 52.0f, 4.6f, 900.0f}, 7.6f, 3.4f, 3, 0.72f, 0.9f, "cruiser", 4},
    {"Centurion Mk V", Nation::Britain, 11, 1947, 240.0f, 11.3f, 4.6f, 1.08f, 2.6f,
        {140.0f, 75.0f, 50.0f, 165.0f, 95.0f, 68.0f}, {165.0f, 56.0f, 4.5f, 950.0f}, 7.7f, 3.4f, 3, 0.72f, 0.9f, "cruiser", 0},
    {"Centurion Mk VII", Nation::Britain, 12, 1949, 255.0f, 11.5f, 4.7f, 1.1f, 2.65f,
        {150.0f, 80.0f, 55.0f, 170.0f, 95.0f, 70.0f}, {175.0f, 60.0f, 4.4f, 980.0f}, 7.8f, 3.5f, 4, 0.74f, 0.9f, "cruiser", 1},
    {"Centurion Mk X", Nation::Britain, 13, 1951, 270.0f, 11.8f, 4.8f, 1.12f, 2.7f,
        {160.0f, 85.0f, 60.0f, 180.0f, 100.0f, 75.0f}, {190.0f, 64.0f, 4.2f, 1020.0f}, 7.8f, 3.5f, 4, 0.75f, 0.9f, "cruiser", 2},
    {"Chieftain Mk 1", Nation::Britain, 14, 1955, 300.0f, 10.8f, 4.2f, 0.98f, 2.45f,
        {190.0f, 90.0f, 70.0f, 210.0f, 110.0f, 80.0f}, {210.0f, 72.0f, 5.0f, 1100.0f}, 7.9f, 3.5f, 4, 0.75f, 0.9f, "cruiser", 3},
    {"Chieftain Mk 2", Nation::Britain, 15, 1957, 315.0f, 11.0f, 4.3f, 1.0f, 2.5f,
        {200.0f, 95.0f, 72.0f, 220.0f, 115.0f, 82.0f}, {220.0f, 76.0f, 4.8f, 1120.0f}, 7.9f, 3.5f, 4, 0.76f, 0.9f, "cruiser", 4},
    {"Chieftain Mk 5", Nation::Britain, 16, 1960, 335.0f, 11.5f, 4.5f, 1.05f, 2.55f,
        {215.0f, 100.0f, 75.0f, 230.0f, 120.0f, 85.0f}, {235.0f, 82.0f, 4.6f, 1150.0f}, 8.0f, 3.5f, 4, 0.78f, 0.9f, "cruiser", 0},

    // United States.
    {"M2A4 Light", Nation::UnitedStates, 1, 1939, 65.0f, 16.0f, 5.5f, 1.3f, 3.0f,
        {25.0f, 16.0f, 13.0f, 25.0f, 16.0f, 13.0f}, {38.0f, 20.0f, 3.0f, 730.0f}, 4.9f, 2.2f, 1, 0.7f, 1.0f, "sherman", 0},
    {"M3 Stuart", Nation::UnitedStates, 1, 1941, 85.0f, 14.0f, 5.5f, 1.25f, 2.8f,
        {44.0f, 25.0f, 25.0f, 38.0f, 25.0f, 25.0f}, {45.0f, 22.0f, 3.2f, 790.0f}, 5.0f, 2.5f, 1, 0.65f, 1.0f, "sherman", 0},
    {"M24 Chaffee", Nation::UnitedStates, 2, 1944, 95.0f, 15.5f, 6.0f, 1.3f, 2.9f,
        {38.0f, 25.0f, 19.0f, 38.0f, 25.0f, 19.0f}, {72.0f, 30.0f, 3.6f, 800.0f}, 5.6f, 2.8f, 1, 0.65f, 1.0f, "sherman", 1},
    {"M3 Lee", Nation::UnitedStates, 3, 1941, 130.0f, 10.5f, 4.0f, 1.05f, 2.5f,
        {51.0f, 38.0f, 38.0f, 51.0f, 38.0f, 38.0f}, {60.0f, 30.0f, 4.0f, 700.0f}, 6.0f, 2.7f, 2, 0.65f, 1.0f, "sherman", 2},
    {"M4 Sherman", Nation::UnitedStates, 4, 1942, 150.0f, 11.5f, 4.5f, 1.1f, 2.6f,
        {90.0f, 38.0f, 38.0f, 76.0f, 51.0f, 51.0f}, {62.0f, 30.0f, 4.2f, 750.0f}, 6.2f, 2.9f, 2, 0.7f, 1.0f, "sherman", 3},
    {"M4A3E8 Sherman", Nation::UnitedStates, 5, 1944, 160.0f, 12.5f, 4.8f, 1.15f, 2.8f,
        {110.0f, 38.0f, 38.0f, 89.0f, 51.0f, 51.0f}, {93.0f, 36.0f, 4.4f, 790.0f}, 6.3f, 2.9f, 2, 0.7f, 1.0f, "sherman", 4},
    {"M18 Hellcat", Nation::UnitedStates, 6, 1944, 105.0f, 20.0f, 7.0f, 1.5f, 3.2f,
        {25.0f, 19.0f, 13.0f, 25.0f, 19.0f, 13.0f}, {110.0f, 42.0f, 4.6f, 860.0f}, 6.6f, 2.9f, 1, 0.6f, 1.0f, "sherman", 0},
    {"M26 Pershing", Nation::UnitedStates, 7, 1945, 270.0f, 11.0f, 4.2f, 1.0f, 2.5f,
        {140.0f, 76.0f, 51.0f, 114.0f, 76.0f, 64.0f}, {125.0f, 56.0f, 5.4f, 820.0f}, 6.8f, 3.3f, 3, 0.7f, 1.0f, "sherman", 1},
    {"M4A3E8 HVSS", Nation::UnitedStates, 8, 1945, 175.0f, 14.0f, 5.5f, 1.25f, 3.0f,
        {110.0f, 45.0f, 40.0f, 100.0f, 60.0f, 55.0f}, {115.0f, 45.0f, 3.8f, 850.0f}, 6.4f, 3.0f, 3, 0.7f, 0.95f, "sherman", 2},
    {"M26E1 Pershing", Nation::UnitedStates, 9, 1945, 285.0f, 11.5f, 4.3f, 1.02f, 2.55f,
        {150.0f, 80.0f, 55.0f, 125.0f, 80.0f, 70.0f}, {145.0f, 60.0f, 5.0f, 850.0f}, 6.9f, 3.4f, 3, 0.72f, 1.0f, "sherman", 3},
    {"T26E4 Super Pershing", Nation::UnitedStates, 10, 1945, 310.0f, 11.0f, 4.1f, 0.98f, 2.45f,
        {160.0f, 85.0f, 60.0f, 140.0f, 85.0f, 75.0f}, {180.0f, 70.0f, 5.6f, 950.0f}, 7.0f, 3.4f, 4, 0.74f, 1.0f, "sherman", 4},
    {"M46 Patton", Nation::UnitedStates, 11, 1949, 325.0f, 12.5f, 4.8f, 1.08f, 2.65f,
        {170.0f, 85.0f, 65.0f, 150.0f, 90.0f, 80.0f}, {185.0f, 72.0f, 5.2f, 1000.0f}, 7.1f, 3.5f, 4, 0.75f, 0.95f, "sherman", 0},
    {"M46A1 Patton", Nation::UnitedStates, 12, 1950, 340.0f, 12.8f, 4.9f, 1.1f, 2.7f,
        {175.0f, 90.0f, 68.0f, 155.0f, 95.0f, 82.0f}, {195.0f, 76.0f, 5.0f, 1020.0f}, 7.1f, 3.5f, 4, 0.75f, 0.95f, "sherman", 1},
    {"M47 Patton II", Nation::UnitedStates, 13, 1952, 355.0f, 13.0f, 5.0f, 1.12f, 2.75f,
        {180.0f, 95.0f, 70.0f, 165.0f, 100.0f, 85.0f}, {205.0f, 80.0f, 4.8f, 1050.0f}, 7.2f, 3.5f, 4, 0.76f, 0.95f, "sherman", 2},
    {"M48 Patton", Nation::UnitedStates, 14, 1953, 375.0f, 12.5f, 4.8f, 1.08f, 2.7f,
        {190.0f, 100.0f, 75.0f, 180.0f, 110.0f, 90.0f}, {215.0f, 84.0f, 4.8f, 1080.0f}, 7.3f, 3.6f, 4, 0.77f, 0.95f, "sherman", 3},
    {"M48A1 Patton", Nation::UnitedStates, 15, 1955, 390.0f, 12.7f, 4.9f, 1.1f, 2.75f,
        {195.0f, 105.0f, 78.0f, 185.0f, 115.0f, 92.0f}, {225.0f, 88.0f, 4.7f, 1100.0f}, 7.3f, 3.6f, 4, 0.78f, 0.95f, "sherman", 4},
    {"M48A3 Patton", Nation::UnitedStates, 16, 1958, 410.0f, 13.0f, 5.0f, 1.12f, 2.8f,
        {205.0f, 110.0f, 82.0f, 190.0f, 120.0f, 95.0f}, {235.0f, 92.0f, 4.5f, 1120.0f}, 7.3f, 3.6f, 4, 0.8f, 0.95f, "sherman", 0},

    // Soviet Union.
    {"BT-7", Nation::SovietUnion, 1, 1939, 75.0f, 17.5f, 6.5f, 1.35f, 2.9f,
        {22.0f, 15.0f, 15.0f, 20.0f, 15.0f, 15.0f}, {50.0f, 24.0f, 3.0f, 760.0f}, 5.7f, 2.6f, 1, 0.55f, 0.7f, "kv1", 0},
    {"T-26 mod 1939", Nation::SovietUnion, 1, 1939, 60.0f, 8.3f, 3.0f, 0.95f, 2.3f,
        {15.0f, 15.0f, 15.0f, 15.0f, 15.0f, 15.0f}, {38.0f, 21.0f, 2.9f, 760.0f}, 4.8f, 2.4f, 1, 0.7f, 1.0f, "kv1", 1},
    {"T-70", Nation::SovietUnion, 2, 1942, 90.0f, 12.0f, 5.0f, 1.2f, 2.7f,
        {45.0f, 35.0f, 25.0f, 50.0f, 35.0f, 25.0f}, {52.0f, 26.0f, 3.2f, 760.0f}, 4.7f, 2.5f, 1, 0.6f, 0.55f, "kv1", 1},
    {"T-34/76", Nation::SovietUnion, 3, 1941, 140.0f, 13.5f, 5.5f, 1.2f, 2.7f,
        {90.0f, 60.0f, 45.0f, 75.0f, 52.0f, 45.0f}, {70.0f, 32.0f, 4.0f, 680.0f}, 6.1f, 3.0f, 2, 0.8f, 0.75f, "kv1", 2},
    {"KV-1", Nation::SovietUnion, 4, 1941, 255.0f, 8.0f, 3.2f, 0.9f, 2.2f,
        {90.0f, 75.0f, 70.0f, 95.0f, 75.0f, 70.0f}, {70.0f, 32.0f, 4.2f, 680.0f}, 6.8f, 3.3f, 3, 0.85f, 0.6f, "kv1", 3},
    {"T-34/85", Nation::SovietUnion, 5, 1944, 155.0f, 13.5f, 5.5f, 1.2f, 2.9f,
        {90.0f, 60.0f, 45.0f, 90.0f, 75.0f, 52.0f}, {100.0f, 40.0f, 4.8f, 800.0f}, 6.6f, 3.0f, 2, 0.8f, 0.5f, "kv1", 4},
    {"KV-2", Nation::SovietUnion, 6, 1941, 265.0f, 7.5f, 3.0f, 0.8f, 1.6f,
        {75.0f, 75.0f, 70.0f, 75.0f, 75.0f, 70.0f}, {95.0f, 110.0f, 16.0f, 560.0f}, 7.0f, 3.3f, 3, 0.9f, 0.45f, "kv2", 0},
    {"IS-2", Nation::SovietUnion, 7, 1944, 330.0f, 9.5f, 3.6f, 0.95f, 2.2f,
        {160.0f, 90.0f, 60.0f, 115.0f, 90.0f, 60.0f}, {145.0f, 84.0f, 10.5f, 780.0f}, 7.8f, 3.7f, 4, 0.9f, 0.55f, "is2", 0},
    {"T-34-85M", Nation::SovietUnion, 8, 1944, 170.0f, 14.0f, 5.8f, 1.25f, 3.0f,
        {100.0f, 65.0f, 50.0f, 95.0f, 80.0f, 60.0f}, {110.0f, 45.0f, 4.5f, 820.0f}, 6.6f, 3.0f, 3, 0.78f, 0.55f, "kv1", 2},
    {"IS-2M", Nation::SovietUnion, 9, 1945, 350.0f, 10.0f, 3.8f, 0.98f, 2.3f,
        {170.0f, 95.0f, 65.0f, 125.0f, 95.0f, 65.0f}, {150.0f, 88.0f, 9.8f, 800.0f}, 7.8f, 3.7f, 4, 0.88f, 0.55f, "is2", 0},
    {"IS-3", Nation::SovietUnion, 10, 1945, 370.0f, 10.5f, 3.9f, 1.0f, 2.35f,
        {180.0f, 100.0f, 70.0f, 140.0f, 100.0f, 70.0f}, {155.0f, 90.0f, 9.5f, 820.0f}, 7.7f, 3.7f, 4, 0.88f, 0.55f, "is2", 0},
    {"IS-3M", Nation::SovietUnion, 11, 1946, 385.0f, 10.7f, 4.0f, 1.02f, 2.4f,
        {190.0f, 105.0f, 75.0f, 148.0f, 105.0f, 72.0f}, {165.0f, 95.0f, 9.2f, 850.0f}, 7.7f, 3.7f, 4, 0.88f, 0.55f, "is2", 0},
    {"IS-4", Nation::SovietUnion, 12, 1947, 420.0f, 9.8f, 3.7f, 0.92f, 2.2f,
        {200.0f, 110.0f, 80.0f, 160.0f, 110.0f, 80.0f}, {175.0f, 100.0f, 9.0f, 900.0f}, 8.0f, 3.8f, 4, 0.88f, 0.55f, "is2", 0},
    {"IS-4M", Nation::SovietUnion, 13, 1949, 435.0f, 10.0f, 3.8f, 0.95f, 2.25f,
        {210.0f, 115.0f, 85.0f, 168.0f, 112.0f, 82.0f}, {185.0f, 105.0f, 8.8f, 920.0f}, 8.0f, 3.8f, 4, 0.88f, 0.55f, "is2", 0},
    {"T-54-1", Nation::SovietUnion, 14, 1949, 380.0f, 13.5f, 5.0f, 1.18f, 2.8f,
        {170.0f, 90.0f, 70.0f, 150.0f, 100.0f, 80.0f}, {190.0f, 85.0f, 6.5f, 1000.0f}, 6.5f, 3.3f, 4, 0.82f, 0.65f, "kv1", 3},
    {"T-54A", Nation::SovietUnion, 15, 1951, 395.0f, 13.8f, 5.1f, 1.2f, 2.85f,
        {175.0f, 92.0f, 72.0f, 155.0f, 102.0f, 82.0f}, {200.0f, 90.0f, 6.2f, 1020.0f}, 6.5f, 3.3f, 4, 0.82f, 0.65f, "kv1", 4},
    {"T-55", Nation::SovietUnion, 16, 1958, 420.0f, 14.0f, 5.2f, 1.22f, 2.9f,
        {180.0f, 95.0f, 75.0f, 160.0f, 105.0f, 85.0f}, {215.0f, 95.0f, 5.8f, 1050.0f}, 6.5f, 3.3f, 4, 0.84f, 0.65f, "kv1", 0},

    // Germany / Axis.
    {"Panzer I", Nation::Axis, 1, 1939, 60.0f, 10.0f, 4.5f, 1.2f, 2.6f,
        {13.0f, 13.0f, 8.0f, 13.0f, 13.0f, 8.0f}, {28.0f, 12.0f, 2.2f, 700.0f}, 4.0f, 2.1f, 1, 0.5f, 0.8f, "panzer", 0},
    {"Panzer 35(t)", Nation::Axis, 1, 1939, 70.0f, 9.4f, 3.2f, 1.0f, 2.5f,
        {25.0f, 16.0f, 16.0f, 25.0f, 16.0f, 16.0f}, {37.0f, 21.0f, 3.1f, 750.0f}, 4.9f, 2.2f, 1, 0.7f, 1.0f, "panzer", 1},
    {"Panzer II F", Nation::Axis, 2, 1941, 80.0f, 11.5f, 5.0f, 1.2f, 2.7f,
        {30.0f, 15.0f, 15.0f, 30.0f, 15.0f, 15.0f}, {38.0f, 16.0f, 2.4f, 760.0f}, 4.8f, 2.3f, 1, 0.6f, 0.7f, "panzer", 1},
    {"Panzer III J", Nation::Axis, 3, 1941, 105.0f, 11.0f, 4.5f, 1.1f, 2.6f,
        {50.0f, 30.0f, 30.0f, 50.0f, 30.0f, 30.0f}, {60.0f, 28.0f, 3.4f, 740.0f}, 5.6f, 2.9f, 2, 0.7f, 0.65f, "panzer", 2},
    {"Panzer IV H", Nation::Axis, 4, 1942, 135.0f, 10.5f, 4.2f, 1.05f, 2.5f,
        {80.0f, 30.0f, 30.0f, 80.0f, 30.0f, 30.0f}, {85.0f, 34.0f, 4.2f, 750.0f}, 6.0f, 3.0f, 2, 0.75f, 0.7f, "panzer", 3},
    {"Tiger I", Nation::Axis, 5, 1942, 315.0f, 9.5f, 3.4f, 0.9f, 2.1f,
        {100.0f, 80.0f, 80.0f, 110.0f, 82.0f, 82.0f}, {105.0f, 58.0f, 5.4f, 770.0f}, 7.1f, 3.6f, 4, 0.75f, 0.75f, "tiger", 4},
    {"Panther G", Nation::Axis, 6, 1943, 240.0f, 12.5f, 4.6f, 1.05f, 2.4f,
        {150.0f, 45.0f, 40.0f, 110.0f, 45.0f, 45.0f}, {130.0f, 52.0f, 5.2f, 935.0f}, 6.9f, 3.3f, 3, 0.55f, 0.5f, "tiger", 0},
    {"Tiger II", Nation::Axis, 7, 1944, 380.0f, 8.5f, 3.0f, 0.85f, 1.9f,
        {185.0f, 80.0f, 80.0f, 180.0f, 80.0f, 80.0f}, {165.0f, 72.0f, 7.2f, 1000.0f}, 8.3f, 4.0f, 4, 0.9f, 0.95f, "tiger", 1},
    {"Tiger(P)", Nation::Axis, 8, 1942, 320.0f, 9.0f, 3.2f, 0.86f, 2.0f,
        {200.0f, 80.0f, 80.0f, 100.0f, 80.0f, 80.0f}, {115.0f, 62.0f, 5.3f, 800.0f}, 7.1f, 3.6f, 4, 0.78f, 0.75f, "tiger", 2},
    {"Panzer VIII Maus", Nation::Axis, 9, 1944, 430.0f, 5.5f, 2.0f, 0.65f, 1.6f,
        {200.0f, 185.0f, 160.0f, 220.0f, 200.0f, 200.0f}, {205.0f, 95.0f, 10.0f, 900.0f}, 9.0f, 3.7f, 5, 0.85f, 0.9f, "tiger", 3},
    {"Panther Ausf. F", Nation::Axis, 10, 1945, 260.0f, 13.0f, 4.9f, 1.1f, 2.55f,
        {160.0f, 50.0f, 45.0f, 130.0f, 55.0f, 50.0f}, {145.0f, 58.0f, 4.8f, 950.0f}, 6.9f, 3.3f, 3, 0.56f, 0.5f, "tiger", 4},
    {"Panther Ausf. A", Nation::Axis, 11, 1943, 250.0f, 12.5f, 4.6f, 1.05f, 2.4f,
        {150.0f, 45.0f, 40.0f, 110.0f, 45.0f, 45.0f}, {130.0f, 52.0f, 5.2f, 935.0f}, 6.9f, 3.3f, 3, 0.55f, 0.5f, "tiger", 0},
    {"Tiger II Henschel", Nation::Axis, 12, 1944, 400.0f, 9.0f, 3.1f, 0.88f, 2.0f,
        {185.0f, 80.0f, 80.0f, 180.0f, 80.0f, 80.0f}, {175.0f, 76.0f, 6.8f, 1020.0f}, 8.3f, 4.0f, 4, 0.9f, 0.95f, "tiger", 1},
    {"Tiger II 10.5cm", Nation::Axis, 13, 1946, 415.0f, 8.8f, 3.0f, 0.86f, 1.95f,
        {200.0f, 85.0f, 85.0f, 195.0f, 88.0f, 88.0f}, {200.0f, 90.0f, 7.5f, 1050.0f}, 8.3f, 4.0f, 4, 0.9f, 0.95f, "tiger", 2},
    {"E-50 Mittlerer", Nation::Axis, 14, 1947, 380.0f, 13.0f, 4.8f, 1.1f, 2.65f,
        {180.0f, 90.0f, 70.0f, 170.0f, 90.0f, 80.0f}, {190.0f, 80.0f, 5.8f, 1050.0f}, 7.4f, 3.6f, 4, 0.72f, 0.75f, "tiger", 3},
    {"E-75 Standardpanzer", Nation::Axis, 15, 1948, 450.0f, 10.0f, 3.5f, 0.92f, 2.2f,
        {220.0f, 100.0f, 85.0f, 210.0f, 100.0f, 90.0f}, {220.0f, 95.0f, 7.0f, 1100.0f}, 8.4f, 4.0f, 4, 0.82f, 0.9f, "tiger", 4},
    {"E-100 Entwicklung", Nation::Axis, 16, 1949, 520.0f, 7.5f, 2.7f, 0.75f, 1.8f,
        {250.0f, 120.0f, 100.0f, 240.0f, 120.0f, 100.0f}, {250.0f, 130.0f, 9.5f, 1050.0f}, 9.0f, 4.2f, 5, 0.85f, 0.95f, "tiger", 0},

    // ---- The future: main battle tanks into the railgun era ----
    // These share the unlock bits of their nation's tier-16 linehead — one
    // research family, escalating generations. Armour values are composite
    // arrays: hull front/side/rear, then turret front/side/rear.
    // Britain.
    {"Chieftain Mk 5", Nation::Britain, 17, 1966, 560.0f, 12.5f, 5.0f, 1.15f, 2.7f,
        {260.0f, 100.0f, 60.0f, 290.0f, 120.0f, 70.0f}, {280.0f, 150.0f, 8.0f, 1350.0f}, 8.5f, 3.6f, 5, 0.8f, 0.8f, "cruiser", 1},
    {"Challenger 1", Nation::Britain, 18, 1983, 620.0f, 15.0f, 5.5f, 1.25f, 3.0f,
        {320.0f, 120.0f, 70.0f, 400.0f, 160.0f, 80.0f}, {330.0f, 180.0f, 7.4f, 1500.0f}, 8.6f, 3.7f, 5, 0.8f, 0.8f, "cruiser", 2},
    {"Challenger 2", Nation::Britain, 19, 1998, 680.0f, 15.5f, 5.8f, 1.3f, 3.2f,
        {400.0f, 140.0f, 80.0f, 480.0f, 200.0f, 90.0f}, {360.0f, 210.0f, 6.8f, 1650.0f}, 8.6f, 3.7f, 5, 0.82f, 0.82f, "cruiser", 3},
    {"Challenger 3 Blacknight", Nation::Britain, 20, 2040, 850.0f, 17.0f, 6.5f, 1.45f, 3.6f,
        {520.0f, 180.0f, 100.0f, 600.0f, 260.0f, 120.0f}, {780.0f, 420.0f, 9.5f, 2400.0f}, 9.2f, 4.0f, 6, 0.85f, 0.85f, "cruiser", 4},
    // United States.
    {"M60A3 Patton", Nation::UnitedStates, 17, 1966, 540.0f, 13.0f, 5.2f, 1.15f, 2.7f,
        {250.0f, 95.0f, 60.0f, 280.0f, 110.0f, 65.0f}, {270.0f, 145.0f, 8.2f, 1350.0f}, 8.4f, 3.6f, 5, 0.8f, 0.8f, "sherman", 0},
    {"M1 Abrams", Nation::UnitedStates, 18, 1980, 640.0f, 16.5f, 6.0f, 1.35f, 3.3f,
        {350.0f, 130.0f, 70.0f, 420.0f, 180.0f, 85.0f}, {340.0f, 190.0f, 7.2f, 1550.0f}, 8.8f, 3.8f, 5, 0.8f, 0.8f, "sherman", 1},
    {"M1A2 SEP v3", Nation::UnitedStates, 19, 1999, 720.0f, 16.8f, 6.2f, 1.38f, 3.4f,
        {430.0f, 150.0f, 85.0f, 510.0f, 220.0f, 95.0f}, {380.0f, 220.0f, 6.5f, 1700.0f}, 8.8f, 3.8f, 6, 0.82f, 0.82f, "sherman", 2},
    {"M1E3 Thumper", Nation::UnitedStates, 20, 2042, 900.0f, 18.5f, 7.0f, 1.5f, 3.8f,
        {560.0f, 190.0f, 105.0f, 640.0f, 280.0f, 130.0f}, {820.0f, 450.0f, 9.0f, 2500.0f}, 9.4f, 4.1f, 6, 0.85f, 0.85f, "sherman", 3},
    // Soviet Union / Russia.
    {"T-62", Nation::SovietUnion, 17, 1961, 480.0f, 13.5f, 5.0f, 1.2f, 2.8f,
        {220.0f, 100.0f, 60.0f, 240.0f, 120.0f, 70.0f}, {260.0f, 140.0f, 8.4f, 1400.0f}, 6.6f, 3.3f, 5, 0.84f, 0.66f, "kv1", 1},
    {"T-72B", Nation::SovietUnion, 18, 1985, 590.0f, 15.5f, 5.5f, 1.3f, 3.1f,
        {340.0f, 130.0f, 75.0f, 420.0f, 170.0f, 85.0f}, {330.0f, 185.0f, 7.0f, 1600.0f}, 7.0f, 3.4f, 5, 0.84f, 0.66f, "kv1", 2},
    {"T-90M Proryv", Nation::SovietUnion, 19, 2020, 680.0f, 15.8f, 5.8f, 1.34f, 3.3f,
        {420.0f, 150.0f, 85.0f, 500.0f, 210.0f, 95.0f}, {370.0f, 215.0f, 6.4f, 1750.0f}, 7.0f, 3.4f, 6, 0.85f, 0.67f, "kv1", 3},
    {"T-14 Armata RG", Nation::SovietUnion, 20, 2040, 880.0f, 18.0f, 6.8f, 1.5f, 3.7f,
        {550.0f, 185.0f, 100.0f, 630.0f, 270.0f, 125.0f}, {800.0f, 440.0f, 8.8f, 2450.0f}, 8.2f, 4.0f, 6, 0.86f, 0.68f, "kv1", 4},
    // Germany / Axis successor programmes.
    {"Leopard 1A5", Nation::Axis, 17, 1965, 500.0f, 15.0f, 5.5f, 1.25f, 3.0f,
        {180.0f, 80.0f, 50.0f, 200.0f, 90.0f, 55.0f}, {280.0f, 150.0f, 7.8f, 1450.0f}, 7.6f, 3.4f, 5, 0.7f, 0.6f, "panzer", 4},
    {"Leopard 2A4", Nation::Axis, 18, 1985, 620.0f, 16.5f, 6.0f, 1.35f, 3.3f,
        {360.0f, 135.0f, 75.0f, 440.0f, 185.0f, 85.0f}, {350.0f, 195.0f, 7.0f, 1650.0f}, 8.0f, 3.6f, 5, 0.75f, 0.65f, "panzer", 0},
    {"Leopard 2A7V", Nation::Axis, 19, 2020, 710.0f, 16.5f, 6.2f, 1.38f, 3.4f,
        {440.0f, 155.0f, 88.0f, 530.0f, 230.0f, 98.0f}, {390.0f, 225.0f, 6.3f, 1750.0f}, 8.0f, 3.6f, 6, 0.76f, 0.66f, "panzer", 1},
    {"KF-51 Panther RG", Nation::Axis, 20, 2040, 860.0f, 18.5f, 7.0f, 1.52f, 3.9f,
        {540.0f, 180.0f, 100.0f, 620.0f, 265.0f, 125.0f}, {810.0f, 445.0f, 8.6f, 2500.0f}, 8.6f, 3.9f, 6, 0.78f, 0.68f, "panzer", 2},

    // ---- 1930s line starters: four more per nation so every nation opens
    // with six machines. All tier 1 — always unlocked, never consume bits.
    // Britain.
    {"Light Tank Mk VI", Nation::Britain, 1, 1936, 40.0f, 12.5f, 5.0f, 1.3f, 2.8f,
        {10.0f, 8.0f, 8.0f, 10.0f, 8.0f, 8.0f}, {20.0f, 10.0f, 2.4f, 700.0f}, 4.0f, 1.9f, 1, 0.7f, 1.0f, "cruiser", 1},
    {"Matilda I (A11)", Nation::Britain, 1, 1938, 70.0f, 3.6f, 1.8f, 0.7f, 1.9f,
        {60.0f, 55.0f, 50.0f, 60.0f, 55.0f, 50.0f}, {28.0f, 14.0f, 3.0f, 720.0f}, 4.9f, 2.0f, 1, 0.6f, 1.0f, "cruiser", 2},
    {"Cruiser Mk II (A10)", Nation::Britain, 1, 1939, 80.0f, 10.5f, 4.2f, 1.0f, 2.4f,
        {30.0f, 25.0f, 20.0f, 30.0f, 25.0f, 20.0f}, {48.0f, 22.0f, 3.2f, 792.0f}, 5.6f, 2.5f, 1, 0.7f, 1.0f, "cruiser", 0},
    {"Cruiser Mk III (A13)", Nation::Britain, 1, 1939, 72.0f, 13.5f, 5.0f, 1.15f, 2.5f,
        {14.0f, 14.0f, 14.0f, 14.0f, 14.0f, 14.0f}, {45.0f, 22.0f, 3.1f, 790.0f}, 6.0f, 2.5f, 1, 0.7f, 1.0f, "cruiser", 3},
    // United States.
    {"M1 Combat Car", Nation::UnitedStates, 1, 1935, 45.0f, 12.0f, 5.0f, 1.25f, 2.7f,
        {12.0f, 10.0f, 10.0f, 12.0f, 10.0f, 10.0f}, {25.0f, 12.0f, 2.5f, 710.0f}, 4.1f, 1.9f, 1, 0.7f, 1.0f, "sherman", 1},
    {"M2A2 Light", Nation::UnitedStates, 1, 1935, 48.0f, 11.5f, 4.8f, 1.2f, 2.6f,
        {15.0f, 12.0f, 12.0f, 15.0f, 12.0f, 12.0f}, {28.0f, 13.0f, 2.6f, 715.0f}, 4.2f, 2.0f, 1, 0.7f, 1.0f, "sherman", 2},
    {"M2 Medium", Nation::UnitedStates, 1, 1939, 85.0f, 8.5f, 3.5f, 0.95f, 2.2f,
        {32.0f, 28.0f, 25.0f, 32.0f, 28.0f, 25.0f}, {52.0f, 24.0f, 3.5f, 740.0f}, 5.4f, 2.6f, 1, 0.7f, 1.0f, "sherman", 3},
    {"T2 Medium", Nation::UnitedStates, 1, 1934, 62.0f, 7.5f, 3.2f, 0.9f, 2.1f,
        {22.0f, 18.0f, 16.0f, 22.0f, 18.0f, 16.0f}, {40.0f, 18.0f, 3.2f, 720.0f}, 5.2f, 2.4f, 1, 0.7f, 1.0f, "sherman", 4},
    // Soviet Union.
    {"BT-5", Nation::SovietUnion, 1, 1935, 68.0f, 16.5f, 6.2f, 1.3f, 2.8f,
        {20.0f, 13.0f, 13.0f, 18.0f, 13.0f, 13.0f}, {48.0f, 23.0f, 3.0f, 755.0f}, 5.6f, 2.5f, 1, 0.55f, 0.7f, "kv1", 2},
    {"BT-2", Nation::SovietUnion, 1, 1932, 55.0f, 15.5f, 6.0f, 1.25f, 2.7f,
        {13.0f, 10.0f, 10.0f, 13.0f, 10.0f, 10.0f}, {42.0f, 20.0f, 2.8f, 745.0f}, 5.5f, 2.4f, 1, 0.55f, 0.7f, "kv1", 3},
    {"T-28", Nation::SovietUnion, 1, 1933, 110.0f, 8.5f, 3.5f, 0.9f, 2.2f,
        {30.0f, 25.0f, 20.0f, 30.0f, 25.0f, 20.0f}, {58.0f, 26.0f, 3.6f, 740.0f}, 7.4f, 2.9f, 2, 0.6f, 0.8f, "kv1", 4},
    {"T-35", Nation::SovietUnion, 1, 1935, 135.0f, 6.5f, 2.8f, 0.8f, 2.0f,
        {35.0f, 28.0f, 22.0f, 35.0f, 28.0f, 22.0f}, {62.0f, 27.0f, 3.8f, 735.0f}, 9.7f, 3.2f, 2, 0.6f, 0.8f, "kv2", 1},
    // Axis.
    {"Panzer II C", Nation::Axis, 1, 1937, 58.0f, 11.0f, 4.6f, 1.2f, 2.6f,
        {14.0f, 14.0f, 10.0f, 14.0f, 14.0f, 10.0f}, {25.0f, 14.0f, 2.4f, 720.0f}, 4.8f, 2.1f, 1, 0.55f, 0.8f, "panzer", 2},
    {"Panzer 38(t)", Nation::Axis, 1, 1939, 75.0f, 9.8f, 3.6f, 1.0f, 2.5f,
        {25.0f, 18.0f, 16.0f, 25.0f, 18.0f, 16.0f}, {42.0f, 22.0f, 3.2f, 750.0f}, 4.6f, 2.2f, 1, 0.7f, 1.0f, "panzer", 3},
    {"Panzer III E", Nation::Axis, 1, 1939, 85.0f, 10.5f, 4.2f, 1.05f, 2.5f,
        {30.0f, 20.0f, 15.0f, 30.0f, 20.0f, 15.0f}, {48.0f, 24.0f, 3.4f, 755.0f}, 5.5f, 2.5f, 1, 0.7f, 1.0f, "panzer", 4},
    {"Panzer IV B", Nation::Axis, 1, 1938, 88.0f, 9.5f, 3.8f, 1.0f, 2.4f,
        {30.0f, 22.0f, 16.0f, 30.0f, 22.0f, 16.0f}, {50.0f, 26.0f, 3.6f, 720.0f}, 5.9f, 2.8f, 1, 0.7f, 1.0f, "panzer", 0},

    // ---- Premium machines: Red Diamonds only, never researchable. ----
    {"Cromwell VI Eagle", Nation::Britain, 5, 1944, 155.0f, 15.5f, 5.8f, 1.25f, 3.0f,
        {80.0f, 45.0f, 34.0f, 78.0f, 58.0f, 45.0f}, {95.0f, 36.0f, 4.0f, 780.0f}, 6.4f, 2.9f, 2, 0.65f, 1.0f, "cruiser", 5},
    {"M4A3E2 Jumbo Cobra", Nation::UnitedStates, 5, 1944, 220.0f, 9.5f, 3.8f, 1.0f, 2.3f,
        {120.0f, 76.0f, 51.0f, 178.0f, 89.0f, 63.0f}, {105.0f, 40.0f, 4.6f, 800.0f}, 6.5f, 3.0f, 3, 0.7f, 1.0f, "sherman", 5},
    {"KV-1E Red Banner", Nation::SovietUnion, 4, 1941, 275.0f, 8.0f, 3.2f, 0.9f, 2.2f,
        {105.0f, 90.0f, 80.0f, 105.0f, 90.0f, 80.0f}, {72.0f, 32.0f, 4.2f, 690.0f}, 6.8f, 3.3f, 3, 0.85f, 0.6f, "kv1", 5},
    {"Panther D Nightcat", Nation::Axis, 6, 1943, 250.0f, 12.5f, 4.5f, 1.1f, 2.8f,
        {100.0f, 60.0f, 40.0f, 120.0f, 60.0f, 45.0f}, {135.0f, 48.0f, 5.2f, 790.0f}, 6.9f, 3.0f, 3, 0.8f, 0.7f, "panther", 1},
};


constexpr int kTankSpecCount = static_cast<int>(sizeof(kTankSpecs)/sizeof(kTankSpecs[0]));
static_assert(kTankSpecCount == 104, "68 classic plus 16 future plus 16 interwar starters plus 4 premiums");

// ---- Tank tree topology: the same six-line convergence as the aircraft. ----
constexpr float kTankTreeLane[kTankSpecCount] = {0.00f,1.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,0.00f,1.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,0.00f,1.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,0.00f,1.00f,0.00f,1.00f,2.50f,4.50f,0.00f,1.00f,2.50f,4.50f,0.00f,1.75f,4.50f,0.75f,3.10f,1.25f,3.00f,1.50f,3.00f,1.75f,2.75f,1.50f,3.00f,1.75f,2.75f,1.50f,3.00f,1.75f,2.75f,1.50f,3.00f,1.75f,2.75f,2.00f,3.00f,4.00f,5.00f,2.00f,3.00f,4.00f,5.00f,2.00f,3.00f,4.00f,5.00f,2.00f,3.00f,4.00f,5.00f,0.00f,0.00f,0.00f,0.00f};
constexpr signed char kTankTreeRank[kTankSpecCount] = {0,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,0,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,0,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,0,0,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,6,6,7,7,6,6,7,7,6,6,7,7,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,-1,-1,-1,-1};
constexpr signed char kTankTreeParent1[kTankSpecCount] = {-1,-1,0,1,84,86,2,3,4,5,6,7,9,10,11,13,14,-1,-1,17,18,88,90,19,20,21,22,23,24,26,27,28,30,31,-1,-1,34,35,92,94,36,37,38,39,40,41,43,44,45,47,48,-1,-1,51,52,96,98,53,54,55,56,57,58,60,61,62,64,65,15,16,68,69,32,33,72,73,49,50,76,77,66,67,80,81,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
constexpr signed char kTankTreeParent2[kTankSpecCount] = {-1,-1,-1,-1,85,87,-1,-1,-1,-1,-1,8,-1,-1,12,-1,-1,-1,-1,-1,-1,89,91,-1,-1,-1,-1,-1,25,-1,-1,29,-1,-1,-1,-1,-1,-1,93,95,-1,-1,-1,-1,-1,42,-1,-1,46,-1,-1,-1,-1,-1,-1,97,99,-1,-1,-1,-1,-1,59,-1,-1,63,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};

constexpr int kNationTankTreeSize = 25;
inline int GetNationTankTreeIndices(Nation nation, int* out)
{
    int count = 0;
    int starters[6];
    int sc = 0;
    int others[19];
    int oc = 0;
    for (int i = 0; i < kTankSpecCount; ++i)
    {
        if (kTankSpecs[i].nation != nation) continue;
        if (kTankTreeRank[i] < 0) continue;   // premiums never join the tree
        if (kTankSpecs[i].tier == 1 && sc < 6) starters[sc++] = i;
        else if (oc < 19) others[oc++] = i;
    }
    for (int i = 0; i < oc; ++i) out[count++] = others[i];
    for (int i = 0; i < sc; ++i) out[count++] = starters[i];
    return count;
}

// Tank research follows the same War Thunder rule as aircraft: at least one
// parent machine must already be unlocked.
inline bool CanResearchTank(int specIndex, unsigned long long tankMask)
{
    if (specIndex < 0 || specIndex >= kTankSpecCount) return false;
    int pa = kTankTreeParent1[specIndex];
    int pb = kTankTreeParent2[specIndex];
    if (pa < 0 && pb < 0) return true;
    if (pa >= 0 && IsTankUnlocked(pa, tankMask)) return true;
    if (pb >= 0 && IsTankUnlocked(pb, tankMask)) return true;
    return false;
}




struct Tank
{
    uint8_t netId = 0;          // 0 = offline/AI — positive identifies a human owner
    bool remoteControlled = false;  // state arrives over the wire; don't locally simulate damage
    bool wreckCounted = false;
    int lives = 3;
    int mpKills = 0;
    Vector3 position = {0.0f, 0.0f, 0.0f};
    float hullYaw = 0.0f;
    float turretYaw = 0.0f;   // world-frame turret facing
    float gunElevation = 0.0f;
    float speed = 0.0f;       // signed: negative is reverse
    float trackScroll = 0.0f; // odometer for animated track pads
    float trackScrollL = 0.0f; // left belt odometer — UV scroll driver
    float trackScrollR = 0.0f; // right belt odometer
    float prevHullYaw = 0.0f;  // for the per-side steering differential
    float aimYaw = 0.0f;      // where the player wants the gun — the turret chases it
    float aimElevation = 0.0f;
    float mgTimer = 0.0f;     // machine-gun cyclic rate timer
    int breachMask = 0;       // bit per face already holed: 1 front, 2 side, 4 rear, 8 turret
    float hitpoints = 100.0f;
    float reloadTimer = 0.0f;
    float burning = 0.0f;     // engine/ammo fire intensity, damage over time
    float trackDamage = 0.0f; // >0: immobilised while the crew repairs
    bool wreck = false;
    bool player = false;
    bool active = true;
    int id = 0;
    int faction = 0;
    int specIndex = 0;
    int shellType = 0;   // TankShellType
    int lastHitByPlayer = 0;  // frames since the player hit this tank (assist logic reuse)
    int criticallyDamagedBy = -1;
    bool criticalDamage = false;
    float aiFireTimer = 0.0f;
    float aiWobble = 0.0f;
    float smokeAccumulator = 0.0f;
    float stuckTimer = 0.0f;    // time spent wanting to move but not moving
    float reverseTimer = 0.0f;  // >0: backing out of whatever wedged us
    float avoidHold = 0.0f;     // >0: keep steering the committed avoidance side
    float avoidDir = 1.0f;
    int flankSide = 0;          // 0: direct pursuit, ±1: swinging around the village
    float gunDamage = 0.0f;     // 0: gun fine, 1: gun knocked out entirely
    float spottedTimer = 0.0f;  // >0: visible to the player's faction right now
    int penHits = 0;            // penetrating hits taken — RRW counts these
    int acquireTargetId = -1;   // AI: which target it is laying onto
    float acquireTime = 0.0f;   // AI: how long that target has been tracked
    float acquireNeed = 1.8f;   // AI: how long tracking takes before the shot
    int crew = 5;               // crewmen still fighting — below 3 the machine is useless
    // Thunder-metal upgrades, 0-3 per line. Only the player invests; enemy
    // machines roll stock — which is exactly why a maxed machine crushes them.
    unsigned char upArmor = 0;
    unsigned char upShells = 0;
    unsigned char upCrew = 0;
    unsigned char upCamo = 0;
};


struct TankShell
{
    uint8_t ownerNetId = 0;
    int shellType = 0;
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 origin = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float penetration = 0.0f;
    float damage = 0.0f;
    int ownerId = -1;
    int faction = 0;
    float life = 6.0f;
    bool active = true;
    float debugClosest = 1e9f;
};



// --- Shell types ---
// Every gun carries three natures of shell, selectable in battle:
//   AP   — the standard armour-piercing shot, balanced.
//   APCR — a hard-core subcalibre shot: much higher penetration but less
//          post-penetration damage, and it flies faster and flatter.
//   HE   — a thin-skinned explosive shell: poor penetration but heavy damage
//          when it does get in, with a strong chance of starting fires.
enum class TankShellType
{
    AP = 0,
    APCR = 1,
    HE = 2
};



// Result of one armour-penetration roll, for feedback and hit effects.
enum class TankPenResult
{
    Ricochet,
    Penetration,
    TrackHit,
    AmmoRack
};


// Resolve a shell strike against a tank's historically accurate armour layout.
// The face is chosen from the impact direction in the hull/turret frame, slope
// is already baked into the spec values, and obliquity of the actual impact
// increases effective protection. Weak spots are modelled honestly: lower
// glacis hits defeat frontal armour more easily, rear penetrations set engine
// fires, side penetrations can reach the ammunition, and very low side hits
// break tracks instead of hurting the hull.
// The armour a shell actually faces at a given impact, shared by live hits and
// by the player's penetration indicator so the colour it shows is honest.
struct TankArmorProfile
{
    float effectiveArmor = 0.0f;
    bool turretHit = false;
    bool sideHit = false;
    bool rearHit = false;
    bool frontHit = false;
    bool trackZone = false;
};


// Post-mortem shot analysis for the kill banner: what face the shell struck,
// what it faced, and what finished the machine.
struct TankKillAnalysis
{
    float timer = 0.0f;
    int shellType = 0;
    float penetration = 0.0f;
    float armor = 0.0f;
    int faceBit = 0;
    const char* cause = "";
    char targetName[48] = "";
    Vector3 muzzle = {0.0f, 0.0f, 0.0f};
    Vector3 impact = {0.0f, 0.0f, 0.0f};
};


// --- Tank battlefield obstacles ---
// The armour battle is fought in a village: buildings form a loose labyrinth
// of lanes, low walls give hull-down cover, and tree clusters break up the
// fields. Buildings block shells fully; walls block low shots.
struct TankObstacle
{
    float x = 0.0f;
    float z = 0.0f;
    float w = 0.0f;   // x extent
    float d = 0.0f;   // z extent
    float h = 0.0f;   // height
    int kind = 0;     // 0 house, 1 wall, 2 grove, 3 ruin, 4 hedgehog, 5 wreck, 6 haystack, 10-14 buildings
};


// Visual identity per model: what makes a Tiger a Tiger and a T-34 a T-34.
struct TankVisuals
{
    float barrelLength;   // as a fraction of hull length
    float barrelRadius;   // metres — the long 88 and the 122 are fat tubes
    bool muzzleBrake;
    bool sideSkirts;      // Schurzen plates
    bool slopedGlacis;    // T-34/Panther/IS family wedge nose
    bool bigTurret;       // Tiger/KV/Churchill box turret
    float turretForward;  // turret offset along the hull, negative is rearwards
    float camoAmount;     // 0 plain, 1 heavy disruptive blotches
};


// Real-vehicle models: hull/turret OBJ pairs processed offline from the CC-BY
// scan pack. Each spec maps to the closest available silhouette; missing
// machines reuse their faction's models, exactly like shared hull production.
struct TankModelAsset
{
    Model hull{};
    Model turret{};
    Vector3 pivot{};       // turret ring centre in hull model space
    float hullWidth = 0.0f;
    float modelLength = 1.0f;
    float groundClearance = 0.0f;
    // Measured deck heights in model units (robust percentiles so outlier
    // antenna/spike vertices can't drag them upwards). Fittings sit on these.
    float hullRoof = 1.6f;
    float turretTop = 1.0f;
    // Track geometry measured from the hull mesh itself at load time, in model
    // units: the animated running gear aligns itself to the scan's own tracks
    // exactly instead of guessing proportions from the spec sheet.
    float trackCenterX = 0.0f;   // lateral centre of the track run (half-width side)
    float trackOuterX = 0.0f;    // outer face of the track — pads must cover past this
    float trackZHalf = 0.0f;     // half-length of the track run
    float trackYBottom = 0.0f;   // bottom of the track loop (ground contact)
    float trackYTop = 0.0f;      // top of the track loop
    bool trackMeasured = false;
    float padPitch = 0.28f;  // scan-meters of track per tread texture repeat
    bool loaded = false;
    bool attempted = false;
};


struct LanPeer
{
    sockaddr_in address = {};
    uint8_t netId = 0;
    int specIndex = 0;
    double lastHeard = 0.0;
    bool connected = false;
    bool isDev = false;        // synced from profile is_dev / role
    std::string role;          // synced from profile role
};


struct LanSession
{
    SocketHandle socketFd = kInvalidSocket;
    bool active = false;
    bool isHost = false;
    uint8_t localNetId = 1;
    int localSpecIndex = 0;
    bool aiEnabled = true;
    bool startRequested = false;
    bool inLobby = true;
    std::string joinAddress;
    std::vector<LanPeer> peers;  // host: every client; client: index 0 is the host
    LanLobbyPacket lastLobby;
    bool joined = false;
    bool battleStarted = false;
    char statusLine[96] = "";
    char joinBuffer[40] = "";
    int joinLength = 0;
    // Into-multiplayer-battle autodiscovery state.
    bool tankMode = false;        // this session is a tank battle, not aircraft
    bool ffaMode = true;          // free-for-all vs team battle
    float discoveryTimer = 0.0f;  // listening window before deciding to host
    float beaconTimer = 0.0f;     // host lobby-beacon heartbeat
    float stateTimer = 0.0f;      // tank-state broadcast throttle
    bool discoveryDone = false;
    uint32_t hostToken = 0;       // random identity of this instance when hosting
    sockaddr_in hostAddress = {};
    double lastHeard = 0.0;
};


enum class GameScreen
{
    Login,
    Tutorial,
    NationSelect,
    TechTree,
    TankSelect,
    TankLobby,
    Debrief,
    Combat,
    LanLobby
};


// Game version displayed on menus.
constexpr const char* kGameVersion = WC_VERSION_TAG;

// In-game update check: fire-and-forget probe of the release mirror, then
// poll UpdateCheckStatus — 0 checking/unreachable, 1 current, 2 outdated.
void StartUpdateCheck();
int UpdateCheckStatus(std::string& remoteVersionOut);

// Tutorial screen drawing.
void DrawTutorialScreen(int screenWidth, int screenHeight, const std::string& callsign);


// ---------------------------------------------------------------------------
// Internationalisation interception: every DrawText/MeasureText in game code
// routes through the translation layer. The parentheses-trick (DrawText)(...)
// still reaches raylib directly where needed (inside i18n.cpp itself).
// raylib.h is included above, so the macros never touch the library header.
// ---------------------------------------------------------------------------
#include "i18n.h"
// The variadic tail forwards the colour argument verbatim: brace-initialised
// colours like Color{205, 210, 195, 220} contain commas that naive fixed-arity
// macros would misread as argument separators. After substitution the tokens
// form a plain C++ call, where braces need no protection.
#define DrawText(text, posX, posY, fontSize, ...) WcDrawTextImpl((text), (posX), (posY), (fontSize), __VA_ARGS__)
#define MeasureText(text, fontSize) WcMeasureTextImpl((text), (fontSize))
