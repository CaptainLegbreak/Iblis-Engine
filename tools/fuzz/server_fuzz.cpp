// The game server's packet fuzzer (docs/SECURITY.md, F5): what a client can make the server do with packets it may
// send. A server game is made as the replay cases make one (tools/replay/cases.cpp, included below for its set-up),
// a player joins it with a character of each class in turn, a few monsters are spawned by it, and then packets are
// sent to the server as a client's arrive:
//   - the in-game packets (0x01-0x65), each with the length D2Net lets through (ganClientPacketSizes, and the chat
//     packets' strings), through the server's packet handler (D2GAME_PACKET_Handler), with the game's frames run
//     between them (GAME_UpdateProgress);
//   - the system packets a joined client sends outside its unit (0x6B join act, 0x6C a save file's part, 0x6D ping,
//     0x70), through CCMD_ProcessClientSystemMessage. Making, listing, joining and leaving games are the realm's
//     (Crossroads) and are left out.
// The server's answers go to the local client (the fuzzer's game is single player's), whose queues are emptied after
// each packet, as a client reads them.
// The packets' fields are drawn from values that reach the server's code paths: the GUIDs of the game's units (the
// player, its items, the monsters), unit types, small numbers, the player's coordinates, and edge values (0, -1,
// 0x7FFFFFFF, 0xFFFF ...). A packet the handler refuses (a non-zero result, which 1.14d's ProcessClientMessage
// ignores: the client stays) is marked "refused" in a report. The run goes on with the same player, in a new game
// for each 2,000 packets, with the next class.
//
// A second player is in the game (for trade and party packets), and a fifth of the packets come from him. A crash, an
// assertion or a halt (the server stopping: FOG_DisplayAssert, FOG_DisplayHalt, exit) is reported with the run's
// seed and the packets that led to it, oldest first, each as "client 1" (the player) or "client 2" (the second);
// `--replay FILE` sends a saved run's packets again.
//
// The server's security fixes (docs/SECURITY.md) are on, as on a server online; --stock turns them off (1.14d's
// server).
//
//     fuzz_server --mpq PATH... [--seed N] [--packets N] [--only 0xNN] [--skip 0xNN,...] [--log FILE] [--replay FILE]
//                 [--stock] [--verbose]
#define main iblis_replay_cases_main
#include "../replay/cases.cpp"
#undef main

#include <cctype>
#include <csignal>
#include <cstdlib>
#include <deque>
#include <unistd.h>

int __fastcall D2GAME_PACKET_Handler(D2GameStrc* pGame, D2UnitStrc* pUnit, unsigned char* pPacket, int nSize);
void __fastcall CCMD_ProcessClientSystemMessage(void* pData, int nSize);
D2UnitStrc* __stdcall INVENTORY_GetFirstItem(D2InventoryStrc* pInventory);
D2UnitStrc* __stdcall INVENTORY_GetNextItem(D2UnitStrc* pItem);
D2UnitStrc* __fastcall SUNIT_GetNextUnitFromList(D2UnitStrc* pUnit);
D2UnitStrc* __stdcall CLIENTS_GetPlayerFromClient(D2ClientStrc* pClient, int bIgnoreDeath);
extern int ganClientPacketSizes[113];
extern "C" int gnIblisSecurityFixes;   // engine/platform/Security.cpp
int __stdcall CLIENT_DequeueGamePacket(unsigned char* pBuffer, unsigned int nBufferSize);
int __stdcall CLIENT_DequeueSystemPacket(unsigned char* pBuffer, unsigned int nBufferSize);

