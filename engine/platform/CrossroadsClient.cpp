// Crossroads in the game (docs/CROSSROADS.md, C5): the player's server list in place of Battle.net's gateways,
// each server's status, the server's own port, no version check or CD key sent, and Battle.net's name replaced
// by Crossroads in every string the game shows (engine/patches/0081-crossroads-client.patch).
//
// Crossroads.txt, next to the exe, holds the list: one server a line, "name<TAB>address" (address is a host
// name or IP, with ":port" when it isn't 6112), "#" starting a comment, and "current N" for the server picked
// last. It is written with one entry, this computer, when it doesn't exist. -crossroads ADDRESS adds a server
// for this run and picks it.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "WideText.h"

#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{
struct CrossroadsServer
{
    std::string sName, sAddress;
    std::string sStatus;   // " (3 on, 45ms)", " (offline)", or "" before the query: short, to fit the menu's button
};

struct CrossroadsState
{
    bool bRead = false;
    std::vector<CrossroadsServer> aServers;
    int nCurrent = 1;            // 1-based, as BNGatewayAccess counts
    int nPort = 6112;            // the port of the server being connected to
    std::string sList;           // the gateway list in BNGatewayAccess's format, rebuilt on each read
};

CrossroadsState& Crossroads()
{
    static CrossroadsState s;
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

std::string ListPath() { return ExeDir() + "Crossroads.txt"; }

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return std::string();
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// "host:port" into its parts; 6112 when there's no port.
void SplitAddress(const std::string& sAddress, std::string& sHost, int& nPort)
{
    sHost = sAddress;
    nPort = 6112;
    const size_t nColon = sAddress.rfind(':');
    if (nColon != std::string::npos && sAddress.find(':') == nColon)
    {
        const int n = std::atoi(sAddress.c_str() + nColon + 1);
        if (n > 0 && n < 65536)
        {
            sHost = sAddress.substr(0, nColon);
            nPort = n;
        }
    }
}

std::string CommandLineAddress()
{
    const char* szLine = GetCommandLineA();
    const char* p = szLine ? std::strstr(szLine, "-crossroads ") : nullptr;
    if (!p)
        return std::string();
    p += 12;
    while (*p == ' ')
        ++p;
    std::string s;
    while (*p && *p != ' ' && *p != '"')
        s += *p++;
    return s;
}

void WriteList(const CrossroadsState& t)
{
    std::string sText = "# Crossroads servers: one a line, name<TAB>address (\":port\" when it isn't 6112). docs/CROSSROADS.md\r\n";
    for (const auto& tServer : t.aServers)
        if (!tServer.sName.empty() && tServer.sName[0] != '-')
            sText += tServer.sName + "\t" + tServer.sAddress + "\r\n";
    sText += "current " + std::to_string(t.nCurrent) + "\r\n";
    HANDLE h = CreateFileA(ListPath().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD n = 0;
    WriteFile(h, sText.data(), static_cast<DWORD>(sText.size()), &n, nullptr);
    CloseHandle(h);
}

// One status query (the server's "CROSSROADS?" line): its users and the round trip, or "" for no answer.
std::string QueryStatus(const std::string& sAddress)
{
    std::string sHost;
    int nPort;
    SplitAddress(sAddress, sHost, nPort);
    addrinfo tHints = {};
    tHints.ai_family = AF_INET;
    tHints.ai_socktype = SOCK_STREAM;
    addrinfo* pResult = nullptr;
    if (getaddrinfo(sHost.c_str(), std::to_string(nPort).c_str(), &tHints, &pResult) != 0 || !pResult)
        return std::string();
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    std::string sLine;
    if (s != INVALID_SOCKET)
    {
        const DWORD nStart = GetTickCount();
        u_long nNonBlocking = 1;
        ioctlsocket(s, FIONBIO, &nNonBlocking);
        connect(s, pResult->ai_addr, static_cast<int>(pResult->ai_addrlen));
        fd_set tWrite;
        FD_ZERO(&tWrite);
        FD_SET(s, &tWrite);
        timeval tTimeout = {0, 800000};
        if (select(0, nullptr, &tWrite, nullptr, &tTimeout) == 1)
        {
            send(s, "CROSSROADS?\n", 12, 0);
            while (sLine.find('\n') == std::string::npos && GetTickCount() - nStart < 1500)
            {
                fd_set tRead;
                FD_ZERO(&tRead);
                FD_SET(s, &tRead);
                timeval tWait = {0, 100000};
                if (select(0, &tRead, nullptr, nullptr, &tWait) != 1)
                    continue;
                char aBuffer[512];
                const int n = recv(s, aBuffer, sizeof(aBuffer), 0);
                if (n <= 0)
                    break;
                sLine.append(aBuffer, static_cast<size_t>(n));
            }
            const DWORD nPing = GetTickCount() - nStart;
            if (sLine.compare(0, 11, "CROSSROADS ") == 0)
            {
                // CROSSROADS 1<TAB>name<TAB>users<TAB>games<TAB>motd
                std::vector<std::string> aFields;
                size_t a = 0;
                const std::string sBody = sLine.substr(0, sLine.find('\n'));
                for (;;)
                {
                    const size_t b = sBody.find('\t', a);
                    aFields.push_back(sBody.substr(a, b == std::string::npos ? std::string::npos : b - a));
                    if (b == std::string::npos)
                        break;
                    a = b + 1;
                }
                sLine = aFields.size() >= 4 ? " (" + aFields[2] + " on, " + std::to_string(nPing) + "ms)" : std::string();
            }
            else
                sLine.clear();
        }
        closesocket(s);
    }
    freeaddrinfo(pResult);
    return sLine;
}

void ReadList(CrossroadsState& t)
{
    t.aServers.clear();
    t.nCurrent = 1;
    std::string sText;
    HANDLE h = CreateFileA(ListPath().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE)
    {
        char aBuffer[4096];
        DWORD n = 0;
        while (ReadFile(h, aBuffer, sizeof(aBuffer), &n, nullptr) && n)
            sText.append(aBuffer, n);
        CloseHandle(h);
    }
    size_t a = 0;
    while (a < sText.size())
    {
        size_t b = sText.find('\n', a);
        if (b == std::string::npos)
            b = sText.size();
        const std::string sLine = Trim(sText.substr(a, b - a));
        a = b + 1;
        if (sLine.empty() || sLine[0] == '#')
            continue;
        if (sLine.compare(0, 8, "current ") == 0)
        {
            t.nCurrent = std::atoi(sLine.c_str() + 8);
            continue;
        }
        const size_t nTab = sLine.find('\t');
        if (nTab == std::string::npos)
            continue;
        CrossroadsServer tServer;
        tServer.sName = Trim(sLine.substr(0, nTab)).substr(0, 40);
        tServer.sAddress = Trim(sLine.substr(nTab + 1)).substr(0, 200);
        if (!tServer.sName.empty() && !tServer.sAddress.empty() && t.aServers.size() < 64)
            t.aServers.push_back(tServer);
    }
    if (t.aServers.empty())
    {
        t.aServers.push_back({"This computer", "localhost", ""});
        t.nCurrent = 1;
        WriteList(t);
    }
    const std::string sExtra = CommandLineAddress();
    if (!sExtra.empty())
    {
        t.aServers.push_back({"-crossroads " + sExtra, sExtra, ""});   // this run only: never written back
        t.nCurrent = static_cast<int>(t.aServers.size());
    }
    if (t.nCurrent < 1 || t.nCurrent > static_cast<int>(t.aServers.size()))
        t.nCurrent = 1;

    // Every server's status at once, up to about a second and a half.
    WSADATA tData;
    WSAStartup(MAKEWORD(2, 2), &tData);
    std::vector<std::thread> aThreads;
    for (auto& tServer : t.aServers)
        aThreads.emplace_back([&tServer] {
            const std::string s = QueryStatus(tServer.sAddress);
            tServer.sStatus = s.empty() ? " (offline)" : s;
        });
    for (auto& tThread : aThreads)
        tThread.join();
}

std::mutex& Lock()
{
    static std::mutex m;
    return m;
}
}

// BNGatewayAccess::Load: the gateway list in its own format: "1000", the current gateway as two digits, then
// each server's address, time zone ("0") and name, and an empty string. Its name carries its status.
extern "C" int IBLIS_CrossroadsGatewayList(const char** ppList, int* pnSize)
{
    std::lock_guard<std::mutex> tGuard(Lock());
    CrossroadsState& t = Crossroads();
    ReadList(t);
    t.bRead = true;
    std::string& s = t.sList;
    s.clear();
    s += "1000";
    s.push_back('\0');
    s += static_cast<char>('0' + t.nCurrent / 10);
    s += static_cast<char>('0' + t.nCurrent % 10);
    s.push_back('\0');
    for (const auto& tServer : t.aServers)
    {
        s += tServer.sAddress;
        s.push_back('\0');
        s += "0";
        s.push_back('\0');
        s += (tServer.sName + tServer.sStatus).substr(0, 63);
        s.push_back('\0');
    }
    s.push_back('\0');
    *ppList = s.data();
    *pnSize = static_cast<int>(s.size());
    return 1;
}

// BNGatewayAccess::Unload, when the player picked another server: kept in Crossroads.txt.
extern "C" void IBLIS_CrossroadsSetCurrent(int nGateway)
{
    std::lock_guard<std::mutex> tGuard(Lock());
    CrossroadsState& t = Crossroads();
    if (!t.bRead || nGateway < 1 || nGateway > static_cast<int>(t.aServers.size()))
        return;
    if (t.aServers[static_cast<size_t>(nGateway) - 1].sName.compare(0, 12, "-crossroads ") == 0)
        return;   // the command line's server isn't kept
    t.nCurrent = nGateway;
    WriteList(t);
}

// BNSEND_GetServerAddress: the address without its ":port", which is kept for the connection.
extern "C" void IBLIS_CrossroadsSplitAddress(char* szAddress, int nSize)
{
    std::string sHost;
    int nPort;
    SplitAddress(szAddress, sHost, nPort);
    Crossroads().nPort = nPort;
    if (static_cast<int>(sHost.size()) < nSize)
        std::memcpy(szAddress, sHost.c_str(), sHost.size() + 1);
}

extern "C" int IBLIS_CrossroadsPort()
{
    return Crossroads().nPort;
}

// Battle.net's name in a string the game shows, replaced by Crossroads: the text itself when it has none, else a
// copy kept for the game's life, one per string index.
extern "C" const wchar_t* IBLIS_CrossroadsRename(unsigned short nIndex, const wchar_t* pText)
{
    static const wchar_t* aSeen[0x10000];       // the text the copy was made from
    static IblisWideString* aCopies[0x10000];
    if (!pText)
        return pText;
    if (aSeen[nIndex] == pText)
        return aCopies[nIndex] ? IblisWidePtr(*aCopies[nIndex]) : pText;
    // A gateway is a Crossroads server.
    static const wchar_t* const kFrom[] = {L"Battle.net", L"BATTLE.NET", L"battle.net", L"Battle.Net", L"BattleNet", L"Battlenet", L"Gateway", L"GATEWAY", L"gateway"};
    static const wchar_t* const kTo[] = {L"Crossroads", L"CROSSROADS", L"crossroads", L"Crossroads", L"Crossroads", L"Crossroads", L"Server", L"SERVER", L"server"};
    IblisWideString s = IblisWide(pText);
    bool bChanged = false;
    for (size_t i = 0; i < sizeof(kFrom) / sizeof(kFrom[0]); ++i)
    {
        const IblisWideString sFrom = IblisWide(kFrom[i]);
        const IblisWideString sTo = IblisWide(kTo[i]);
        for (size_t n = s.find(sFrom); n != IblisWideString::npos; n = s.find(sFrom, n + sTo.size()))
        {
            s.replace(n, sFrom.size(), sTo);
            bChanged = true;
        }
    }
    std::lock_guard<std::mutex> tGuard(Lock());
    delete aCopies[nIndex];
    aCopies[nIndex] = bChanged ? new IblisWideString(s) : nullptr;
    aSeen[nIndex] = pText;
    return bChanged ? IblisWidePtr(*aCopies[nIndex]) : pText;
}
