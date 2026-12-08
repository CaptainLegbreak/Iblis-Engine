// Crossroads' game server (docs/CROSSROADS.md, C8): the game's own -server mode, which 1.14d left empty (its
// gaModeTable[2], filled by Blizzard's D2Server.dll on their realms). engine/patches/0104-game-server.patch puts this
// file's module in that slot.
//
// Run as "Game64.exe -server -crossroads-realm ADDRESS[:PORT]" beside the game's archives: it loads the archives and
// tables as the client does, starts the game's server on its game port (4000) with the realm's callbacks set
// (GAME_SetServerCallbackFunctions), connects to the Crossroads realm's game server link (the realm's port + 1, so
// 6114 by default) and runs the game loop the TCP/IP host runs (GAME_RunQServerThread) until the realm says to stop.
//
// The realm decides; this server keeps nothing of its own. The link is text, one message a line, fields split by
// tabs, bytes in hex:
//   to the realm:   HELLO key address version lock-token lock-lines / CREATED request gameid / LOAD gameid name account /
//                   SAVE name account bytes / ENTER gameid name class level / LEAVE gameid name account level flags
//                   preview / CLOSE gameid / UNLOCK name account
//   from the realm: WELCOME [open] / CREATE request flags name password description players difference /
//                   EXPECT gameid name account hash token ladder / DATA name result bytes / QUIT
// -crossroads-key KEY is the realm's link key, when its link isn't on this computer only; -crossroads-address
// ADDRESS is the address players reach this server at, when it isn't the one they reach the realm at.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <random>
#include <string>
#include <vector>

// The game's own functions and data this module drives (the replay runner, tools/replay/engine.cpp, declares the same).
struct D2ConfigStrc;
struct D2PoolSystemStrc;
struct D2GameDataTableStrc;
struct D2ServerCallbackFunctions;
struct D2ClientInfoStrc;
struct D2FileTimeStrc
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
};
typedef int(__cdecl* DiscCallback)();
int __cdecl ARCHIVE_LoadArchives();
int __fastcall ARCHIVE_LoadExpansionArchives(DiscCallback play, DiscCallback expansion, void* file, D2ConfigStrc* config);
int __cdecl FOG_IsExpansion();
int __cdecl STRTABLE_GetLanguage();
int __fastcall STRTABLE_LoadStringTables(D2PoolSystemStrc* pMemPool, const char* szLanguage, int bExpansion);
void __stdcall DataTablesInitAll(void* hArchive, int bLoadFiles, int extra);
void __stdcall SERVER_Initialize(int nState, int bDisableNt);
void __stdcall SERVER_SetMaxClientsPerGame(int nArg1);
int __stdcall SERVER_SetHackListEnabled(int nArg1);
void __stdcall GAME_InitGameDataTable(D2GameDataTableStrc* pGameDataTbl, void* pGameList);
int __stdcall GAME_Initialize();
void __stdcall GAME_SetServerCallbackFunctions(D2ServerCallbackFunctions* pD2ServerCallbackFunctions);
void __fastcall GAME_ProcessNetworkMessages();
int __stdcall GAME_UpdateGamesProgress(int bLimitCatchUp);
int __stdcall GAME_UpdateClients(int bForceUpdate1, int bForceUpdate2);
int __stdcall SrvCreateNewEmptyGame(char* szGameName, const char* szPassword, const char* szGameDescription,
                                    unsigned int nFlags, unsigned char nArenaTemplate, unsigned char nMaxLevelDifference,
                                    unsigned char nMaxPlayers, unsigned short* pGameId);
int __stdcall SrvRecvDatabaseCharacter(int nClientId, const unsigned char* pSaveData, unsigned short nSaveSize,
                                       unsigned short nTotalSize, int nResult, int nUnused,
                                       D2FileTimeStrc* pSaveCreationTimestamp, int nCharSaveTransactionToken);
