// The game server's security fixes (docs/SECURITY.md, ARCHITECTURE.md F5): 1.14d's bugs a client can use against the
// server or other players (crashes it can trigger, duplication, the server trusting what it sends) are fixed behind
// one setting. Gameplay bugs stay. The fixes are on wherever the server takes packets from the network (a TCP/IP
// game's host, a Crossroads game server) and off in single player, so the replays and single player stay 1.14d's:
//   -securityfixes     on everywhere, single player too
//   -nosecurityfixes   off everywhere: 1.14d's server as it was
// (or the same flags in IblisEngine.ini).
#include <windows.h>

#include <cctype>
#include <cstring>

extern "C" const char* IBLIS_CommandLine();   // Settings.cpp: the command line and the settings file's flags

// -1: the setting not read yet; 0 off; 1 on; 2 on with the network only. The fuzzer sets it (tools/fuzz).
extern "C" int gnIblisSecurityFixes = -1;

namespace
{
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
}

// Whether the fixes apply: bLocal is D2Net's NET_IsLocalConnection(), true in single player
extern "C" int IBLIS_SecurityFixes(int bLocal)
{
    if (gnIblisSecurityFixes < 0)
    {
        const char* szLine = IBLIS_CommandLine();
        gnIblisSecurityFixes = HasFlag(szLine, "nosecurityfixes") ? 0 : HasFlag(szLine, "securityfixes") ? 1 : 2;
    }
    return gnIblisSecurityFixes == 2 ? !bLocal : gnIblisSecurityFixes;
}
