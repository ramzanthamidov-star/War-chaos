#include "../shared/gamedata.h"
#ifndef _WIN32
#include <ifaddrs.h>
#include <net/if.h>
#endif

LanSession* gLanSession = nullptr;


bool LanOpenSocket(LanSession& lan, bool host)
{
    lan.socketFd = socket(AF_INET, SOCK_DGRAM, 0);
    if (lan.socketFd == kInvalidSocket) return false;

#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(lan.socketFd, FIONBIO, &nonBlocking);
#else
    int flags = fcntl(lan.socketFd, F_GETFL, 0);
    fcntl(lan.socketFd, F_SETFL, flags | O_NONBLOCK);
#endif

    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = INADDR_ANY;
    local.sin_port = htons(host ? kLanPort : 0);
    if (bind(lan.socketFd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0)
    {
        CloseSocket(lan.socketFd);
        lan.socketFd = kInvalidSocket;
        return false;
    }
    lan.isHost = host;
    lan.active = true;
    lan.localNetId = host ? 1 : 0;
    return true;
}



void LanClose(LanSession& lan)
{
    if (lan.socketFd != kInvalidSocket) CloseSocket(lan.socketFd);
    lan.socketFd = kInvalidSocket;
    lan.active = false;
    lan.peers.clear();
}



void LanSendPacket(LanSession& lan, const void* packet, size_t size, const sockaddr_in& target)
{
    if (lan.socketFd == kInvalidSocket) return;
    sendto(lan.socketFd, reinterpret_cast<const char*>(packet), static_cast<int>(size), 0, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
}



// Host helper: send a packet to every connected client.
void LanBroadcastToClients(LanSession& lan, const void* packet, size_t size)
{
    for (const LanPeer& peer : lan.peers)
    {
        if (peer.connected) LanSendPacket(lan, packet, size, peer.address);
    }
}



// Stamp the sender's owner/developer identity onto a join packet so every peer
// can render the golden #OWNER badge. isDev is the single source of truth
// (it already covers is_dev, role=="owner" and the owner's user id); the role
// string rides along for display/debug purposes.
void LanFillJoinIdentity(LanJoinPacket& join)
{
    join.isDev = IsOwnerAccount() ? 1 : 0;
    strncpy(join.role, gCloudRole.c_str(), sizeof(join.role) - 1);
    join.role[sizeof(join.role) - 1] = '\0';
}



// True when a remote peer should wear the golden #OWNER badge.
bool LanPeerIsOwner(const LanPeer& peer)
{
    return peer.isDev != 0 || peer.role == "owner";
}



sockaddr_in LanMakeAddress(const std::string& ip, int port)
{
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = inet_addr(ip.c_str());
    return address;
}



// Report a hit on a network-owned aircraft so its owner can apply the damage
// authoritatively. Clients always report to the host; the host either applies
// it to an AI victim or relays it to the owning client.
void LanReportHit(LanSession& lan, const Aircraft& victim, int part, float damage, Vector3 hitPosition, AircraftDamageSource source)
{
    if (!lan.active || !victim.remoteControlled) return;
    LanHitPacket packet;
    packet.victimNetId = victim.netId;
    packet.part = part;
    packet.damage = damage;
    packet.hx = hitPosition.x; packet.hy = hitPosition.y; packet.hz = hitPosition.z;
    packet.damageSource = static_cast<uint8_t>(source);

    if (lan.isHost)
    {
        for (const LanPeer& peer : lan.peers)
        {
            if (peer.connected && peer.netId == victim.netId)
            {
                LanSendPacket(lan, &packet, sizeof(packet), peer.address);
                return;
            }
        }
    }
    else if (!lan.peers.empty())
    {
        LanSendPacket(lan, &packet, sizeof(packet), lan.peers[0].address);
    }
}



// ---------------------------------------------------------------------------
// LAN lobby UI. One screen serves both roles: hosts see the player list, an AI
// toggle and a start button; clients see the join form and then a waiting room.
// ---------------------------------------------------------------------------
Rectangle GetLanHostButtonRect(int screenWidth, int screenHeight)
{
    return {screenWidth*0.5f - 320.0f, screenHeight*0.42f, 300.0f, 64.0f};
}



Rectangle GetLanJoinButtonRect(int screenWidth, int screenHeight)
{
    return {screenWidth*0.5f + 20.0f, screenHeight*0.42f, 300.0f, 64.0f};
}



Rectangle GetLanStartButtonRect(int screenWidth, int screenHeight)
{
    return {screenWidth*0.5f - 160.0f, screenHeight*0.76f, 320.0f, 54.0f};
}



Rectangle GetLanAiToggleRect(int screenWidth, int screenHeight)
{
    return {screenWidth*0.5f - 160.0f, screenHeight*0.68f, 320.0f, 40.0f};
}




// Multiplayer battle setup: every human on the runway with staggered parking
// spots. Co-op puts all pilots in faction 0 against host-owned AI; without AI
// it is a free-for-all where each pilot's faction is their network id.
void SetupLanBattle(std::vector<Aircraft>& aircraft, LanSession& lan, int playerSpecIndex)
{
    aircraft.clear();
    aircraft.reserve(kMaxLanAircraft);
    bool coop = lan.aiEnabled;
    int myFaction = coop ? 0 : lan.localNetId;

    Aircraft player;
    float laneX = -8.0f + static_cast<float>(lan.localNetId%3)*8.0f;
    float laneZ = 750.0f - static_cast<float>(lan.localNetId%6)*42.0f;
    ResetAircraft(player, {laneX, 1.15f, laneZ}, 0.0f, true, 0, myFaction, playerSpecIndex);
    player.grounded = true;
    player.velocity = {0.0f, 0.0f, 0.0f};
    player.throttle = 0.0f;
    player.controls.throttle = 0.0f;
    player.netId = lan.localNetId;
    aircraft.push_back(player);

    if (lan.isHost && coop)
    {
        for (int i = 0; i < kEnemyCount; ++i)
        {
            Aircraft enemy;
            int enemySpecIndex = PickOpponentSpec(playerSpecIndex, i);
            ResetAircraft(enemy, {2400.0f + i*38.0f, 1.15f, -4200.0f - i*52.0f}, PI, false, 20 + i, 1, enemySpecIndex);
            enemy.grounded = true;
            enemy.velocity = {0.0f, 0.0f, 0.0f};
            enemy.throttle = 0.0f;
            enemy.controls.throttle = 0.0f;
            enemy.shellType = ShellType::AP;
            enemy.netId = static_cast<uint8_t>(100 + i);
            aircraft.push_back(enemy);
        }
    }
}



// ---------------------------------------------------------------------------
// INTO MULTIPLAYER BATTLE — one-button LAN autodiscovery for tank battles.
// Everyone binds the well-known port with reuse flags and broadcast enabled.
// A host heartbeats its lobby onto the LAN broadcast address; a new clicker
// listens briefly — hearing a beacon means join, silence means become host.
// ---------------------------------------------------------------------------

bool LanOpenBroadcastSocket(LanSession& lan)
{
    lan.socketFd = socket(AF_INET, SOCK_DGRAM, 0);
    if (lan.socketFd == kInvalidSocket) return false;

    int one = 1;
    setsockopt(lan.socketFd, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&one), sizeof(one));
#ifdef SO_REUSEPORT
    setsockopt(lan.socketFd, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&one), sizeof(one));
#endif
    setsockopt(lan.socketFd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));