// Crossroads' open realms (C11, engine/patches/0111-open-realm.patch): a game's type (1, a TCP/IP game's: the
// players' saves come from and go to their clients) and a joining client's go-ahead (the game's packet 2).
extern "C" void IBLIS_ServerSetGameType(int nGameId, int nGameType);
extern "C" int IBLIS_ServerClientReady(int nClientId, D2FileTimeStrc* pTime);
extern D2GameDataTableStrc gtGameDataTable;
extern char gtGameList[4];
// The engine's multiplayer lock (engine/platform/Mods.cpp): its token and lines, given to the realm (C10).
extern "C" unsigned int IBLIS_ModLockToken();
extern "C" const char* IBLIS_ModLockLines();

// The game's module slot (Source/Include/D2FogTypes.h's D2ModeIfaceStrc): one function, run with the config.
struct IblisModeIface
{
    int(__fastcall* pfnRun)(D2ConfigStrc* pCfg);
};

namespace
{
// D2ServerCallbackFunctions as the game reads it (Source/Include/D2GameServer.h): 22 pointers, by offset in 1.14d.
struct Callbacks
{
    void(__fastcall* pfCloseGame)(int nGameId, int nProgramId, int nLastUnitGUID, int nSeconds);
    void(__fastcall* pfLeaveGame)(D2ClientInfoStrc** ppClientInfo, int nGameId, int nClassId, int nLevel, __int64 nExperience,
                                  int nSaveFlags, const char* szCharName, const char* szPreview, int bUnlockCharacter, int, int,
                                  const char* szAccountName, int nCharSaveTransactionToken, int, int, int, int, int,
                                  D2FileTimeStrc* pSaveCreationTimestamp);
    void(__fastcall* pfGetDatabaseCharacter)(D2ClientInfoStrc** ppClientInfo, const char* szCharName, int dwClientId,
                                             const char* szAccountName);
    void(__fastcall* pfSaveDatabaseCharacter)(unsigned int*, const char*, char*, void*, int, unsigned int);
    void* pfServerLogMessage;
    void(__fastcall* pfEnterGame)(int nGameId, char* szName, int nClass, int nLevel, int nSaveFlags);
    int(__fastcall* pfFindPlayerToken)(const char* szClientName, int nTokenId, int nGameId, char* pszInOutAccountName,
                                       int* pOutCharSaveTransactionToken, int*, int*, int*, int*);
    void* pfSaveDatabaseGuild;
    void(__fastcall* pfUnlockDatabaseCharacter)(D2ClientInfoStrc** ppClientInfo, const char* szCharName, const char* szAccountName);
    void* unused0x24;
    void* pfUpdateCharacterLadder;
    void* pfUpdateGameInformation;
    void* pfGetGameServerInfo;
    void* pfGetValue;
    void(__fastcall* pfUpdate)(unsigned int*, const char*, char*);
    const char*(__stdcall* pfLoadComplete)();
    void* unused0x40;
    void* unused0x44;
    void* unused0x48;
    void* unused0x4C;
    void* unused0x50;
    void(__fastcall* pfGetTime)(D2FileTimeStrc* pTime);
};
static_assert(sizeof(Callbacks) == 22 * sizeof(void*), "the game's callback table is 22 pointers");

// A player the realm said is coming (EXPECT): the join's hash and the character's save token.
struct Expected
{
    int nGameId = 0;
    std::string sName, sAccount;
    std::uint32_t nHash = 0, nToken = 0;
    bool bLadder = false;
    DWORD nTick = 0;
};

// A character asked of the realm (LOAD) for a client that is joining.
struct Loading
{
    int nClientId = 0;
    std::uint32_t nToken = 0;
    bool bLadder = false;
};

struct State
{
    std::string sRealm, sKey, sAddress;
    SOCKET hLink = INVALID_SOCKET;
    bool bWelcomed = false, bQuit = false;
    std::string sIn, sOut;
    DWORD nLastTry = 0;
    std::vector<Expected> aExpected;
    std::map<std::string, Loading> aLoading;   // by lower-case name
    bool bOpen = false;                        // an open realm (C11): the players' saves come from their clients
    std::vector<std::pair<int, D2FileTimeStrc>> aReady;   // joining clients to let go on, next pass (open realms)
    HANDLE hLog = INVALID_HANDLE_VALUE;
};

State& Server()
{
    static State s;
    return s;
}

std::string Lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::string ExeDir()
{
    char szPath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, szPath, MAX_PATH);
    std::string s = szPath;
    const size_t n = s.find_last_of("\\/");
    return n == std::string::npos ? std::string() : s.substr(0, n + 1);
}

