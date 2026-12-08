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
// A crash, an assertion or a halt (the server stopping: FOG_DisplayAssert, FOG_DisplayHalt, exit) is reported with the
// run's seed and the packets that led to it, oldest first; `--replay FILE` sends a saved run's packets again.
//
// The server's security fixes (docs/SECURITY.md) are on, as on a server online; --stock turns them off (1.14d's
// server).
//
//     fuzz_server --mpq PATH... [--seed N] [--packets N] [--only 0xNN] [--log FILE] [--replay FILE] [--stock]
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
unsigned long long gnSent = 0;
const char* gszLog = "fuzz_crash.txt";
bool gbReported = false;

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
        fprintf(p, "fuzz: %s after %llu packets (seed %llu); the last %zu packets, oldest first:\n", szWhat, gnSent, gnSeed,
                gaRecent.size());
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
    int nClientId = 0;
    int nX = 0, nY = 0;
    std::vector<unsigned int> aGuids;
};

// A game with a player of the next class and three monsters beside it
bool MakeWorld(const replay::Functions& f, World& w, int nClass)
{
    static int nClientId = 1000;
    w = World();
    w.pGame = Level4Game(f, 0, 1 + Next() % 1000, 4);
    if (!w.pGame || !w.pGame->pAct[0])
        return false;
    w.nClientId = ++nClientId;
    w.pClient = f.ClientAddToGame(w.pGame, w.nClientId, (unsigned char)nClass, "Fuzz", "", 0, 0, 0, 0);
    if (w.pClient)
        f.D2GAME_SAVE_GetUnitDataFromFile(w.pGame, w.pClient, "Fuzz", 0, &w.pPlayer, 0, 0, 0);
    if (!w.pPlayer)
        return false;
    f.CLIENTS_SpawnPlayer(w.pClient, w.pPlayer, w.pGame, 0, 0, 0);
    if (!w.pPlayer->pDynamicPath)
        return false;
    w.nX = w.pPlayer->pDynamicPath->wPosX;
    w.nY = w.pPlayer->pDynamicPath->wPosY;
    w.aGuids.push_back(w.pPlayer->dwUnitId);
    for (D2UnitStrc* p = INVENTORY_GetFirstItem(w.pPlayer->pInventory); p; p = INVENTORY_GetNextItem(p))
        w.aGuids.push_back(p->dwUnitId);
    int nX = 0, nY = 0;
    D2ActiveRoomStrc* pRoom = f.DUNGEON_FindActSpawnLocationEx(w.pGame->pAct[0], 2, 0, &nX, &nY, 2);
    for (int m = 0; pRoom && m < 3; ++m)
        if (D2UnitStrc* pMonster = f.D2GAME_SpawnMonster(w.pGame, pRoom, nX + 3 * m, nY, 2 + m, 1, 4, 0))
            w.aGuids.push_back(pMonster->dwUnitId);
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
    if (gaRecent.size() > 64)
        gaRecent.pop_front();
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
bool Send(const replay::Functions& f, World& w, const std::vector<unsigned char>& a)
{
    Remember(w.nClientId, a);
    if (a[0] >= 0x66)
    {
        std::vector<unsigned char> aMessage(4 + a.size());
        memcpy(aMessage.data(), &w.nClientId, 4);
        memcpy(aMessage.data() + 4, a.data(), a.size());
        CCMD_ProcessClientSystemMessage(aMessage.data(), (int)a.size());
        Drain();
        return true;
    }
    std::vector<unsigned char> aCopy = a;
    const int nResult = D2GAME_PACKET_Handler(w.pGame, w.pPlayer, aCopy.data(), (int)aCopy.size());
    gaRecent.back().bKicked = nResult != 0;
    if (gbVerbose)
        printf("fuzz: %02X -> %d (mode %d)\n", a[0], nResult, w.pPlayer->dwAnimMode);
    ++ganSent[a[0]];
    if (nResult)
        ++ganKicked[a[0]];
    if (Next() % 4 == 0)
        f.GAME_UpdateProgress(w.pGame);
    Drain();
    return nResult == 0;
}

int gnOnly = -1;
unsigned long long gnPackets = 200000;
const char* gszReplay = nullptr;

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
    if (gszReplay)
    {
        FILE* p = fopen(gszReplay, "r");
        char aLine[8192];
        while (p && fgets(aLine, sizeof(aLine), p))
        {
            if (strncmp(aLine, "client ", 7))
                continue;
            std::vector<unsigned char> a;
            char* q = strchr(aLine + 7, ' ');
            while (q && *q == ' ' && isxdigit((unsigned char)q[1]) && isxdigit((unsigned char)q[2]))
                a.push_back((unsigned char)strtoul(q + 1, &q, 16));
            if (!a.empty())
                aReplay.push_back(a);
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
            if (!MakeWorld(f, w, nClass++ % 7))
            {
                printf("fuzz: no game could be made\n");
                break;
            }
            ++nWorlds;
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
                if (h == 0x14 || h == 0x15 || h == 0x6C || (ganClientPacketSizes[h] > 0 && (h < 0x66 || h == 0x6B || h == 0x6D || h == 0x70)))
                    nHeader = h;
            }
            a = MakePacket(w, nHeader);
        }
        if (!Send(f, w, a))
            ++nKicks;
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