namespace fuzz
{
struct Packet
{
    int nClientId;
    std::vector<unsigned char> aData;
    bool bKicked;
};

unsigned long long gnState = 1;
unsigned int Next()
{
    gnState = gnState * 6364136223846793005ull + 1442695040888963407ull;
    return (unsigned int)(gnState >> 33);
}

std::deque<Packet> gaRecent;       // the last packets sent, for the report
unsigned long long ganSent[256], ganKicked[256];   // by header, for the summary
bool gbVerbose = false;
unsigned long long gnSeed = 1;
const char* gszReplay = nullptr;
unsigned long long gnSent = 0;
const char* gszLog = "fuzz_crash.txt";
bool gbReported = false;
int gnWorldClass = 0, gbWorldOutside = 0;   // the game the last packets went to, for the report
unsigned int gnWorldSeed = 0;               // its seed (a replay's, when given)

void Report(const char* szWhat)
{
    if (gbReported)
        return;
    gbReported = true;
    FILE* f = fopen(gszLog, "w");
    for (FILE* p : {stdout, f})
    {
        if (!p)
            continue;
        fprintf(p, "fuzz: %s after %llu packets (seed %llu); the game's %zu packets, oldest first:\n", szWhat, gnSent, gnSeed,
                gaRecent.size());
        fprintf(p, "world class %d %s seed %u\n", gnWorldClass, gbWorldOutside ? "outside" : "town", gnWorldSeed);
        for (const Packet& t : gaRecent)
        {
            fprintf(p, "client %d", t.nClientId);
            for (unsigned char c : t.aData)
                fprintf(p, " %02X", c);
            fprintf(p, t.bKicked ? " refused\n" : "\n");
        }
        fflush(p);
    }
    if (f)
        fclose(f);
}

void OnSignal(int nSignal)
{
    Report(nSignal == SIGSEGV ? "SIGSEGV" : nSignal == SIGFPE ? "SIGFPE" : nSignal == SIGABRT ? "SIGABRT" : nSignal == SIGBUS ? "SIGBUS" : "SIGILL");
    _exit(3);
}

void OnExit()
{
    Report("the server stopped (an assertion or a halt: exit)");
}

struct World
{
    D2GameStrc* pGame = nullptr;
    D2ClientStrc* pClient = nullptr;
    D2UnitStrc* pPlayer = nullptr;
    D2ClientStrc* pClient2 = nullptr;   // a second player, for trade and party packets: some packets come from him
    D2UnitStrc* pPlayer2 = nullptr;
    int nClientId = 0, nClientId2 = 0;
    int nX = 0, nY = 0;
    std::vector<unsigned int> aGuids;        // every unit of the game's (refreshed as they come and go)
    std::vector<unsigned int> aGuidsByType[6];
};

// The game's units, by type: players, monsters (NPCs among them), objects, missiles, items, tiles
void Gather(World& w)
{
    w.aGuids.clear();
    for (int t = 0; t < 6; ++t)
        w.aGuidsByType[t].clear();
    for (int t = 0; t < 5; ++t)
        for (int i = 0; i < 128; ++i)
            for (D2UnitStrc* p = w.pGame->pUnitList[t][i]; p; p = SUNIT_GetNextUnitFromList(p))
            {
                w.aGuids.push_back(p->dwUnitId);
                if (p->dwUnitType >= 0 && p->dwUnitType < 6)
                    w.aGuidsByType[p->dwUnitType].push_back(p->dwUnitId);
            }
}

D2UnitStrc* AddPlayer(const replay::Functions& f, World& w, int nClass, const char* szName, int* pnClientId, D2ClientStrc** ppClient,
                      D2ActiveRoomStrc* pRoom, int nX, int nY)
{
    static int nClientId = 1000;
    *pnClientId = ++nClientId;
    *ppClient = f.ClientAddToGame(w.pGame, *pnClientId, (unsigned char)nClass, szName, "", 0, 0, 0, 0);
    D2UnitStrc* pPlayer = nullptr;
    if (*ppClient)
        f.D2GAME_SAVE_GetUnitDataFromFile(w.pGame, *ppClient, szName, 0, &pPlayer, 0, 0, 0);
    if (pPlayer)
        f.CLIENTS_SpawnPlayer(*ppClient, pPlayer, w.pGame, pRoom, nX, nY);
    return pPlayer && pPlayer->pDynamicPath ? pPlayer : nullptr;
}

// A game with a player of the next class, a second player of another, and three monsters by the Blood Moor's
// entrance; every other game the players stand there too, out of town (where skills are cast and monsters fought)
bool MakeWorld(const replay::Functions& f, World& w, int nClass, bool bOutside)
{
    w = World();
    gaRecent.clear();   // a report has the game's packets, from its start
    const unsigned int nSeed = 1 + Next() % 1000;
    if (!gszReplay || !gnWorldSeed)
        gnWorldSeed = nSeed;
    w.pGame = Level4Game(f, 0, gnWorldSeed, 4);
    if (!w.pGame || !w.pGame->pAct[0])
        return false;
    int nX = 0, nY = 0;
    D2ActiveRoomStrc* pRoom = f.DUNGEON_FindActSpawnLocationEx(w.pGame->pAct[0], 2, 0, &nX, &nY, 2);
    w.pPlayer = AddPlayer(f, w, nClass, "Fuzz", &w.nClientId, &w.pClient, bOutside ? pRoom : 0, bOutside ? nX - 4 : 0, bOutside ? nY : 0);
    if (!w.pPlayer)
        return false;
    w.pPlayer2 = AddPlayer(f, w, (nClass + 3) % 7, "Other", &w.nClientId2, &w.pClient2, bOutside ? pRoom : 0, bOutside ? nX - 6 : 0, bOutside ? nY + 2 : 0);
    w.nX = w.pPlayer->pDynamicPath->wPosX;
    w.nY = w.pPlayer->pDynamicPath->wPosY;
    for (int m = 0; pRoom && m < 3; ++m)
        f.D2GAME_SpawnMonster(w.pGame, pRoom, nX + 3 * m, nY, 2 + m, 1, 4, 0);
    Gather(w);
    return true;
}

// The player's position now
void Position(const World& w, int* pX, int* pY)
{
    *pX = w.pPlayer && w.pPlayer->pDynamicPath ? w.pPlayer->pDynamicPath->wPosX : w.nX;
    *pY = w.pPlayer && w.pPlayer->pDynamicPath ? w.pPlayer->pDynamicPath->wPosY : w.nY;
}

// A value for one of a packet's fields: what the server's code looks at, or an edge
unsigned int Value(const World& w)
{
    int nX, nY;
    Position(w, &nX, &nY);
    switch (Next() % 13)
    {
    case 0: case 1: case 2: return w.aGuids.empty() ? 1 : w.aGuids[Next() % w.aGuids.size()];
    case 3: return Next() % 6;                                  // a unit type
    case 4: return Next() % 16;
    case 5: return Next() % 400;                                // a skill, a stat, a row of a table
    case 6: return (unsigned int)(nX + (int)(Next() % 41) - 20);
    case 7: return (unsigned int)(nY + (int)(Next() % 41) - 20);
    case 8: { static const unsigned int a[] = {0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFF, 0x8000, 0xFF, 0x80, 0x10000};
              return a[Next() % 10]; }
    case 9: case 10:                                            // a position as two 16-bit coordinates near the player
        return (unsigned int)(unsigned short)(nX + (int)(Next() % 41) - 20)
               | ((unsigned int)(unsigned short)(nY + (int)(Next() % 41) - 20) << 16);
    default: return Next();
    }
}

std::vector<unsigned char> MakePacket(const World& w, int nHeader)
{
    std::vector<unsigned char> a;
    if (nHeader == 0x14 || nHeader == 0x15)   // chat: type, then name, message and a length byte
    {
        a = {(unsigned char)nHeader, (unsigned char)(Next() % 4), (unsigned char)(Next() % 4)};
        const int nName = Next() % 20, nMessage = Next() % 300;
        for (int i = 0; i < nName; ++i)
            a.push_back((unsigned char)(0x20 + Next() % 0x5F));
        a.push_back(0);
        for (int i = 0; i < nMessage; ++i)
            a.push_back((unsigned char)(Next() % 8 ? 0x20 + Next() % 0x5F : 0x80 + Next() % 0x80));
        a.push_back(0);
        a.push_back(0);
        return a;
    }
    // a save file's part (0x6C): its length byte gives the packet's length, as D2Net reads it
    const int nSize = nHeader == 0x6C ? 0 : ganClientPacketSizes[nHeader] > 0 ? ganClientPacketSizes[nHeader] : 1 + (int)(Next() % 64);
    if (nHeader == 0x6C)
    {
        const int nPart = Next() % 256;
        a.resize((size_t)nPart + 7);
        a[0] = 0x6C;
        a[1] = (unsigned char)nPart;
        const unsigned int nTotal = Next() % 3 ? Next() % 0x2400 : Value(w);
        memcpy(&a[2], &nTotal, 4);
        for (size_t i = 6; i < a.size(); ++i)
            a[i] = (unsigned char)Next();
        return a;
    }
    a.resize((size_t)nSize);
    a[0] = (unsigned char)nHeader;
    // A unit as most packets name one: its type, then its GUID
    if (nSize >= 9 && Next() % 3 == 0)
    {
        const unsigned int nType = Next() % 6;
        const std::vector<unsigned int>& a2 = w.aGuidsByType[nType];
        const unsigned int nGuid = a2.empty() ? Value(w) : a2[Next() % a2.size()];
        memcpy(&a[1], &nType, 4);
        memcpy(&a[5], &nGuid, 4);
        for (int i = 9; i < nSize; ++i)
            a[(size_t)i] = (unsigned char)(Value(w) >> (8 * (Next() % 4)));
        if (nSize >= 13 && Next() % 2)   // and a position after it
        {
            int nX, nY;
            Position(w, &nX, &nY);
            const unsigned int nPX = (unsigned int)(nX + (int)(Next() % 41) - 20), nPY = (unsigned int)(nY + (int)(Next() % 41) - 20);
            memcpy(&a[9], &nPX, 4);
            if (nSize >= 17)
                memcpy(&a[13], &nPY, 4);
        }
        return a;
    }
    // Most of 1.14d's client packets are a header then 32-bit fields (a unit type, a GUID, a position or two
    // coordinates, a skill ...): mostly so here, sometimes 16- or 8-bit fields
    const bool bDwords = Next() % 4 != 0;
    if (nSize == 5 && Next() % 2)   // a position (walk, run, a skill at a place)
    {
        int nX, nY;
        Position(w, &nX, &nY);
        const unsigned short nPX = (unsigned short)(nX + (int)(Next() % 41) - 20), nPY = (unsigned short)(nY + (int)(Next() % 41) - 20);
        memcpy(&a[1], &nPX, 2);
        memcpy(&a[3], &nPY, 2);
        return a;
    }
    for (int i = 1; i < nSize;)
    {
        const unsigned int v = Value(w);
        const int nWidth = nSize - i >= 4 && (bDwords || Next() % 2) ? 4 : nSize - i >= 2 && Next() % 2 ? 2 : 1;
        for (int k = 0; k < nWidth; ++k)
            a[(size_t)(i + k)] = (unsigned char)(v >> (8 * k));
        i += nWidth;
    }
    return a;
}

void Remember(int nClientId, const std::vector<unsigned char>& a)
{
    gaRecent.push_back(Packet{nClientId, a, false});
    ++gnSent;
}

// The local client's queues emptied, as the client reads its packets
void Drain()
{
    unsigned char a[1024];
    while (CLIENT_DequeueGamePacket(a, sizeof(a)) > 0)
    {
    }
    while (CLIENT_DequeueSystemPacket(a, sizeof(a)) > 0)
    {
    }
}

// One packet sent as the server receives it; false when the server would drop the client
bool Send(const replay::Functions& f, World& w, const std::vector<unsigned char>& a, bool bSecond = false)
{
    bSecond = bSecond && w.pPlayer2;
    Remember(bSecond ? 2 : 1, a);
    if (a[0] >= 0x66)
    {
        std::vector<unsigned char> aMessage(4 + a.size());
        memcpy(aMessage.data(), bSecond ? &w.nClientId2 : &w.nClientId, 4);
        memcpy(aMessage.data() + 4, a.data(), a.size());
        CCMD_ProcessClientSystemMessage(aMessage.data(), (int)a.size());
        Drain();
        return true;
    }
    // The player as the server finds him for each packet (ProcessClientMessage): his unit can change (dying, a
    // waypoint, an act), and a packet goes to the unit the client has now
    w.pPlayer = CLIENTS_GetPlayerFromClient(w.pClient, 0);
    if (w.pClient2)
        w.pPlayer2 = CLIENTS_GetPlayerFromClient(w.pClient2, 0);
    D2UnitStrc* pFrom = bSecond ? w.pPlayer2 : w.pPlayer;
    if (!pFrom || pFrom->dwUnitType != 0)   // ProcessClientMessage skips the packet then
        return true;
    std::vector<unsigned char> aCopy = a;
    const int nResult = D2GAME_PACKET_Handler(w.pGame, pFrom, aCopy.data(), (int)aCopy.size());
    gaRecent.back().bKicked = nResult != 0;
    if (gbVerbose)
        printf("fuzz: %02X -> %d (mode %d)\n", a[0], nResult, pFrom->dwAnimMode);
    ++ganSent[a[0]];
    if (nResult)
        ++ganKicked[a[0]];
    if (gaRecent.size() % 4 == 0)   // a frame after every fourth packet of the game's (the same in a replay)
        f.GAME_UpdateProgress(w.pGame);
    Drain();
    return nResult == 0;
}

int gnOnly = -1;
bool gabSkip[256];   // --skip 0xNN,0xNN: headers not sent (a known bug's, to look past it with --stock)
unsigned long long gnPackets = 200000;

void Run(const replay::Functions& f)
{
    if (!Level2(f))
        return;
    f.DATATBLS_LoadAllTxts(0, 1, 0);
    signal(SIGSEGV, OnSignal);
    signal(SIGFPE, OnSignal);
    signal(SIGBUS, OnSignal);
    signal(SIGILL, OnSignal);
    signal(SIGABRT, OnSignal);
    atexit(OnExit);
    gnState = gnSeed;
    World w;
    int nClass = 0;
    std::vector<std::vector<unsigned char>> aReplay;
    std::vector<bool> aReplaySecond;
    if (gszReplay)
    {
        FILE* p = fopen(gszReplay, "r");
        char aLine[8192];
        while (p && fgets(aLine, sizeof(aLine), p))
        {
            if (!strncmp(aLine, "world class ", 12))   // the game the packets went to: its class, in town or out, its seed
            {
                if (const char* q = strstr(aLine, " seed "))
                    gnWorldSeed = (unsigned int)strtoul(q + 6, nullptr, 10);
                nClass = atoi(aLine + 12);
                nClass = nClass + (nClass % 2 != (strstr(aLine, "outside") ? 1 : 0) ? 7 : 0);
                continue;
            }
            if (strncmp(aLine, "client ", 7))
                continue;
            std::vector<unsigned char> a;
            const bool bSecond = atoi(aLine + 7) == 2;
            char* q = strchr(aLine + 7, ' ');
            while (q && *q == ' ' && isxdigit((unsigned char)q[1]) && isxdigit((unsigned char)q[2]))
                a.push_back((unsigned char)strtoul(q + 1, &q, 16));
            if (!a.empty())
            {
                aReplay.push_back(a);
                aReplaySecond.push_back(bSecond);
            }
        }
        if (p)
            fclose(p);
        gnPackets = aReplay.size();
    }
    unsigned long long nWorlds = 0, nKicks = 0;
    for (unsigned long long n = 0; n < gnPackets; ++n)
    {
        if (!w.pGame)
        {
            gnWorldClass = nClass % 7;
            gbWorldOutside = nClass % 2 == 1;
            if (!MakeWorld(f, w, gnWorldClass, gbWorldOutside) && !MakeWorld(f, w, gnWorldClass, gbWorldOutside = false))
            {
                printf("fuzz: no game could be made\n");
                break;
            }
            ++nWorlds;
            ++nClass;
        }
        std::vector<unsigned char> a;
        if (gszReplay)
            a = aReplay[n];
        else
        {
            int nHeader = gnOnly;
            while (nHeader < 0)
            {
                const int h = 1 + Next() % 0x70;
                if (gabSkip[h])
                    continue;
                if (h == 0x14 || h == 0x15 || h == 0x6C || (ganClientPacketSizes[h] > 0 && (h < 0x66 || h == 0x6B || h == 0x6D || h == 0x70)))
                    nHeader = h;
            }
            a = MakePacket(w, nHeader);
        }
        if (!Send(f, w, a, gszReplay ? (bool)aReplaySecond[n] : Next() % 5 == 0))
            ++nKicks;
        if ((n + 1) % 50 == 0)
            Gather(w);
        if ((n + 1) % 2000 == 0)
        {
            f.SrvFreeGame(gnLevel4Guid, w.pGame);
            w = World();
        }
        if ((n + 1) % 20000 == 0)
        {
            printf("fuzz: %llu packets, %llu games, %llu refused\n", n + 1, nWorlds, nKicks);
            fflush(stdout);
        }
    }
    printf("fuzz: done, %llu packets, %llu games, %llu refused, no crash\n", gnSent, nWorlds, nKicks);
    printf("fuzz: by packet (sent/refused):");
    for (int h = 0; h < 256; ++h)
        if (ganSent[h])
            printf(" %02X:%llu/%llu", h, ganSent[h], ganKicked[h]);
    printf("\n");
    fflush(stdout);
    gbReported = true;   // a clean exit is no halt
}
}