void Log(const std::string& sText)
{
    // Through the Win32 file calls, which take the game's Windows paths on Linux too (docs/LINUX.md)
    State& t = Server();
    if (t.hLog == INVALID_HANDLE_VALUE)
        t.hLog = CreateFileA((ExeDir() + "CrossroadsGameServer.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (t.hLog == INVALID_HANDLE_VALUE)
        return;
    char szTime[32];
    const std::time_t n = std::time(nullptr);
    std::strftime(szTime, sizeof(szTime), "%Y-%m-%d %H:%M:%S", std::localtime(&n));
    const std::string sLine = std::string(szTime) + " " + sText + "\r\n";
    DWORD nWritten = 0;
    WriteFile(t.hLog, sLine.data(), static_cast<DWORD>(sLine.size()), &nWritten, nullptr);
}

// The value after a -name on the command line ("" when it isn't there).
std::string Argument(const char* szName)
{
    const std::string sLine = GetCommandLineA() ? GetCommandLineA() : "";
    const std::string sFind = std::string("-") + szName + " ";
    const size_t n = sLine.find(sFind);
    if (n == std::string::npos)
        return std::string();
    size_t i = n + sFind.size();
    while (i < sLine.size() && sLine[i] == ' ')
        ++i;
    std::string s;
    while (i < sLine.size() && sLine[i] != ' ' && sLine[i] != '"')
        s += sLine[i++];
    return s;
}

std::string Hex(const void* pData, size_t nSize)
{
    static const char kDigits[] = "0123456789ABCDEF";
    const unsigned char* p = static_cast<const unsigned char*>(pData);
    std::string s;
    s.reserve(nSize * 2);
    for (size_t i = 0; i < nSize; ++i)
    {
        s += kDigits[p[i] >> 4];
        s += kDigits[p[i] & 15];
    }
    return s;
}

std::vector<unsigned char> Unhex(const std::string& s)
{
    std::vector<unsigned char> a;
    auto Digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (size_t i = 0; i + 1 < s.size(); i += 2)
    {
        const int a1 = Digit(s[i]), a2 = Digit(s[i + 1]);
        if (a1 < 0 || a2 < 0)
            return std::vector<unsigned char>();
        a.push_back(static_cast<unsigned char>(a1 * 16 + a2));
    }
    return a;
}

std::vector<std::string> Fields(const std::string& sLine)
{
    std::vector<std::string> a;
    size_t nStart = 0;
    for (;;)
    {
        const size_t n = sLine.find('\t', nStart);
        a.push_back(sLine.substr(nStart, n == std::string::npos ? std::string::npos : n - nStart));
        if (n == std::string::npos)
            return a;
        nStart = n + 1;
    }
}

// Tabs and line ends can't be in a field; the game's names never have them.
std::string Clean(const char* sz)
{
    std::string s = sz ? sz : "";
    for (char& c : s)
        if (c == '\t' || c == '\r' || c == '\n')
            c = ' ';
    return s;
}

void Send(const std::vector<std::string>& aFields)
{
    State& t = Server();
    std::string sLine;
    for (size_t i = 0; i < aFields.size(); ++i)
        sLine += (i ? "\t" : "") + aFields[i];
    t.sOut += sLine + "\n";
}

// The link: connect (again) when it isn't up, every few seconds.
void Connect()
{
    State& t = Server();
    if (t.hLink != INVALID_SOCKET || GetTickCount() - t.nLastTry < 3000)
        return;
    t.nLastTry = GetTickCount();
    std::string sHost = t.sRealm, sPort = "6114";
    const size_t nColon = sHost.rfind(':');
    if (nColon != std::string::npos)
    {
        sPort = sHost.substr(nColon + 1);
        sHost = sHost.substr(0, nColon);
    }
    addrinfo tHints = {};
    tHints.ai_family = AF_INET;
    tHints.ai_socktype = SOCK_STREAM;
    addrinfo* pList = nullptr;
    if (getaddrinfo(sHost.c_str(), sPort.c_str(), &tHints, &pList) != 0 || !pList)
        return;
    SOCKET h = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (h != INVALID_SOCKET && connect(h, pList->ai_addr, static_cast<int>(pList->ai_addrlen)) == 0)
    {
        u_long nOn = 1;
        ioctlsocket(h, FIONBIO, &nOn);
        t.hLink = h;
        t.bWelcomed = false;
        t.sIn.clear();
        t.sOut.clear();
        const std::string sLines = IBLIS_ModLockLines();
        Send({"HELLO", t.sKey, t.sAddress, "1", std::to_string(IBLIS_ModLockToken()), Hex(sLines.data(), sLines.size())});
        Log("connected to the realm at " + t.sRealm);
    }
    else if (h != INVALID_SOCKET)
        closesocket(h);
    freeaddrinfo(pList);
}

void Disconnect(const char* szWhy)
{
    State& t = Server();
    if (t.hLink == INVALID_SOCKET)
        return;
    closesocket(t.hLink);
    t.hLink = INVALID_SOCKET;
    t.bWelcomed = false;
    Log(std::string("the realm's link closed: ") + szWhy);
}

void Handle(const std::vector<std::string>& a)
{
    State& t = Server();
    if (a.empty())
        return;
    if (a[0] == "WELCOME")
    {
        t.bWelcomed = true;
        t.bOpen = a.size() >= 2 && a[1] == "open";
        Log("the realm took this server");
        return;
    }
    if (a[0] == "QUIT")
    {
        t.bQuit = true;
        return;
    }
    if (a[0] == "CREATE" && a.size() >= 8)
    {
        // A game of the realm's: its flags as SrvCreateNewEmptyGame takes them (difficulty << 12, 0x800 hardcore,
        // 0x100000 expansion, 0x200000 ladder).
        char szName[32] = {};
        std::strncpy(szName, a[3].c_str(), 15);
        unsigned short nGameId = 0;
        // 0x04 has the game send its clients their updates (the arena's bUpdateClients, which GAME_UpdateAllClients
        // asserts); the client's own create packet always sets it.
        const unsigned int nFlags = static_cast<unsigned int>(std::strtoul(a[2].c_str(), nullptr, 10)) | 0x04;
        int nPlayers = std::atoi(a[6].c_str());
        if (nPlayers < 1 || nPlayers > 8)
            nPlayers = 8;
        const int nDifference = std::atoi(a[7].c_str());
        const int bOk = SrvCreateNewEmptyGame(szName, a[4].c_str(), a[5].c_str(), nFlags, 0,
                                              static_cast<unsigned char>(nDifference > 0 && nDifference < 100 ? nDifference : 0xFF),
                                              static_cast<unsigned char>(nPlayers), &nGameId);
        // An open realm's game is a TCP/IP game's kind: the saves come from the players' clients and go back to them.
        if (bOk && t.bOpen)
            IBLIS_ServerSetGameType(nGameId, 1);
        Log("game \"" + a[3] + "\" (flags " + a[2] + "): " + (bOk ? "id " + std::to_string(nGameId) : std::string("not made")) + (t.bOpen ? ", open" : ""));
        Send({"CREATED", a[1], std::to_string(bOk ? nGameId : 0)});
        return;
    }
    if (a[0] == "EXPECT" && a.size() >= 7)
    {
        Expected e;
        e.nGameId = std::atoi(a[1].c_str());
        e.sName = a[2];
        e.sAccount = a[3];
        e.nHash = static_cast<std::uint32_t>(std::strtoul(a[4].c_str(), nullptr, 10));
        e.nToken = static_cast<std::uint32_t>(std::strtoul(a[5].c_str(), nullptr, 10));
        e.bLadder = a[6] == "1";
        e.nTick = GetTickCount();
        // One join a character; a new one replaces an old one, and none waits longer than a minute.
        for (size_t i = t.aExpected.size(); i-- > 0;)
            if (Lower(t.aExpected[i].sName) == Lower(e.sName) || GetTickCount() - t.aExpected[i].nTick > 60000)
                t.aExpected.erase(t.aExpected.begin() + static_cast<long>(i));
        t.aExpected.push_back(e);
        return;
    }
    if (a[0] == "DATA" && a.size() >= 4)
    {
        auto it = t.aLoading.find(Lower(a[1]));
        if (it == t.aLoading.end())
            return;
        const Loading l = it->second;
        t.aLoading.erase(it);
        std::vector<unsigned char> aSave = Unhex(a[3]);
        const int nResult = std::atoi(a[2].c_str());
        // A ladder character's creation time stays ahead of now (PLRSAVE2_CheckPlayerFlags): its season isn't over.
        D2FileTimeStrc tCreated = {};
        if (l.bLadder)
            tCreated = {0xFFFFFFFFu, 0x7FFFFFFFu};
        if (nResult || aSave.empty() || aSave.size() > 0xFFFF)
        {
            Log("no save for \"" + a[1] + "\" (" + a[2] + ")");
            SrvRecvDatabaseCharacter(l.nClientId, nullptr, 0, 0, 1, 0, &tCreated, static_cast<int>(l.nToken));
            return;
        }
        Log("save for \"" + a[1] + "\", " + std::to_string(aSave.size()) + " bytes, to client " + std::to_string(l.nClientId));
        SrvRecvDatabaseCharacter(l.nClientId, aSave.data(), static_cast<unsigned short>(aSave.size()),
                                 static_cast<unsigned short>(aSave.size()), 0, 0, &tCreated, static_cast<int>(l.nToken));
        return;
    }
}

void PumpLink()
{
    State& t = Server();
    Connect();
    if (t.hLink == INVALID_SOCKET)
        return;
    char aBuffer[16384];
    for (;;)
    {
        const int n = recv(t.hLink, aBuffer, sizeof(aBuffer), 0);
        if (n > 0)
        {
            t.sIn.append(aBuffer, static_cast<size_t>(n));
            continue;
        }
        if (n == 0 || WSAGetLastError() != WSAEWOULDBLOCK)
        {
            Disconnect("read");
            return;
        }
        break;
    }
    for (;;)
    {
        const size_t nEnd = t.sIn.find('\n');
        if (nEnd == std::string::npos)
            break;
        std::string sLine = t.sIn.substr(0, nEnd);
        t.sIn.erase(0, nEnd + 1);
        if (!sLine.empty() && sLine.back() == '\r')
            sLine.pop_back();
        Handle(Fields(sLine));
    }
    while (!t.sOut.empty())
    {
        const int n = send(t.hLink, t.sOut.data(), static_cast<int>(t.sOut.size()), 0);
        if (n <= 0)
        {
            if (WSAGetLastError() != WSAEWOULDBLOCK)
                Disconnect("write");
            return;
        }
        t.sOut.erase(0, static_cast<size_t>(n));
    }
}

// The callbacks. The game calls them from its own loop (GAME_ProcessNetworkMessages, GAME_UpdateGamesProgress),
// on this module's thread.

void __fastcall OnCloseGame(int nGameId, int, int, int nSeconds)
{
    Log("game " + std::to_string(nGameId) + " closes after " + std::to_string(nSeconds) + "s");
    Send({"CLOSE", std::to_string(nGameId)});
}

void __fastcall OnLeaveGame(D2ClientInfoStrc**, int nGameId, int, int nLevel, __int64, int nSaveFlags, const char* szCharName,
                            const char* szPreview, int, int, int, const char* szAccountName, int, int, int, int, int, int,
                            D2FileTimeStrc*)
{
    const std::string sPreview = szPreview ? szPreview : "";
    Send({"LEAVE", std::to_string(nGameId), Clean(szCharName), Clean(szAccountName), std::to_string(nLevel),
          std::to_string(nSaveFlags & 0xFFFF), Hex(sPreview.data(), sPreview.size())});
}

void __fastcall OnGetDatabaseCharacter(D2ClientInfoStrc**, const char* szCharName, int nClientId, const char* szAccountName)
{
    State& t = Server();
    if (t.bOpen)
    {
        // An open realm: the client sends its save itself (as to a TCP/IP host); let it go on, next pass.
        D2FileTimeStrc tCreated = {};
        for (const Expected& e : t.aExpected)
            if (Lower(e.sName) == Lower(szCharName ? szCharName : "") && e.bLadder)
                tCreated = {0xFFFFFFFFu, 0x7FFFFFFFu};
        t.aReady.push_back({nClientId, tCreated});
        return;
    }
    Loading l;
    l.nClientId = nClientId;
    for (const Expected& e : t.aExpected)
        if (Lower(e.sName) == Lower(szCharName ? szCharName : ""))
        {
            l.nToken = e.nToken;
            l.bLadder = e.bLadder;
        }
    t.aLoading[Lower(szCharName ? szCharName : "")] = l;
    int nGameId = 0;
    for (const Expected& e : t.aExpected)
        if (Lower(e.sName) == Lower(szCharName ? szCharName : ""))
            nGameId = e.nGameId;
    Send({"LOAD", std::to_string(nGameId), Clean(szCharName), Clean(szAccountName)});
}

void __fastcall OnSaveDatabaseCharacter(unsigned int*, const char* szName, char* szAccountName, void* pData, int nSize, unsigned int)
{
    // The game puts the size before the save (a 16-bit word, D2GAME_SAVE_WriteFileOnRealm); the realm keeps the
    // save itself, the .d2s a load gives back.
    const unsigned char* p = static_cast<const unsigned char*>(pData);
    if (!p || nSize <= 2 || (p[0] | (p[1] << 8)) != nSize)
        return;
    Log(std::string("\"") + (szName ? szName : "") + "\" saved, " + std::to_string(nSize - 2) + " bytes, to the realm");
    Send({"SAVE", Clean(szName), Clean(szAccountName), Hex(p + 2, static_cast<size_t>(nSize - 2))});
}

void __fastcall OnEnterGame(int nGameId, char* szName, int nClass, int nLevel, int)
{
    Send({"ENTER", std::to_string(nGameId), Clean(szName), std::to_string(nClass), std::to_string(nLevel)});
}

// A join (the client's 0x68): the realm's EXPECT for this character, game and hash. Gives the account and the
// character's save token.
int __fastcall OnFindPlayerToken(const char* szClientName, int nTokenId, int nGameId, char* pszInOutAccountName,
                                 int* pOutCharSaveTransactionToken, int* p1, int* p2, int* p3, int* p4)
{
    State& t = Server();
    for (int* p : {p1, p2, p3, p4})
        if (p)
            *p = 0;
    for (const Expected& e : t.aExpected)
        if (Lower(e.sName) == Lower(szClientName ? szClientName : "") && e.nGameId == nGameId &&
            e.nHash == static_cast<std::uint32_t>(nTokenId))
        {
            std::strncpy(pszInOutAccountName, e.sAccount.c_str(), 15);
            pszInOutAccountName[15] = 0;
            *pOutCharSaveTransactionToken = static_cast<int>(e.nToken);
            Log("\"" + e.sName + "\" (" + e.sAccount + ") joins game " + std::to_string(nGameId));
            return 1;
        }
    Log(std::string("\"") + (szClientName ? szClientName : "") + "\" isn't expected in game " + std::to_string(nGameId));
    return 0;
}

void __fastcall OnUnlockDatabaseCharacter(D2ClientInfoStrc**, const char* szCharName, const char* szAccountName)
{
    Send({"UNLOCK", Clean(szCharName), Clean(szAccountName)});
}

void __fastcall OnUpdate(unsigned int*, const char* szName, char*)
{
    Log(std::string("\"") + (szName ? szName : "") + "\" saved unchanged");
}

const char* __stdcall OnLoadComplete()
{
    return "";
}

void __fastcall OnGetTime(D2FileTimeStrc* pTime)
{
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    pTime->dwLowDateTime = t.dwLowDateTime;
    pTime->dwHighDateTime = t.dwHighDateTime;
}

Callbacks& Table()
{
    static Callbacks t = {};
    t.pfCloseGame = OnCloseGame;
    t.pfLeaveGame = OnLeaveGame;
    t.pfGetDatabaseCharacter = OnGetDatabaseCharacter;
    t.pfSaveDatabaseCharacter = OnSaveDatabaseCharacter;
    t.pfEnterGame = OnEnterGame;
    t.pfFindPlayerToken = OnFindPlayerToken;
    t.pfUnlockDatabaseCharacter = OnUnlockDatabaseCharacter;
    t.pfUpdate = OnUpdate;
    t.pfLoadComplete = OnLoadComplete;
    t.pfGetTime = OnGetTime;
    return t;
}

int __cdecl NoDisc()
{
    return 0;
}

int __fastcall Run(D2ConfigStrc* pCfg)
{
    State& t = Server();
    t.sRealm = Argument("crossroads-realm");
    t.sKey = Argument("crossroads-key");
    t.sAddress = Argument("crossroads-address");
    if (t.sRealm.empty())
        t.sRealm = "127.0.0.1:6114";
    Log("game server starting, realm " + t.sRealm);

    // As the client loads (GameStart skips the archives in this mode; WINMAIN_LauncherRun loads the strings and
    // tables), with the tables' level files the server needs (DATATBLS_LoadAllTxts's second argument).
    if (!ARCHIVE_LoadArchives() || !ARCHIVE_LoadExpansionArchives(NoDisc, NoDisc, nullptr, pCfg))
    {
        Log("the game's archives didn't open");
        return 0;
    }
    STRTABLE_GetLanguage();
    if (!STRTABLE_LoadStringTables(nullptr, nullptr, FOG_IsExpansion()))
    {
        Log("the string tables didn't load");
        return 0;
    }
    DataTablesInitAll(nullptr, 1, 0);

    WSADATA tData;
    WSAStartup(MAKEWORD(2, 2), &tData);

    // The TCP/IP host's start (WINMAIN_StartSession, game type 6), with the realm's callbacks.
    SERVER_Initialize(0, 1);
    SERVER_SetMaxClientsPerGame(8);
    SERVER_SetHackListEnabled(0);
    GAME_SetServerCallbackFunctions(reinterpret_cast<D2ServerCallbackFunctions*>(&Table()));
    GAME_InitGameDataTable(&gtGameDataTable, gtGameList);
    GAME_Initialize();
    Log(std::string("game server up on port 4000") + (FOG_IsExpansion() ? ", expansion" : ""));

    // GAME_RunQServerThread's loop, with the link between passes.
    while (!t.bQuit)
    {
        GAME_ProcessNetworkMessages();
        for (auto& tReady : t.aReady)
            IBLIS_ServerClientReady(tReady.first, &tReady.second);
        t.aReady.clear();
        if (GAME_UpdateGamesProgress(1))
            GAME_UpdateClients(0, 0);
        PumpLink();
        Sleep(10);
    }
    Log("game server stopping");
    if (t.hLink != INVALID_SOCKET)
    {
        PumpLink();
        Disconnect("quit");
    }
    return 0;
}

IblisModeIface gtMode = {Run};
} // namespace

// The module slot's two functions (gaModeTable[2], engine/patches/0104-game-server.patch).
extern "C" IblisModeIface* __fastcall IBLIS_ServerModeCreate(void*)
{
    return &gtMode;
}

extern "C" void __cdecl IBLIS_ServerModeRelease()
{
}
