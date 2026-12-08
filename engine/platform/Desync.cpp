// The online desync check (docs/DESYNC.md, ARCHITECTURE.md F2): an engine game server sends each engine client a
// checkpoint every few seconds, hashes of what the client mirrors exactly (its player's stats and the place of every
// item it owns), and the client compares them with its own on arrival. A difference is written to IblisDesync.txt on
// both sides: the client its own values, the server the values it hashed. The game code that hashes, sends and
// compares is engine/patches/0128-desync-check.patch; this file keeps the setting, which clients can take
// checkpoints, the last checkpoint of each, and the log.
//   (default)       on where the server takes packets from the network (a TCP/IP game's host, a Crossroads game
//                   server); off in single player
//   -desynccheck    on everywhere, single player too
//   -nodesynccheck  off: the client doesn't mark itself in its join packet and the server sends nothing
// (or the same flags in IblisEngine.ini).
#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <string>

extern "C" const char* IBLIS_CommandLine();   // Settings.cpp: the command line and the settings file's flags

namespace
{
// The join packet's product constant (nKey1), which 1.14d's server never reads: an engine client that takes
// checkpoints sends this in place of 1.14d's constant.
const unsigned int kEngineClientKey = 0x49424C01;   // "IBL", version 1

int gnSetting = -1;   // -1 not read yet, 0 off, 1 on, 2 on with the network only

struct Checkpoint
{
    int nFrame = -1;
    unsigned int nStats = 0, nItems = 0, nCount = 0;
    std::string sDetail;   // the values hashed, for the log
};

std::mutex gLock;
std::map<int, bool> gaEngineClients;      // the server's clients, by id: whether each takes checkpoints
std::map<int, Checkpoint> gaLastSent;     // the last checkpoint sent to each
HANDLE ghLog = INVALID_HANDLE_VALUE;
int gnLogged = 0;   // lines written this run: at most kMaxLines, so a lasting difference doesn't fill the disk
const int kMaxLines = 200;

bool HasFlag(const char* szLine, const char* szFlag)
{
    const size_t n = strlen(szFlag);
    for (const char* p = szLine; (p = strchr(p, '-')) != nullptr; ++p)
    {
        if ((p == szLine || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '"') && _strnicmp(p + 1, szFlag, n) == 0
            && (!p[1 + n] || isspace((unsigned char)p[1 + n]) || p[1 + n] == '"'))
            return true;
    }
    return false;
}

int Setting()
{
    if (gnSetting < 0)
    {
        const char* szLine = IBLIS_CommandLine();
        gnSetting = HasFlag(szLine, "nodesynccheck") ? 0 : HasFlag(szLine, "desynccheck") ? 1 : 2;
    }
    return gnSetting;
}

std::string ExeDir()
{
    char szPath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, szPath, MAX_PATH);
    std::string s = szPath;
    const size_t n = s.find_last_of("\\/");
    return n == std::string::npos ? std::string() : s.substr(0, n + 1);
}

void Log(const std::string& sText)   // gLock held
{
    if (gnLogged >= kMaxLines)
        return;
    const std::string sText2 = ++gnLogged == kMaxLines ? sText + " (the last line this run)" : sText;
    if (ghLog == INVALID_HANDLE_VALUE)
        ghLog = CreateFileA((ExeDir() + "IblisDesync.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                            OPEN_ALWAYS, 0, nullptr);
    if (ghLog == INVALID_HANDLE_VALUE)
        return;
    char szTime[32];
    const std::time_t n = std::time(nullptr);
    std::strftime(szTime, sizeof(szTime), "%Y-%m-%d %H:%M:%S ", std::localtime(&n));
    const std::string sLine = szTime + sText2 + "\r\n";
    DWORD nWritten = 0;
    WriteFile(ghLog, sLine.data(), static_cast<DWORD>(sLine.size()), &nWritten, nullptr);
}
}

// The server: whether to send checkpoints in this game. bLocal is D2Net's NET_IsLocalConnection(), true in single
// player.
extern "C" int IBLIS_DesyncCheck(int bLocal)
{
    const int n = Setting();
    return n == 2 ? !bLocal : n;
}

// The client: the join packet's product constant, 1.14d's or the engine client's mark.
extern "C" unsigned int IBLIS_DesyncJoinKey(unsigned int nKey)
{
    return Setting() ? kEngineClientKey : nKey;
}

// The server: a client joining, with its join packet's product constant.
extern "C" void IBLIS_DesyncJoin(int nClientId, unsigned int nKey)
{
    std::lock_guard<std::mutex> tGuard(gLock);
    gaEngineClients[nClientId] = nKey == kEngineClientKey;
    gaLastSent.erase(nClientId);
}

extern "C" int IBLIS_DesyncEngineClient(int nClientId)
{
    std::lock_guard<std::mutex> tGuard(gLock);
    const auto it = gaEngineClients.find(nClientId);
    return it != gaEngineClients.end() && it->second;
}

// The server: a checkpoint sent, and what it hashed.
extern "C" void IBLIS_DesyncSent(int nClientId, int nFrame, unsigned int nStats, unsigned int nItems,
                                 unsigned int nCount, const char* szDetail)
{
    std::lock_guard<std::mutex> tGuard(gLock);
    Checkpoint& t = gaLastSent[nClientId];
    t.nFrame = nFrame;
    t.nStats = nStats;
    t.nItems = nItems;
    t.nCount = nCount;
    t.sDetail = szDetail;
}

// The server: a client's report that its state differed from a checkpoint.
extern "C" void IBLIS_DesyncReported(int nClientId, const char* szName, int nFrame, unsigned int nStats,
                                     unsigned int nItems, unsigned int nCount)
{
    std::lock_guard<std::mutex> tGuard(gLock);
    const auto it = gaLastSent.find(nClientId);
    if (it == gaLastSent.end())
        return;   // no checkpoint was sent to it: a report it had no reason to send
    char sz[256];
    snprintf(sz, sizeof(sz), "server: client %d (%s) differs at frame %d: its stats %08X items %08X (%u items)",
             nClientId, szName ? szName : "", nFrame, nStats, nItems, nCount);
    std::string s = sz;
    if (it->second.nFrame == nFrame)
    {
        snprintf(sz, sizeof(sz), "; the server's stats %08X items %08X (%u items): ", it->second.nStats,
                 it->second.nItems, it->second.nCount);
        s += sz + it->second.sDetail;
    }
    else
        s += "; the server has moved past that checkpoint";
    Log(s);
}

// The client: its state differed from a checkpoint.
extern "C" void IBLIS_DesyncDiffered(int nFrame, unsigned int nServerStats, unsigned int nServerItems,
                                     unsigned int nServerCount, unsigned int nStats, unsigned int nItems,
                                     unsigned int nCount, const char* szDetail)
{
    std::lock_guard<std::mutex> tGuard(gLock);
    char sz[256];
    snprintf(sz, sizeof(sz),
             "client: differs from the server's checkpoint at frame %d: server stats %08X items %08X (%u items), "
             "client stats %08X items %08X (%u items): ",
             nFrame, nServerStats, nServerItems, nServerCount, nStats, nItems, nCount);
    Log(sz + std::string(szDetail ? szDetail : ""));
}