int main(int argc, char** argv)
{
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (!strcmp(argv[i], "--mpq"))
            gMpqs.push_back(argv[i + 1]);
        else if (!strcmp(argv[i], "--seed"))
            fuzz::gnSeed = strtoull(argv[i + 1], nullptr, 0);
        else if (!strcmp(argv[i], "--packets"))
            fuzz::gnPackets = strtoull(argv[i + 1], nullptr, 0);
        else if (!strcmp(argv[i], "--only"))
            fuzz::gnOnly = (int)strtol(argv[i + 1], nullptr, 0);
        else if (!strcmp(argv[i], "--skip"))
        {
            for (char* p = argv[i + 1]; *p;)
            {
                fuzz::gabSkip[strtoul(p, &p, 0) & 0xFF] = true;
                if (*p == ',')
                    ++p;
                else
                    break;
            }
        }
        else if (!strcmp(argv[i], "--log"))
            fuzz::gszLog = argv[i + 1];
        else if (!strcmp(argv[i], "--replay"))
            fuzz::gszReplay = argv[i + 1];
    }
    gnIblisSecurityFixes = 1;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--verbose"))
            fuzz::gbVerbose = true;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--stock"))
            gnIblisSecurityFixes = 0;
    if (!replay::Bind(&gFunctions, argc, argv))
        return 1;
    static const replay::Functions& f = gFunctions;
    return replay::Start(4, [] { fuzz::Run(f); });
}