#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(lan.socketFd, FIONBIO, &nonBlocking);
#else
    int flags = fcntl(lan.socketFd, F_GETFL, 0);
    fcntl(lan.socketFd, F_SETFL, flags | O_NONBLOCK);
#endif

    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = INADDR_ANY;
    local.sin_port = htons(kLanPort);
    if (bind(lan.socketFd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0)
    {
        CloseSocket(lan.socketFd);
        lan.socketFd = kInvalidSocket;
        return false;
    }
    lan.active = true;
    lan.tankMode = true;
    lan.hostToken = static_cast<uint32_t>(GetRandomValue(1, 0x7FFFFFFF));
    return true;
}



sockaddr_in LanBroadcastAddress()
{
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(kLanPort);
    address.sin_addr.s_addr = INADDR_BROADCAST;   // 255.255.255.255 — reaches the whole LAN segment
    return address;
}



// Host side: heartbeat the lobby roster so anyone clicking the button finds
// it within half a second, no addresses typed anywhere.
void LanSendLobbyBeacon(LanSession& lan)
{
    if (!lan.active || lan.socketFd == kInvalidSocket) return;
    LanLobbyPacket beacon = lan.lastLobby;
    beacon.type = static_cast<uint8_t>(LanPacketType::Lobby);
    LanSendBroadcast(lan, &beacon, static_cast<int>(sizeof(beacon)));
}



// Broadcast own tank state to every peer at once — LAN broadcast means no
// host relay, no per-peer loops.

// Every active non-loopback interface's broadcast address — 255.255.255.255
// alone neither loops back on macOS nor reliably leaves multi-homed machines.
static std::vector<sockaddr_in> LanBroadcastTargets()
{
    std::vector<sockaddr_in> targets;
    sockaddr_in fallback = LanBroadcastAddress();
    targets.push_back(fallback);
#ifndef _WIN32
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0)
    {
        for (ifaddrs* itf = list; itf != nullptr; itf = itf->ifa_next)
        {
            if (itf->ifa_addr == nullptr || itf->ifa_broadaddr == nullptr) continue;
            if (itf->ifa_addr->sa_family != AF_INET) continue;
            if ((itf->ifa_flags & IFF_UP) == 0 || (itf->ifa_flags & IFF_LOOPBACK) != 0) continue;
            sockaddr_in bc = *reinterpret_cast<sockaddr_in*>(itf->ifa_broadaddr);
            bc.sin_port = htons(kLanPort);
            bool dup = false;
            for (const sockaddr_in& t : targets)
                if (t.sin_addr.s_addr == bc.sin_addr.s_addr) dup = true;
            if (!dup) targets.push_back(bc);
        }
        freeifaddrs(list);
    }
#endif
    return targets;
}

void LanSendBroadcast(LanSession& lan, const void* packet, int size)
{
    for (const sockaddr_in& bc : LanBroadcastTargets())
        LanSendPacket(lan, packet, size, bc);
}

void LanBroadcastTankState(LanSession& lan, const LanTankStatePacket& packet)
{
    if (!lan.active || lan.socketFd == kInvalidSocket) return;
    LanSendBroadcast(lan, &packet, static_cast<int>(sizeof(packet)));
}



void LanBroadcastTankFire(LanSession& lan, const LanTankFirePacket& packet)
{
    if (!lan.active || lan.socketFd == kInvalidSocket) return;
    LanSendBroadcast(lan, &packet, static_cast<int>(sizeof(packet)));
}



void LanBroadcastTankHit(LanSession& lan, const LanTankHitPacket& packet)
{
    if (!lan.active || lan.socketFd == kInvalidSocket) return;
    LanSendBroadcast(lan, &packet, static_cast<int>(sizeof(packet)));
}

// Hit-report queue: the sim reports without knowing the session; the main
// loop flushes the queue onto the wire once per frame.
static std::vector<LanTankHitPacket> g_tankHitQueue;

void LanQueueTankHit(uint8_t victim, uint8_t shooter, float damage, Vector3 pos)
{
    LanTankHitPacket packet;
    packet.victimNetId = victim;
    packet.shooterNetId = shooter;
    packet.damage = damage;
    packet.hx = pos.x; packet.hy = pos.y; packet.hz = pos.z;
    g_tankHitQueue.push_back(packet);
}

void LanFlushTankHits(LanSession& lan)
{
    for (const LanTankHitPacket& packet : g_tankHitQueue)
        LanBroadcastTankHit(lan, packet);
    g_tankHitQueue.clear();
}
