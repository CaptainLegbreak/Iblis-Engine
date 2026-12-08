// Crossroads, the lobby server (docs/CROSSROADS.md): connections, the lobby and the game list.
#include "Crossroads.h"
#include "Server.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <random>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
static void CloseSocket(SocketHandle s) { closesocket(s); }
static bool WouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static void SetNonBlocking(SocketHandle s) { u_long n = 1; ioctlsocket(s, FIONBIO, &n); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
static void CloseSocket(SocketHandle s) { close(s); }
static bool WouldBlock() { return errno == EWOULDBLOCK || errno == EAGAIN; }
static void SetNonBlocking(SocketHandle s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#endif

namespace crossroads
{

static std::uint32_t Now() { return static_cast<std::uint32_t>(std::time(nullptr)); }

Server::Server(const Options& tOptions)
    : m_tOptions(tOptions), m_tAccounts(tOptions.sData.empty() ? std::string() : tOptions.sData + "/accounts.txt"),
      m_tCharacters(tOptions.sData.empty() ? std::string() : tOptions.sData + "/characters.txt")
{
    std::random_device tRandom;
    m_nSeed = tRandom();
}

Server::~Server()
{
    for (auto& tEntry : m_aClients)
        CloseSocket(tEntry.second.hSocket);
    if (m_hListen != kNoSocket)
        CloseSocket(m_hListen);
    if (m_hRealmListen != kNoSocket)
        CloseSocket(m_hRealmListen);
    if (m_hLinkListen != kNoSocket)
        CloseSocket(m_hLinkListen);
}

void Server::Log(const std::string& sText)
{
    if (m_tOptions.bLog)
        std::fprintf(stderr, "crossroads: %s\n", sText.c_str());
}

static SocketHandle ListenOn(int& nPort, bool bLocalOnly)
{
    SocketHandle h = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (h == kNoSocket)
        return kNoSocket;
    int nOn = 1;
    setsockopt(h, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&nOn), sizeof(nOn));
    sockaddr_in tAddress = {};
    tAddress.sin_family = AF_INET;
    tAddress.sin_port = htons(static_cast<unsigned short>(nPort));
    tAddress.sin_addr.s_addr = bLocalOnly ? htonl(INADDR_LOOPBACK) : htonl(INADDR_ANY);
    if (bind(h, reinterpret_cast<sockaddr*>(&tAddress), sizeof(tAddress)) != 0 || listen(h, 64) != 0)
    {
        CloseSocket(h);
        return kNoSocket;
    }
    socklen_t nLength = sizeof(tAddress);
    getsockname(h, reinterpret_cast<sockaddr*>(&tAddress), &nLength);
    nPort = ntohs(tAddress.sin_port);
    SetNonBlocking(h);
    return h;
}

bool Server::Listen()
{
#ifdef _WIN32
    WSADATA tData;
    WSAStartup(MAKEWORD(2, 2), &tData);
#endif
    m_hListen = ListenOn(m_tOptions.nPort, m_tOptions.bLocalOnly);
    if (m_hListen == kNoSocket)
        return false;
    // The realm (MCP) listens on its own port, the lobby's + 1 unless set.
    if (m_tOptions.nRealmPort == 0)
        m_tOptions.nRealmPort = m_tOptions.nPort + 1;
    m_hRealmListen = ListenOn(m_tOptions.nRealmPort, m_tOptions.bLocalOnly);
    if (m_hRealmListen == kNoSocket)
    {
        CloseSocket(m_hListen);
        m_hListen = kNoSocket;
        return false;
    }
    // The game servers (C8) connect on the realm's port + 1 unless set; without a link key, from this computer only.
    if (m_tOptions.nLinkPort == 0)
        m_tOptions.nLinkPort = m_tOptions.nRealmPort + 1;
    m_hLinkListen = ListenOn(m_tOptions.nLinkPort, m_tOptions.bLocalOnly || m_tOptions.sLinkKey.empty());
    if (m_hLinkListen == kNoSocket)
    {
        CloseSocket(m_hListen);
        CloseSocket(m_hRealmListen);
        m_hListen = m_hRealmListen = kNoSocket;
        return false;
    }
    Log("listening on port " + std::to_string(m_tOptions.nPort) + ", the realm on " + std::to_string(m_tOptions.nRealmPort) +
        ", game servers on " + std::to_string(m_tOptions.nLinkPort));
    return true;
}

// One pass: wait up to nTimeoutMs for traffic, then accept, read, answer and write.
void Server::Poll(int nTimeoutMs)
{
    fd_set tRead, tWrite;
    FD_ZERO(&tRead);
    FD_ZERO(&tWrite);
    SocketHandle nMax = (std::max)(m_hListen, (std::max)(m_hRealmListen, m_hLinkListen));
    FD_SET(m_hListen, &tRead);
    FD_SET(m_hRealmListen, &tRead);
    FD_SET(m_hLinkListen, &tRead);
    for (auto& tEntry : m_aClients)
    {
        FD_SET(tEntry.second.hSocket, &tRead);
        if (!tEntry.second.sOut.empty())
            FD_SET(tEntry.second.hSocket, &tWrite);
        if (tEntry.second.hSocket > nMax)
            nMax = tEntry.second.hSocket;
    }
    timeval tTimeout;
    tTimeout.tv_sec = nTimeoutMs / 1000;
    tTimeout.tv_usec = (nTimeoutMs % 1000) * 1000;
    if (select(static_cast<int>(nMax + 1), &tRead, &tWrite, nullptr, &tTimeout) <= 0)
        return;

    for (const SocketHandle hListen : {m_hListen, m_hRealmListen, m_hLinkListen})
    {
        if (!FD_ISSET(hListen, &tRead))
            continue;
        for (;;)
        {
            sockaddr_in tPeer = {};
            socklen_t nLength = sizeof(tPeer);
            const SocketHandle h = accept(hListen, reinterpret_cast<sockaddr*>(&tPeer), &nLength);
            if (h == kNoSocket)
                break;
            SetNonBlocking(h);
            int nOn = 1;
            setsockopt(h, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nOn), sizeof(nOn));
            Client& tClient = m_aClients[++m_nNextId];
            tClient.nId = m_nNextId;
            tClient.hSocket = h;
            tClient.nAddress = tPeer.sin_addr.s_addr;   // network order, as SID_GETADVLISTEX gives it
            tClient.nServerToken = static_cast<std::uint32_t>(std::mt19937(m_nSeed + m_nNextId)());
            tClient.bRealmSocket = hListen == m_hRealmListen;
            tClient.bLinkSocket = hListen == m_hLinkListen;
            if (tClient.bLinkSocket)
                tClient.eMode = Client::Link;
            sockaddr_in tLocal = {};
            socklen_t nLocalLength = sizeof(tLocal);
            getsockname(h, reinterpret_cast<sockaddr*>(&tLocal), &nLocalLength);
            tClient.nLocalAddress4 = tLocal.sin_addr.s_addr;
            Log("connection " + std::to_string(tClient.nId));
        }
    }

    std::vector<int> aClosed;
    for (auto& tEntry : m_aClients)
    {
        Client& tClient = tEntry.second;
        if (FD_ISSET(tClient.hSocket, &tRead))
        {
            char aBuffer[4096];
            for (;;)
            {
                const int n = static_cast<int>(recv(tClient.hSocket, aBuffer, sizeof(aBuffer), 0));
                if (n > 0)
                {
                    tClient.sIn.append(aBuffer, static_cast<size_t>(n));
                    continue;
                }
                if (n == 0 || !WouldBlock())
                    tClient.bClosing = true;
                break;
            }
            Receive(tClient);
        }
    }
    for (auto& tEntry : m_aClients)
    {
        Client& tClient = tEntry.second;
        while (!tClient.sOut.empty())
        {
            const int n = static_cast<int>(send(tClient.hSocket, tClient.sOut.data(), static_cast<int>(tClient.sOut.size()), 0));
            if (n <= 0)
            {
                if (!WouldBlock())
                    tClient.bClosing = true;
                break;
            }
            tClient.sOut.erase(0, static_cast<size_t>(n));
        }
        if (tClient.bClosing && (tClient.sOut.empty() || tClient.bDead))
            aClosed.push_back(tEntry.first);
    }
    for (int nId : aClosed)
        Drop(nId);
}

void Server::Drop(int nId)
{
    auto it = m_aClients.find(nId);
    if (it == m_aClients.end())
        return;
    Client& tClient = it->second;
    LeaveChannel(tClient);
    RemoveGamesOf(tClient);
    // A game server gone: its games are gone too.
    if (tClient.eMode == Client::Link)
    {
        for (size_t i = m_aRealmGames.size(); i-- > 0;)
            if (m_aRealmGames[i].nLink == nId)
            {
                Log("realm game \"" + m_aRealmGames[i].sName + "\" gone with its game server");
                m_aRealmGames.erase(m_aRealmGames.begin() + static_cast<long>(i));
            }
        for (size_t i = m_aCreates.size(); i-- > 0;)
            if (m_aCreates[i].tGame.nLink == nId)
            {
                auto it = m_aClients.find(m_aCreates[i].nClient);
                if (it != m_aClients.end())
                {
                    Writer w;
                    w.U16(m_aCreates[i].nMcpRequest);
                    w.U32(0);
                    w.U32(kGameServersDown);
                    SendRealm(it->second, kMcpCreateGame, w);
                }
                m_aCreates.erase(m_aCreates.begin() + static_cast<long>(i));
            }
    }
    Log("closed " + std::to_string(nId) + (tClient.sUser.empty() ? "" : " (" + tClient.sUser + ")"));
    CloseSocket(tClient.hSocket);
    m_aClients.erase(it);
}

void Server::Send(Client& tClient, std::uint8_t nId, const Writer& tBody)
{
    tClient.sOut += Packet(nId, tBody);
}

void Server::Receive(Client& tClient)
{
    if (tClient.eMode == Client::Link)
    {
        ReceiveLink(tClient);
        return;
    }
    if (tClient.eMode == Client::New && tClient.bRealmSocket)
    {
        if (tClient.sIn.empty())
            return;
        if (tClient.sIn[0] != 1)   // the realm's protocol byte is 1, as the lobby's
        {
            tClient.bClosing = true;
            tClient.bDead = true;
            return;
        }
        tClient.sIn.erase(0, 1);
        tClient.eMode = Client::Realm;
    }
    if (tClient.eMode == Client::Realm)
    {
        ReceiveRealm(tClient);
        return;
    }
    if (tClient.eMode == Client::New)
    {
        if (tClient.sIn.empty())
            return;
        // A status query for a server list (docs/CROSSROADS.md, C5): one text line, answered and closed.
        if (tClient.sIn[0] == 'C')
        {
            const size_t nEnd = tClient.sIn.find('\n');
            if (nEnd == std::string::npos)
                return;
            if (tClient.sIn.compare(0, 11, "CROSSROADS?") == 0)
                tClient.sOut += StatusLine();
            tClient.bClosing = true;
            tClient.sIn.clear();
            return;
        }
        // 1.14d's client opens with the protocol byte: 1 for the game protocol, 2 for a file transfer (BNFTP).
        // The text chat (3) isn't offered.
        if (tClient.sIn[0] == 2)
        {
            tClient.sIn.erase(0, 1);
            tClient.eMode = Client::Files;
        }
        else if (tClient.sIn[0] != 1)
        {
            tClient.bClosing = true;
            tClient.bDead = true;
            return;
        }
        else
        {
            tClient.sIn.erase(0, 1);
            tClient.eMode = Client::Game;
        }
    }
    if (tClient.eMode == Client::Files)
    {
        FileRequest(tClient);
        return;
    }
    while (tClient.sIn.size() >= 4)
    {
        if (static_cast<unsigned char>(tClient.sIn[0]) != 0xFF)
        {
            tClient.bClosing = true;
            tClient.bDead = true;
            return;
        }
        const size_t nLength = static_cast<unsigned char>(tClient.sIn[2]) | (static_cast<unsigned char>(tClient.sIn[3]) << 8);
        if (nLength < 4)
        {
            tClient.bClosing = true;
            tClient.bDead = true;
            return;
        }
        if (tClient.sIn.size() < nLength)
            return;
        const std::uint8_t nMessage = static_cast<unsigned char>(tClient.sIn[1]);
        const std::string sBody = tClient.sIn.substr(4, nLength - 4);
        tClient.sIn.erase(0, nLength);
        Handle(tClient, nMessage, sBody);
        if (tClient.bDead)
            return;
    }
}

// A BNFTP request, version 0x100 as 1.14d's client sends it (Source/D2BNClient, the file downloads): its length,
// the version, platform, product, banner id and extension, the start position, the local file time and the name.
// The answer is the header (its length, type 0, the file's size, the banner id and extension, the file time, the
// name) and the file's bytes; the connection then closes. Files come from the data folder's files/; the terms the
// client shows before an account is made are the server's own when there's no file for them.
void Server::FileRequest(Client& tClient)
{
    if (tClient.sIn.size() < 2)
        return;
    const size_t nLength = static_cast<unsigned char>(tClient.sIn[0]) | (static_cast<unsigned char>(tClient.sIn[1]) << 8);
    if (nLength < 32 || nLength > 1024)
    {
        tClient.bClosing = true;
        tClient.bDead = true;
        return;
    }
    if (tClient.sIn.size() < nLength)
        return;
    const std::string sRequest = tClient.sIn.substr(0, nLength);
    tClient.sIn.clear();
    Reader r(sRequest);
    r.U16();                            // length
    r.U16();                            // version
    r.U32();                            // platform
    r.U32();                            // product
    const std::uint32_t nBanner = r.U32();
    const std::uint32_t nExtension = r.U32();
    const std::uint32_t nStart = r.U32();
    r.U32(); r.U32();                   // the local file time
    std::string sName = r.Str();
    std::string sData;
    // Only a plain name: no folders, so nothing outside files/ is ever served.
    const bool bPlain = !sName.empty() && sName.find_first_of("/\\:") == std::string::npos && sName.find("..") == std::string::npos;
    bool bFound = false;
    if (bPlain && !m_tOptions.sData.empty())
    {
        std::ifstream tIn(m_tOptions.sData + "/files/" + sName, std::ios::binary);
        if (tIn)
        {
            std::stringstream ss;
            ss << tIn.rdbuf();
            sData = ss.str();
            bFound = true;
        }
    }
    // The terms: "termsofuse-*.txt", or "tos-unicode_*.txt", which 1.14d's client asks for, in UTF-16 with its
    // byte-order mark.
    const std::string sLower = Lower(sName);
    if (!bFound && (sLower.find("termsofuse") == 0 || sLower.find("tos") == 0))
    {
        const std::string sText = "Welcome to " + m_tOptions.sName + ", a Crossroads server run by a player, not by Blizzard Entertainment.\r\n"
                                  "Be kind to the other players. The server's owner may remove an account at any time.\r\n";
        if (sLower.find("unicode") != std::string::npos)
        {
            sData = "\xFF\xFE";
            for (char c : sText)
            {
                sData.push_back(c);
                sData.push_back('\0');
            }
        }
        else
            sData = sText;
        bFound = true;
    }
    Log("file \"" + sName + "\"" + (bFound ? "" : " (none)"));
    if (nStart < sData.size())
        sData = sData.substr(nStart);
    else
        sData.clear();
    Writer w;
    w.U16(static_cast<std::uint16_t>(2 + 2 + 4 + 4 + 4 + 8 + sName.size() + 1));
    w.U16(0);
    w.U32(static_cast<std::uint32_t>(sData.size()));
    w.U32(nBanner);
    w.U32(nExtension);
    w.U32(0); w.U32(0);                 // the file time
    w.Str(sName);
    tClient.sOut += w.s + sData;
    tClient.bClosing = true;
}

// --- The realm (MCP): a 3-byte header, a 16-bit length that includes it, then the id.
void Server::SendRealm(Client& tClient, std::uint8_t nId, const Writer& tBody)
{
    Writer w;
    w.U16(static_cast<std::uint16_t>(tBody.s.size() + 3));
    w.U8(nId);
    tClient.sOut += w.s + tBody.s;
}

void Server::ReceiveRealm(Client& tClient)
{
    while (tClient.sIn.size() >= 3)
    {
        const size_t nLength = static_cast<unsigned char>(tClient.sIn[0]) | (static_cast<unsigned char>(tClient.sIn[1]) << 8);
        if (nLength < 3)
        {
            tClient.bClosing = true;
            tClient.bDead = true;
            return;
        }
        if (tClient.sIn.size() < nLength)
            return;
        const std::uint8_t nMessage = static_cast<unsigned char>(tClient.sIn[2]);
        const std::string sBody = tClient.sIn.substr(3, nLength - 3);
        tClient.sIn.erase(0, nLength);
        HandleRealm(tClient, nMessage, sBody);
        if (tClient.bDead)
            return;
    }
}

void Server::HandleRealm(Client& tClient, std::uint8_t nMessage, const std::string& sBody)
{
    Reader r(sBody);
    if (nMessage == kMcpNull)
        return;
    if (nMessage == kMcpStartup)
    {
        // The cookie the lobby gave (SID_LOGONREALMEX), then the words it gave back and the unique name; the
        // engine's client then adds its multiplayer lock (C10): its token and lines.
        const std::uint32_t nCookie = r.U32();
        std::uint32_t nResult = 0x0C;   // "no Battle.net connection detected"
        for (size_t i = 0; i < m_aTickets.size(); ++i)
            if (m_aTickets[i].nCookie == nCookie && Now() - m_aTickets[i].nIssued < 120)
            {
                tClient.sAccount = m_aTickets[i].sAccount;
                tClient.sUser = m_aTickets[i].sUnique;
                tClient.pAccount = m_tAccounts.Find(tClient.sAccount);
                m_aTickets.erase(m_aTickets.begin() + static_cast<long>(i));
                nResult = tClient.pAccount ? 0 : 0x0C;
                break;
            }
        Reader tRest(sBody);
        tRest.n = 4 * 16;   // the cookie and the 15 words after it
        tRest.Str();         // the unique name
        const std::uint32_t nLockToken = tRest.U32();
        const std::string sLockLines = tRest.Str();
        tClient.nLockToken = tRest.bad ? 0 : nLockToken;
        tClient.sLock = tRest.bad ? std::string() : sLockLines.substr(0, 8192);
        Log("realm startup for \"" + tClient.sAccount + "\": " + std::to_string(nResult));
        Writer w;
        w.U32(nResult);
        // For the engine's client (1.14d reads the result only): the realm's games' lock, to name the mods that differ
        // (C10), and whether the realm is open (C11; 1: the player's own characters, kept on his computer).
        const Client* pLock = RealmLock();
        w.Str(pLock ? pLock->sLock : std::string());
        w.U8(m_tOptions.eCharacters == Options::OpenCharacters ? 1 : 0);
        SendRealm(tClient, kMcpStartup, w);
        if (nResult)
            tClient.bClosing = true;
        return;
    }
    if (!tClient.pAccount)
        return;   // nothing before the startup
    switch (nMessage)
    {
    case kMcpCharList:
    case kMcpCharList2:
    {
        // The account's characters. The request asks for up to so many; the answer gives how many were asked
        // for, how many there are, how many follow, and each: CHARLIST2 its expiry (90 days after it was last
        // played or made, as Battle.net kept them; Crossroads deletes none), then both its name and its select
        // record (the client reads these, CHARSEL_HandleCharList).
        const std::uint32_t nAsked = r.U32();
        std::vector<Character*> aMine;
        if (m_tOptions.eCharacters == Options::RealmCharacters)
            aMine = m_tCharacters.OfAccount(tClient.sAccount);
        // An open realm (C11): the player's own characters, as his client listed them at this logon.
        else
            for (auto& tEntry : m_aLocal)
            if (Lower(tEntry.second.tCharacter.sAccount) == Lower(tClient.sAccount))
                aMine.push_back(&tEntry.second.tCharacter);
        const size_t nGiven = std::min<size_t>(aMine.size(), std::min<std::uint32_t>(nAsked, 0xFF));
        Writer w;
        w.U16(static_cast<std::uint16_t>(nAsked));
        w.U32(static_cast<std::uint32_t>(aMine.size()));
        w.U16(static_cast<std::uint16_t>(nGiven));
        for (size_t i = 0; i < nGiven; ++i)
        {
            const Character& t = *aMine[i];
            if (nMessage == kMcpCharList2)
                w.U32((std::max)(t.nPlayed, t.nCreated) + 90 * 24 * 3600);
            w.Str(t.sName);
            w.Str(t.sPreview);
        }
        SendRealm(tClient, nMessage, w);
        return;
    }
    case kMcpCharCreate:
    {
        // The class (0 to 6), the save flags it asks for, the name. 0, 0x14 (the name is taken), 0x15 (not a name
        // the game allows; also when the account has its 18).
        const std::uint32_t nClass = r.U32();
        const std::uint16_t nFlags = static_cast<std::uint16_t>(r.U16() & (0x04 | 0x20 | 0x40));
        const std::string sName = r.Str();
        // An open realm keeps no characters: they're made in single player or a TCP/IP game (C11).
        std::uint32_t nResult = r.bad || nClass > 6 || m_tOptions.eCharacters == Options::OpenCharacters ? 0x15 : CheckCharacterName(sName);
        if (!nResult && FindLocal(sName))
            nResult = 0x14;
        if (!nResult && m_tCharacters.OfAccount(tClient.sAccount).size() >= 18)
            nResult = 0x15;
        if (!nResult)
        {
            Character t;
            t.sName = sName;
            t.sAccount = tClient.sAccount;
            t.nClass = nClass;
            t.nFlags = nFlags;
            t.sPreview = NewCharacterPreview(nClass, nFlags);
            t.nCreated = Now();
            if (!m_tCharacters.Add(t))
                nResult = 0x14;
            else
                tClient.sCharacter = t.sName;   // a character made is the one played (the client sends no logon after it)
        }
        Log(tClient.sAccount + " makes the character \"" + sName + "\" (class " + std::to_string(nClass) + ", flags " + std::to_string(nFlags) + "): " + std::to_string(nResult));
        Writer w;
        w.U32(nResult);
        SendRealm(tClient, kMcpCharCreate, w);
        return;
    }
    case kMcpCharLogon:
    {
        // A character of this account: 0; else 0x46 (not found).
        const std::string sName = r.Str();
        const Character* p = Playable(tClient.sAccount, sName);
        const std::uint32_t nResult = p ? 0 : 0x46;
        if (!nResult)
            tClient.sCharacter = p->sName;
        Log(tClient.sAccount + " logs on as \"" + sName + "\": " + std::to_string(nResult));
        Writer w;
        w.U32(nResult);
        SendRealm(tClient, kMcpCharLogon, w);
        return;
    }
    case kMcpCharDelete:
    {
        // The request id, then the name: the id and 0, or 0x49 (no such character of this account).
        const std::uint16_t nRequest = r.U16();
        const std::string sName = r.Str();
        const Character* p = m_tCharacters.Find(sName);
        std::uint32_t nResult = 0x49;
        if (p && Lower(p->sAccount) == Lower(tClient.sAccount))
        {
            m_tCharacters.Remove(sName);
            if (!m_tOptions.sData.empty())
                std::remove((m_tOptions.sData + "/characters/" + Lower(sName) + ".d2s").c_str());
            m_aMemorySaves.erase(Lower(sName));
            nResult = 0;
        }
        Log(tClient.sAccount + " deletes \"" + sName + "\": " + std::to_string(nResult));
        Writer w;
        w.U16(nRequest);
        w.U32(nResult);
        SendRealm(tClient, kMcpCharDelete, w);
        return;
    }
    case kMcpCharUpgrade:
    {
        // To the expansion: 0, or 0x46 (no such character of this account).
        const std::string sName = r.Str();
        Character* p = m_tCharacters.Find(sName);
        std::uint32_t nResult = 0x46;
        if (p && Lower(p->sAccount) == Lower(tClient.sAccount))
        {
            p->nFlags |= 0x20;
            if (p->sPreview.size() >= 28)   // the flags in the select record (after 2 + 11 + 1 + 11 + 1 bytes)
            {
                p->sPreview[26] = static_cast<char>((p->nFlags & 0x7F) | 0x80);
                p->sPreview[27] = static_cast<char>(((p->nFlags >> 7) & 0x7F) | 0x80);
            }
            m_tCharacters.Save();
            nResult = 0;
        }
        Writer w;
        w.U32(nResult);
        SendRealm(tClient, kMcpCharUpgrade, w);
        return;
    }
    case kMcpLocalCharacter:
        TakeLocal(tClient, r);
        return;
    case kMcpCreateGame:
        McpCreateGame(tClient, r);
        return;
    case kMcpJoinGame:
        McpJoinGame(tClient, r);
        return;
    case kMcpGameList:
        McpGameList(tClient, r);
        return;
    case kMcpGameInfo:
        McpGameInfo(tClient, r);
        return;
    case kMcpMotd:
    {
        Writer w;
        w.U8(0);
        w.Str(m_tOptions.sMotd.empty() ? "Welcome to " + m_tOptions.sRealm + "." : m_tOptions.sMotd);
        SendRealm(tClient, kMcpMotd, w);
        return;
    }
    default:
        Log("realm message 0x" + std::to_string(nMessage) + " from " + tClient.sAccount + " not answered yet");
        return;
    }
}

std::string Server::StatusLine() const
{
    int nUsers = 0;
    for (const auto& tEntry : m_aClients)
        nUsers += !tEntry.second.sUser.empty() && tEntry.second.eMode == Client::Game;   // the realm's connections aren't more users
    return "CROSSROADS 1\t" + m_tOptions.sName + "\t" + std::to_string(nUsers) + "\t" + std::to_string(m_aGames.size()) + "\t" + m_tOptions.sMotd + "\n";
}

// --- Messages.
void Server::Handle(Client& tClient, std::uint8_t nMessage, const std::string& sBody)
{
    Reader r(sBody);
    // Until the client has logged on, only the connection's own messages are answered.
    const bool bLoggedOn = tClient.pAccount != nullptr;
    switch (nMessage)
    {
    case kNull:
        return;
    case kPing:
        if (r.U32() == tClient.nServerToken && tClient.nPingSentMs)
            tClient.nPing = static_cast<int>(Clock() - tClient.nPingSentMs);
        return;
    case kAuthInfo:
    {
        r.U32();   // protocol
        r.U32();   // platform
        tClient.nProduct = r.U32();
        r.U32();   // version
        r.U32();   // language
        tClient.nLocalAddress = r.U32();
        Writer tPing;
        tPing.U32(tClient.nServerToken);
        tClient.nPingSentMs = Clock();
        Send(tClient, kPing, tPing);
        // The logon type 0 asks for Battle.net's older logons (SID_LOGONRESPONSE2 and SID_CREATEACCOUNT2), which
        // 1.14d's client still sends; the version check names no archive (the engine's client skips it, C5).
        Writer w;
        w.U32(0);                       // logon type
        w.U32(tClient.nServerToken);
        w.U32(0);                       // UDP value
        w.U32(0); w.U32(0);             // the version archive's file time
        w.Str("crossroads");
        w.Str("Crossroads " + std::string(kVersion));
        Send(tClient, kAuthInfo, w);
        return;
    }
    case kAuthCheck:
    {
        // An open server: no CD key or version is checked against anything.
        tClient.bChecked = true;
        Writer w;
        w.U32(0);
        w.Str("");
        Send(tClient, kAuthCheck, w);
        return;
    }
    case kGetFileTime:
    {
        const std::uint32_t nRequest = r.U32();
        const std::uint32_t nUnknown = r.U32();
        const std::string sFile = r.Str();
        Writer w;
        w.U32(nRequest);
        w.U32(nUnknown);
        w.U32(0); w.U32(0);
        w.Str(sFile);
        Send(tClient, kGetFileTime, w);
        return;
    }
    case kCreateAccount2:
    {
        Digest tHash;
        r.Bytes(tHash.a, 20);
        const std::string sName = r.Str();
        std::uint32_t nStatus = r.bad ? 2 : CheckAccountName(sName);
        if (!nStatus && !tClient.bChecked)
            nStatus = 2;
        if (!nStatus && !m_tAccounts.Create(sName, tHash))
            nStatus = 4;   // the name is taken
        Log("create account \"" + sName + "\": " + std::to_string(nStatus));
        Writer w;
        w.U32(nStatus);
        w.Str("");
        Send(tClient, kCreateAccount2, w);
        return;
    }
    case kLogonResponse2:
    {
        const std::uint32_t nClientToken = r.U32();
        const std::uint32_t nServerToken = r.U32();
        Digest tProof;
        r.Bytes(tProof.a, 20);
        const std::string sName = r.Str();
        std::uint32_t nStatus = 0;
        Account* pAccount = m_tAccounts.Find(sName);
        if (!pAccount || r.bad || !tClient.bChecked)
            nStatus = 1;   // no such account
        else if (nServerToken != tClient.nServerToken || !(LogonProof(nClientToken, nServerToken, pAccount->tHash) == tProof))
            nStatus = 2;   // wrong password
        if (!nStatus)
        {
            tClient.pAccount = pAccount;
            tClient.sAccount = pAccount->sName;
        }
        Log("logon \"" + sName + "\": " + std::to_string(nStatus));
        Writer w;
        w.U32(nStatus);
        w.Str("");
        Send(tClient, kLogonResponse2, w);
        return;
    }
    case kQueryRealms2:
    {
        // One realm: this server's (docs/CROSSROADS.md, C6). The client lists its name and description.
        Writer w;
        w.U32(0);
        w.U32(1);
        w.U32(1);
        w.Str(m_tOptions.sRealm);
        w.Str(m_tOptions.sRealmDescription);
        Send(tClient, kQueryRealms2, w);
        return;
    }
    case kNewsInfo:
    {
        Writer w;   // the message of the day, as Battle.net's entry with time stamp 0
        w.U8(1);
        w.U32(Now());
        w.U32(0);
        w.U32(0);
        w.U32(0);
        w.Str(m_tOptions.sMotd.empty() ? "Welcome to " + m_tOptions.sName + "." : m_tOptions.sMotd);
        Send(tClient, kNewsInfo, w);
        return;
    }
    default:
        break;
    }
    if (!bLoggedOn)
        return;   // the lobby needs a logon; anything else before it is ignored

    switch (nMessage)
    {
    case kEnterChat:
    {
        r.Str();   // the name the client asks for: an open account's is its account name
        tClient.sStat = r.Str();
        tClient.sUser = UniqueName(tClient.sAccount, tClient.nId);
        Writer w;
        w.Str(tClient.sUser);
        w.Str(tClient.sStat);
        w.Str(tClient.sAccount);
        Send(tClient, kEnterChat, w);
        return;
    }
    case kGetChannelList:
    {
        Writer w;
        for (const std::string& sChannel : Channels())
            w.Str(sChannel);
        w.Str("");
        Send(tClient, kGetChannelList, w);
        return;
    }
    case kJoinChannel:
    {
        const std::uint32_t nFlags = r.U32();
        std::string sChannel = r.Str();
        if (nFlags != 0 || sChannel.empty())
            sChannel = kDefaultChannel;   // the first join, or a product's home channel
        JoinChannel(tClient, sChannel);
        return;
    }
    case kLeaveChat:
        LeaveChannel(tClient);
        return;
    case kChatCommand:
        ChatCommand(tClient, r.Str());
        return;
    case kGetAdvListEx:
        GameList(tClient, r);
        return;
    case kStartAdvEx3:
        StartGame(tClient, r);
        return;
    case kStopAdv:
        RemoveGamesOf(tClient);
        return;
    case kNotifyJoin:
    {
        r.U32();   // product
        r.U32();   // version
        tClient.sGame = r.Str();
        Log(tClient.sUser + " is in the game \"" + tClient.sGame + "\"");
        return;
    }
    case kLeaveGame:
        tClient.sGame.clear();
        return;
    case kLogonRealmEx:
    {
        // The client proves itself with the hash of its token, the server's and the hash of the realm's password,
        // which 1.14d's client always gives as "password" (MAINMENUS, the realm logon).
        const std::uint32_t nClientToken = r.U32();
        Digest tProof;
        r.Bytes(tProof.a, 20);
        const std::string sRealm = r.Str();
        const std::string sPassword = "password";
        const Digest tExpected = LogonProof(nClientToken, tClient.nServerToken, BrokenSha1(sPassword.data(), sPassword.size()));
        Writer w;
        if (r.bad || Lower(sRealm) != Lower(m_tOptions.sRealm) || !(tExpected == tProof))
        {
            Log(tClient.sUser + " is refused the realm \"" + sRealm + "\"");
            w.U32(0);
            w.U32(0x80000002);   // realm logon failed
            Send(tClient, kLogonRealmEx, w);
            return;
        }
        RealmTicket tTicket;
        tTicket.nCookie = static_cast<std::uint32_t>(std::mt19937(m_nSeed ^ (tClient.nServerToken + nClientToken))());
        tTicket.sAccount = tClient.sAccount;
        tTicket.sUnique = tClient.sUser.empty() ? tClient.sAccount : tClient.sUser;   // 1.14d asks before entering chat
        tTicket.nIssued = Now();
        m_aTickets.push_back(tTicket);
        if (m_aTickets.size() > 256)
            m_aTickets.erase(m_aTickets.begin());
        Log(tTicket.sUnique + " goes to the realm \"" + m_tOptions.sRealm + "\"");
        // The cookie, the status, two words the client sends back, the realm's address and port (both in network
        // order: the client turns the port round with ntohs as it takes the reply, BNSEND_SetRealmLogonReply),
        // twelve more words it sends back, and the unique name.
        w.U32(tTicket.nCookie);
        w.U32(0);
        w.U32(0);
        w.U32(0);
        w.Bytes(&tClient.nLocalAddress4, 4);
        w.U8(static_cast<std::uint8_t>(m_tOptions.nRealmPort >> 8));
        w.U8(static_cast<std::uint8_t>(m_tOptions.nRealmPort & 0xFF));
        w.U16(0);
        for (int i = 0; i < 12; ++i)
            w.U32(i == 0 ? tTicket.nCookie : 0);
        w.Str(tTicket.sUnique);
        Send(tClient, kLogonRealmEx, w);
        return;
    }
    case kSetLock:
    {
        const std::uint32_t nToken = r.U32();
        const std::string sLock = r.Str();
        if (r.bad || sLock.size() > 8192)
            return;
        tClient.nLockToken = nToken;
        tClient.sLock = sLock;
        for (auto& tGame : m_aGames)
            if (tGame.nHost == tClient.nId)
            {
                tGame.nLockToken = nToken;
                tGame.sLock = sLock;
            }
        return;
    }
    case kGameLock:
    {
        const std::string sName = r.Str();
        const Game* pFound = nullptr;
        for (const auto& tGame : m_aGames)
            if (Lower(tGame.sName) == Lower(sName))
                pFound = &tGame;
        Writer w;
        w.Str(sName);
        w.U32(pFound ? 1 : 0);
        w.U32(pFound ? pFound->nLockToken : 0);
        w.Str(pFound ? pFound->sLock : std::string());
        Send(tClient, kGameLock, w);
        return;
    }
    case kReadUserData:
    {
        const std::uint32_t nAccounts = r.U32();
        const std::uint32_t nKeys = r.U32();
        const std::uint32_t nRequest = r.U32();
        Writer w;   // profiles aren't kept yet (C4): every value empty
        w.U32(nAccounts);
        w.U32(nKeys);
        w.U32(nRequest);
        for (std::uint32_t i = 0; i < nAccounts * nKeys && i < 1024; ++i)
            w.Str("");
        Send(tClient, kReadUserData, w);
        return;
    }
    default:
        return;   // ads, the locale and the rest: nothing to answer
    }
}

std::string Server::UniqueName(const std::string& sAccount, int nId) const
{
    // An account logged on twice gets "#2", "#3"..., as Battle.net did.
    int nCopies = 0;
    for (const auto& tEntry : m_aClients)
        if (tEntry.first != nId && !tEntry.second.sUser.empty() && Lower(tEntry.second.sAccount) == Lower(sAccount))
            ++nCopies;
    return nCopies ? sAccount + "#" + std::to_string(nCopies + 1) : sAccount;
}

// --- Channels and chat.
std::vector<std::string> Server::Channels() const
{
    std::vector<std::string> aOut = {kDefaultChannel};
    for (const auto& tEntry : m_aClients)
        if (!tEntry.second.sChannel.empty() && std::find(aOut.begin(), aOut.end(), tEntry.second.sChannel) == aOut.end())
            aOut.push_back(tEntry.second.sChannel);
    return aOut;
}

void Server::Event(Client& tTo, std::uint32_t nEvent, std::uint32_t nFlags, int nPing, const std::string& sUser, const std::string& sText)
{
    Writer w;
    w.U32(nEvent);
    w.U32(nFlags);
    w.U32(static_cast<std::uint32_t>(nPing));
    w.U32(0);   // IP address, account number, registration authority: unused since 1999
    w.U32(0);
    w.U32(0);
    w.Str(sUser);
    w.Str(sText);
    Send(tTo, kChatEvent, w);
}

void Server::Info(Client& tTo, const std::string& sText) { Event(tTo, kEvInfo, 0, 0, "", sText); }
void Server::Error(Client& tTo, const std::string& sText) { Event(tTo, kEvError, 0, 0, "", sText); }

Client* Server::FindUser(const std::string& sName)
{
    for (auto& tEntry : m_aClients)
        if (!tEntry.second.sUser.empty() && Lower(tEntry.second.sUser) == Lower(sName))
            return &tEntry.second;
    // An account name finds its first logon.
    for (auto& tEntry : m_aClients)
        if (!tEntry.second.sUser.empty() && Lower(tEntry.second.sAccount) == Lower(sName))
            return &tEntry.second;
    return nullptr;
}

void Server::JoinChannel(Client& tClient, const std::string& sChannel)
{
    if (sChannel.size() > 31)
    {
        Error(tClient, "That channel name is too long.");
        return;
    }
    LeaveChannel(tClient);
    tClient.sChannel = sChannel;
    Event(tClient, kEvChannel, 0, 0, "", sChannel);
    for (auto& tEntry : m_aClients)
    {
        Client& tOther = tEntry.second;
        if (tOther.sChannel != sChannel)
            continue;
        Event(tClient, kEvShowUser, 0, tOther.nPing, tOther.sUser, tOther.sStat);
        if (&tOther != &tClient)
            Event(tOther, kEvJoin, 0, tClient.nPing, tClient.sUser, tClient.sStat);
    }
    tClient.bInChat = true;
}

void Server::LeaveChannel(Client& tClient)
{
    if (tClient.sChannel.empty())
        return;
    const std::string sChannel = tClient.sChannel;
    tClient.sChannel.clear();
    for (auto& tEntry : m_aClients)
        if (tEntry.second.sChannel == sChannel)
            Event(tEntry.second, kEvLeave, 0, tClient.nPing, tClient.sUser, "");
}

static std::string Word(std::string& sRest)
{
    const size_t nStart = sRest.find_first_not_of(' ');
    if (nStart == std::string::npos)
    {
        sRest.clear();
        return std::string();
    }
    const size_t nEnd = sRest.find(' ', nStart);
    std::string sWord = sRest.substr(nStart, nEnd == std::string::npos ? std::string::npos : nEnd - nStart);
    sRest = nEnd == std::string::npos ? std::string() : sRest.substr(nEnd + 1);
    return sWord;
}

void Server::Whisper(Client& tFrom, const std::string& sTo, const std::string& sText)
{
    Client* pTo = FindUser(sTo);
    if (!pTo)
    {
        Error(tFrom, "That user is not logged on.");
        return;
    }
    if (sText.empty())
        return;
    Event(*pTo, kEvWhisper, 0, tFrom.nPing, tFrom.sUser, sText);
    Event(tFrom, kEvWhisperSent, 0, pTo->nPing, pTo->sUser, sText);
    pTo->sLastWhisperFrom = tFrom.sUser;
}

std::string Server::Where(const Client& tClient) const
{
    if (!tClient.sGame.empty())
        return "in the game " + tClient.sGame;
    if (!tClient.sChannel.empty())
        return "in the channel " + tClient.sChannel;
    return "logged on";
}

void Server::ChatCommand(Client& tClient, const std::string& sLine)
{
    if (sLine.empty() || sLine.size() > 255)
        return;
    if (sLine[0] != '/')
    {
        if (tClient.sChannel.empty())
            return;
        for (auto& tEntry : m_aClients)
            if (tEntry.second.sChannel == tClient.sChannel && &tEntry.second != &tClient)
                Event(tEntry.second, kEvTalk, 0, tClient.nPing, tClient.sUser, sLine);
        return;
    }
    std::string sRest = sLine.substr(1);
    const std::string sCommand = Lower(Word(sRest));
    if (sCommand == "w" || sCommand == "whisper" || sCommand == "m" || sCommand == "msg")
    {
        const std::string sTo = Word(sRest);
        Whisper(tClient, sTo, sRest);
    }
    else if (sCommand == "r" || sCommand == "reply")
    {
        if (tClient.sLastWhisperFrom.empty())
            Error(tClient, "No one has whispered you yet.");
        else
            Whisper(tClient, tClient.sLastWhisperFrom, sRest);
    }
    else if (sCommand == "me" || sCommand == "emote")
    {
        for (auto& tEntry : m_aClients)
            if (tEntry.second.sChannel == tClient.sChannel && !tClient.sChannel.empty())
                Event(tEntry.second, kEvEmote, 0, tClient.nPing, tClient.sUser, sRest);
    }
    else if (sCommand == "j" || sCommand == "join" || sCommand == "channel")
    {
        if (sRest.empty())
            Error(tClient, "Which channel?");
        else
            JoinChannel(tClient, sRest);
    }
    else if (sCommand == "rejoin" || sCommand == "resign")
    {
        if (!tClient.sChannel.empty())
            JoinChannel(tClient, std::string(tClient.sChannel));
    }
    else if (sCommand == "who")
    {
        const std::string sChannel = sRest.empty() ? tClient.sChannel : sRest;
        std::string sList;
        for (const auto& tEntry : m_aClients)
            if (tEntry.second.sChannel == sChannel)
                sList += (sList.empty() ? "" : ", ") + tEntry.second.sUser;
        Info(tClient, sList.empty() ? "No one is in " + sChannel + "." : "Users in " + sChannel + ": " + sList);
    }
    else if (sCommand == "whoami")
        Info(tClient, "You are " + tClient.sUser + ", " + Where(tClient) + ".");
    else if (sCommand == "whois" || sCommand == "where" || sCommand == "whereis")
    {
        const Client* pOther = FindUser(Word(sRest));
        Info(tClient, pOther ? pOther->sUser + " is " + Where(*pOther) + "." : "That user is not logged on.");
    }
    else if (sCommand == "users")
    {
        int n = 0;
        for (const auto& tEntry : m_aClients)
            n += !tEntry.second.sUser.empty();
        Info(tClient, "There are " + std::to_string(n) + " users on " + m_tOptions.sName + " and " + std::to_string(m_aGames.size()) + " games.");
    }
    else if (sCommand == "time")
    {
        char szTime[64];
        const std::time_t t = std::time(nullptr);
        std::strftime(szTime, sizeof(szTime), "%Y-%m-%d %H:%M UTC", std::gmtime(&t));
        Info(tClient, std::string("Server time: ") + szTime);
    }
    else if (sCommand == "f" || sCommand == "friends")
        FriendsCommand(tClient, sRest);
    else if (sCommand == "help" || sCommand == "?")
        Info(tClient, "Commands: /w name text, /r text, /me text, /join channel, /who, /whoami, /whois name, /users, /time, /f add|remove|list|msg.");
    else
        Error(tClient, "That is not a command.");
}

void Server::FriendsCommand(Client& tClient, std::string sRest)
{
    const std::string sWhat = Lower(Word(sRest));
    std::vector<std::string>& aFriends = tClient.pAccount->aFriends;
    if (sWhat == "a" || sWhat == "add")
    {
        const std::string sName = Word(sRest);
        Account* pOther = m_tAccounts.Find(sName);
        if (!pOther)
            Error(tClient, "There is no account named " + sName + ".");
        else if (Lower(pOther->sName) == Lower(tClient.sAccount))
            Error(tClient, "You can't add yourself.");
        else if (std::find_if(aFriends.begin(), aFriends.end(), [&](const std::string& s) { return Lower(s) == Lower(sName); }) != aFriends.end())
            Error(tClient, pOther->sName + " is already your friend.");
        else if (aFriends.size() >= 25)
            Error(tClient, "Your friends list is full.");
        else
        {
            aFriends.push_back(pOther->sName);
            m_tAccounts.Save();
            Info(tClient, "Added " + pOther->sName + " to your friends list.");
        }
    }
    else if (sWhat == "r" || sWhat == "rem" || sWhat == "remove" || sWhat == "d" || sWhat == "del")
    {
        const std::string sName = Word(sRest);
        const auto it = std::find_if(aFriends.begin(), aFriends.end(), [&](const std::string& s) { return Lower(s) == Lower(sName); });
        if (it == aFriends.end())
            Error(tClient, sName + " is not your friend.");
        else
        {
            Info(tClient, "Removed " + *it + " from your friends list.");
            aFriends.erase(it);
            m_tAccounts.Save();
        }
    }
    else if (sWhat == "l" || sWhat == "list" || sWhat.empty())
    {
        if (aFriends.empty())
            Info(tClient, "Your friends list is empty.");
        for (size_t i = 0; i < aFriends.size(); ++i)
        {
            const Client* pOther = FindUser(aFriends[i]);
            Info(tClient, std::to_string(i + 1) + ": " + aFriends[i] + ", " + (pOther ? Where(*pOther) : std::string("offline")) + ".");
        }
    }
    else if (sWhat == "m" || sWhat == "msg")
    {
        for (const std::string& sFriend : aFriends)
            if (Client* pOther = FindUser(sFriend))
                Event(*pOther, kEvWhisper, 0, tClient.nPing, tClient.sUser, sRest);
        Info(tClient, "Your message was sent to your friends who are on.");
    }
    else
        Error(tClient, "Use /f add name, /f remove name, /f list or /f msg text.");
}

// --- Games (SID_STARTADVEX3, SID_GETADVLISTEX).
void Server::StartGame(Client& tClient, Reader& r)
{
    const std::uint32_t nState = r.U32();
    r.U32();   // elapsed
    const std::uint16_t nType = r.U16();
    const std::uint16_t nSubType = r.U16();
    r.U32();   // provider version
    r.U32();   // ladder
    const std::string sName = r.Str();
    const std::string sPassword = r.Str();
    const std::string sStat = r.Str();
    Writer w;
    if (r.bad || sName.empty() || sName.size() > 31)
    {
        w.U32(1);
        Send(tClient, kStartAdvEx3, w);
        return;
    }
    Game* pGame = nullptr;
    for (auto& tGame : m_aGames)
        if (Lower(tGame.sName) == Lower(sName))
            pGame = &tGame;
    if (pGame && pGame->nHost != tClient.nId)
    {
        w.U32(1);   // the name is in use
        Send(tClient, kStartAdvEx3, w);
        return;
    }
    if (!pGame)
    {
        RemoveGamesOf(tClient);   // one game listed per player
        m_aGames.push_back(Game());
        pGame = &m_aGames.back();
        pGame->nCreated = Now();
        Log(tClient.sUser + " creates the game \"" + sName + "\"");
    }
    pGame->sName = sName;
    pGame->sPassword = sPassword;
    pGame->sStat = sStat;
    pGame->nType = nType;
    pGame->nSubType = nSubType;
    pGame->nState = nState;
    pGame->nHost = tClient.nId;
    pGame->sHost = tClient.sUser;
    pGame->nAddress = tClient.nAddress;
    pGame->nPort = kGamePort;
    pGame->nLockToken = tClient.nLockToken;
    pGame->sLock = tClient.sLock;
    w.U32(0);
    Send(tClient, kStartAdvEx3, w);
}

void Server::RemoveGamesOf(Client& tClient)
{
    for (size_t i = 0; i < m_aGames.size();)
    {
        if (m_aGames[i].nHost == tClient.nId)
        {
            Log("the game \"" + m_aGames[i].sName + "\" is gone");
            m_aGames.erase(m_aGames.begin() + static_cast<long>(i));
        }
        else
            ++i;
    }
}

void Server::GameList(Client& tClient, Reader& r)
{
    r.U16();   // game type
    r.U16();   // sub type
    r.U32();   // viewing filter
    r.U32();   // reserved
    const std::uint32_t nWanted = r.U32();
    const std::string sName = r.Str();
    const std::string sPassword = r.Str();
    r.Str();   // statstring filter
    std::vector<const Game*> aGames;
    std::uint32_t nStatus = 0;
    if (!sName.empty())
    {
        // A request for one game by name: how 1.14d's client finds the host it joins.
        const Game* pFound = nullptr;
        for (const auto& tGame : m_aGames)
            if (Lower(tGame.sName) == Lower(sName))
                pFound = &tGame;
        if (!pFound)
            nStatus = 1;   // no such game
        else if (pFound->sPassword != sPassword)
            nStatus = 2;   // wrong password
        else
            aGames.push_back(pFound);
    }
    else
    {
        for (const auto& tGame : m_aGames)
            if (tGame.sPassword.empty() && aGames.size() < std::min<std::uint32_t>(nWanted ? nWanted : 20, 64))
                aGames.push_back(&tGame);
    }
    Writer w;
    w.U32(static_cast<std::uint32_t>(aGames.size()));
    if (aGames.empty())
        w.U32(nStatus);
    for (const Game* pGame : aGames)
    {
        w.U16(pGame->nType);
        w.U16(pGame->nSubType);
        w.U32(0x409);              // language
        w.U16(2);                  // AF_INET
        w.U8(static_cast<std::uint8_t>(pGame->nPort >> 8));   // the port, in network order
        w.U8(static_cast<std::uint8_t>(pGame->nPort & 0xFF));
        w.Bytes(&pGame->nAddress, 4);
        w.U32(0);
        w.U32(0);
        w.U32(pGame->nState);
        w.U32(Now() - pGame->nCreated);
        w.Str(pGame->sName);
        w.Str(pGame->sPassword);
        w.Str(pGame->sStat);
    }
    Send(tClient, kGetAdvListEx, w);
}

std::uint64_t Server::Clock()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}


// --- The realm's games (docs/CROSSROADS.md, C8). The game servers connect on the link port and speak lines of
// tab-separated fields (engine/platform/GameServer.cpp has the list); the realm keeps the games, the saves and who
// may join.

static std::vector<std::string> SplitTabs(const std::string& sLine)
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

static std::string LinkHex(const std::string& s)
{
    static const char* k = "0123456789ABCDEF";
    std::string t;
    t.reserve(s.size() * 2);
    for (unsigned char c : s)
    {
        t += k[c >> 4];
        t += k[c & 15];
    }
    return t;
}

static bool LinkUnhex(const std::string& s, std::string& t)
{
    t.clear();
    if (s.size() % 2)
        return false;
    for (size_t i = 0; i < s.size(); i += 2)
    {
        int n = 0;
        for (int j = 0; j < 2; ++j)
        {
            const char c = s[i + j];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d < 0)
                return false;
            n = n * 16 + d;
        }
        t.push_back(static_cast<char>(n));
    }
    return true;
}

static std::string Field(std::string s)
{
    for (char& c : s)
        if (c == '\t' || c == '\r' || c == '\n')
            c = ' ';
    return s;
}

void Server::SendLink(Client& tLink, const std::vector<std::string>& a)
{
    std::string sLine;
    for (size_t i = 0; i < a.size(); ++i)
        sLine += (i ? "\t" : "") + a[i];
    tLink.sOut += sLine + "\n";
}

void Server::ReceiveLink(Client& tClient)
{
    for (;;)
    {
        const size_t nEnd = tClient.sIn.find('\n');
        if (nEnd == std::string::npos)
        {
            if (tClient.sIn.size() > (1u << 20))   // no line is that long
            {
                tClient.bClosing = true;
                tClient.bDead = true;
            }
            return;
        }
        std::string sLine = tClient.sIn.substr(0, nEnd);
        tClient.sIn.erase(0, nEnd + 1);
        if (!sLine.empty() && sLine.back() == '\r')
            sLine.pop_back();
        HandleLink(tClient, SplitTabs(sLine));
        if (tClient.bDead)
            return;
    }
}

const Client* Server::RealmLock() const
{
    for (const auto& tEntry : m_aClients)
        if (tEntry.second.eMode == Client::Link && tEntry.second.bLinked && !tEntry.second.bClosing)
            return &tEntry.second;
    return nullptr;
}

RealmGame* Server::FindRealmGame(const std::string& sName)
{
    for (RealmGame& t : m_aRealmGames)
        if (Lower(t.sName) == Lower(sName))
            return &t;
    return nullptr;
}

// A character's games: its difficulty comes with the request; hardcore, expansion and ladder are the character's.
std::uint32_t Server::GameFlagsFor(const Character& t) const
{
    return (t.nFlags & 0x04 ? 0x800u : 0) | (t.nFlags & 0x20 ? 0x100000u : 0) | (t.nFlags & 0x40 ? 0x200000u : 0);
}

// The character's save: characters/NAME.d2s in the data folder (or kept in memory without one); a character that
// was never played gets a new one (NewbieSave).
std::string Server::LoadSave(const Character& t) const
{
    std::string sSave;
    if (m_tOptions.sData.empty())
    {
        const auto it = m_aMemorySaves.find(Lower(t.sName));
        if (it != m_aMemorySaves.end())
            sSave = it->second;
    }
    else
    {
        std::ifstream tIn(m_tOptions.sData + "/characters/" + Lower(t.sName) + ".d2s", std::ios::binary);
        sSave.assign(std::istreambuf_iterator<char>(tIn), std::istreambuf_iterator<char>());
    }
    return sSave.empty() ? NewbieSave(t.sName, t.nClass, t.nFlags) : sSave;
}

void Server::StoreSave(const Character& t, const std::string& sSave)
{
    if (m_tOptions.sData.empty())
    {
        m_aMemorySaves[Lower(t.sName)] = sSave;
        return;
    }
    std::error_code tError;
    std::filesystem::create_directories(m_tOptions.sData + "/characters", tError);
    const std::string sFile = m_tOptions.sData + "/characters/" + Lower(t.sName) + ".d2s";
    const std::string sTemp = sFile + ".new";
    {
        std::ofstream tOut(sTemp, std::ios::binary | std::ios::trunc);
        tOut.write(sSave.data(), static_cast<std::streamsize>(sSave.size()));
        if (!tOut)
        {
            Log("can't write " + sTemp);
            return;
        }
    }
    std::filesystem::rename(sTemp, sFile, tError);
    if (tError)
        Log("can't replace " + sFile);
}

void Server::HandleLink(Client& tLink, const std::vector<std::string>& a)
{
    if (a.empty())
        return;
    if (!tLink.bLinked)
    {
        // HELLO key address version: the key when the realm has one, the address players reach it at ("" for the
        // address they reach the realm at).
        if (a[0] != "HELLO" || a.size() < 3 || (!m_tOptions.sLinkKey.empty() && a[1] != m_tOptions.sLinkKey))
        {
            Log("game server " + std::to_string(tLink.nId) + " refused");
            tLink.bClosing = true;
            tLink.bDead = true;
            return;
        }
        if (!a[2].empty())
        {
            in_addr tAddress = {};
            if (inet_pton(AF_INET, a[2].c_str(), &tAddress) == 1)
                tLink.nGameAddress = tAddress.s_addr;
            else
                Log("game server " + std::to_string(tLink.nId) + ": \"" + a[2] + "\" isn't an IPv4 address");
        }
        // Its multiplayer lock (C10): every game server of a realm runs the same gameplay mods.
        std::string sLines;
        tLink.nLockToken = a.size() >= 6 ? static_cast<std::uint32_t>(std::strtoul(a[4].c_str(), nullptr, 10)) : 0;
        tLink.sLock = a.size() >= 6 && LinkUnhex(a[5], sLines) ? sLines : std::string();
        if (const Client* pLock = RealmLock())
            if (!LocksMatch(pLock->nLockToken, tLink.nLockToken))
            {
                Log("game server " + std::to_string(tLink.nId) + " refused: other gameplay mods than the realm's game servers");
                tLink.bClosing = true;
                tLink.bDead = true;
                return;
            }
        tLink.bLinked = true;
        // An open realm's games take and give saves as TCP/IP games do (C11).
        SendLink(tLink, m_tOptions.eCharacters == Options::OpenCharacters ? std::vector<std::string>{"WELCOME", "open"} : std::vector<std::string>{"WELCOME"});
        Log("game server " + std::to_string(tLink.nId) + " linked");
        return;
    }
    const std::string& sWhat = a[0];
    if (sWhat == "CREATED" && a.size() >= 3)
    {
        const std::uint32_t nRequest = static_cast<std::uint32_t>(std::strtoul(a[1].c_str(), nullptr, 10));
        const int nGameId = std::atoi(a[2].c_str());
        for (size_t i = 0; i < m_aCreates.size(); ++i)
        {
            if (m_aCreates[i].nRequest != nRequest || m_aCreates[i].tGame.nLink != tLink.nId)
                continue;
            PendingCreate tCreate = m_aCreates[i];
            m_aCreates.erase(m_aCreates.begin() + static_cast<long>(i));
            std::uint32_t nResult = kGameServersDown;
            if (nGameId > 0 && nGameId < 0x10000)
            {
                tCreate.tGame.nGameId = nGameId;
                tCreate.tGame.nCreated = Now();
                if (FindRealmGame(tCreate.tGame.sName))
                    nResult = kGameExists;   // made twice at once: the first one stays
                else
                {
                    m_aRealmGames.push_back(tCreate.tGame);
                    nResult = kGameOk;
                }
            }
            Log("realm game \"" + tCreate.tGame.sName + "\": " + std::to_string(nResult) + " (id " + a[2] + ")");
            auto it = m_aClients.find(tCreate.nClient);
            if (it != m_aClients.end())
            {
                Writer w;
                w.U16(tCreate.nMcpRequest);
                w.U16(static_cast<std::uint16_t>(nResult ? 0 : nGameId));
                w.U16(0);
                w.U32(nResult);
                SendRealm(it->second, kMcpCreateGame, w);
            }
            return;
        }
        return;
    }
    if (sWhat == "LOAD" && a.size() >= 4)
    {
        // The character joining a game: its save, if it is that account's and was given that game.
        bool bLocal = false;
        const Character* p = Playable(a[3], a[2], &bLocal);
        if (!p)
        {
            Log("game server asks for \"" + a[2] + "\" of " + a[3] + ": not that account's");
            SendLink(tLink, {"DATA", Field(a[2]), "1", ""});
            return;
        }
        if (bLocal)
        {
            // An open realm's game takes the save from the player's client (C11), not from the realm.
            SendLink(tLink, {"DATA", Field(p->sName), "1", ""});
            return;
        }
        const std::string sSave = LoadSave(*p);
        Log("\"" + p->sName + "\" loads (" + std::to_string(sSave.size()) + " bytes)");
        SendLink(tLink, {"DATA", Field(p->sName), "0", LinkHex(sSave)});
        return;
    }
    if (sWhat == "SAVE" && a.size() >= 4)
    {
        bool bLocal = false;
        Character* p = Playable(a[2], a[1], &bLocal);
        std::string sSave;
        std::uint16_t nFlags = 0;
        unsigned nLevel = 0;
        std::string sName;
        if (!p || !LinkUnhex(a[3], sSave) || !ReadSaveHeader(sSave, nFlags, nLevel, sName) || Lower(sName) != Lower(p->sName))
        {
            Log("a save for \"" + a[1] + "\" of " + a[2] + " refused");
            return;
        }
        if (bLocal)
        {
            Log("a save for \"" + a[1] + "\": an open realm's character, kept by its player");   // the game sends it to him (C11)
            return;
        }
        p->nFlags = static_cast<std::uint16_t>(nFlags & ~0x01);
        p->nPlayed = Now();
        StoreSave(*p, sSave);
        m_tCharacters.Save();
        Log("\"" + p->sName + "\" saved (" + std::to_string(sSave.size()) + " bytes, level " + std::to_string(nLevel) + ")");
        return;
    }
    if (sWhat == "ENTER" && a.size() >= 5)
    {
        const int nGameId = std::atoi(a[1].c_str());
        for (RealmGame& t : m_aRealmGames)
            if (t.nLink == tLink.nId && t.nGameId == nGameId)
            {
                RealmPlayer tPlayer;
                tPlayer.sName = a[2];
                tPlayer.nClass = static_cast<unsigned>(std::atoi(a[3].c_str()));
                tPlayer.nLevel = static_cast<unsigned>(std::atoi(a[4].c_str()));
                t.aPlayers.push_back(tPlayer);
                for (size_t i = t.aJoining.size(); i-- > 0;)
                    if (Lower(t.aJoining[i]) == Lower(a[2]))
                        t.aJoining.erase(t.aJoining.begin() + static_cast<long>(i));
                Log("\"" + a[2] + "\" enters \"" + t.sName + "\"");
            }
        return;
    }
    if (sWhat == "LEAVE" && a.size() >= 7)
    {
        const int nGameId = std::atoi(a[1].c_str());
        for (RealmGame& t : m_aRealmGames)
            if (t.nLink == tLink.nId && t.nGameId == nGameId)
                for (size_t i = t.aPlayers.size(); i-- > 0;)
                    if (Lower(t.aPlayers[i].sName) == Lower(a[2]))
                        t.aPlayers.erase(t.aPlayers.begin() + static_cast<long>(i));
        // The character select record the game server made for it (its gear, level and flags).
        Character* p = Playable(a[3], a[2]);
        std::string sPreview;
        if (p && LinkUnhex(a[6], sPreview) && sPreview.size() >= 28)
        {
            p->sPreview = sPreview;
            p->nPlayed = Now();
            m_tCharacters.Save();
        }
        Log("\"" + a[2] + "\" leaves game " + a[1]);
        return;
    }
    if (sWhat == "CLOSE" && a.size() >= 2)
    {
        const int nGameId = std::atoi(a[1].c_str());
        for (size_t i = m_aRealmGames.size(); i-- > 0;)
            if (m_aRealmGames[i].nLink == tLink.nId && m_aRealmGames[i].nGameId == nGameId)
            {
                Log("realm game \"" + m_aRealmGames[i].sName + "\" closed");
                m_aRealmGames.erase(m_aRealmGames.begin() + static_cast<long>(i));
            }
        return;
    }
    if (sWhat == "UNLOCK")
        return;
}

// MCP_CREATEGAME: the request id, the difficulty (0x1000 nightmare, 0x2000 hell), a byte, the level difference
// (0xFF: any), the most players, then the name, password and description. Answered once the game server made it.
void Server::McpCreateGame(Client& tClient, Reader& r)
{
    const std::uint16_t nRequest = r.U16();
    const std::uint32_t nDifficulty = (r.U32() >> 12) & 3;
    r.U8();
    const unsigned nDifference = r.U8();
    const unsigned nMaxPlayers = r.U8();
    RealmGame tGame;
    tGame.sName = r.Str();
    tGame.sPassword = r.Str();
    tGame.sDescription = r.Str();
    const Character* pCharacter = Playable(tClient.sAccount, tClient.sCharacter);
    auto Answer = [&](std::uint32_t nResult) {
        Writer w;
        w.U16(nRequest);
        w.U32(0);
        w.U32(nResult);
        SendRealm(tClient, kMcpCreateGame, w);
        Log(tClient.sAccount + " makes the game \"" + tGame.sName + "\": " + std::to_string(nResult));
    };
    if (r.bad || !pCharacter || !CheckGameName(tGame.sName) || nDifficulty > 2)
        return Answer(kGameBadName);
    if ((pCharacter->nFlags & 0x0C) == 0x0C)
        return Answer(kGameDeadHardcore);
    if (const Client* pLock = RealmLock())
        if (!LocksMatch(pLock->nLockToken, tClient.nLockToken))
            return Answer(kGameOtherMods);
    if (FindRealmGame(tGame.sName))
        return Answer(kGameExists);
    for (const PendingCreate& t : m_aCreates)
        if (Lower(t.tGame.sName) == Lower(tGame.sName))
            return Answer(kGameExists);
    // The game server with the fewest games.
    Client* pLink = nullptr;
    size_t nFewest = 0;
    for (auto& tEntry : m_aClients)
    {
        Client& t = tEntry.second;
        if (t.eMode != Client::Link || !t.bLinked || t.bClosing)
            continue;
        const size_t nGames = static_cast<size_t>(std::count_if(m_aRealmGames.begin(), m_aRealmGames.end(), [&](const RealmGame& g) { return g.nLink == t.nId; }));
        if (!pLink || nGames < nFewest)
        {
            pLink = &t;
            nFewest = nGames;
        }
    }
    if (!pLink)
        return Answer(kGameServersDown);
    tGame.nLink = pLink->nId;
    tGame.nFlags = (nDifficulty << 12) | GameFlagsFor(*pCharacter);
    tGame.nMaxPlayers = nMaxPlayers >= 1 && nMaxPlayers <= 8 ? nMaxPlayers : 8;
    tGame.nDifference = nDifference;
    PendingCreate tCreate;
    tCreate.nRequest = ++m_nNextRequest;
    tCreate.nClient = tClient.nId;
    tCreate.nMcpRequest = nRequest;
    tCreate.tGame = tGame;
    m_aCreates.push_back(tCreate);
    SendLink(*pLink, {"CREATE", std::to_string(tCreate.nRequest), std::to_string(tGame.nFlags), Field(tGame.sName),
                      Field(tGame.sPassword), Field(tGame.sDescription), std::to_string(tGame.nMaxPlayers),
                      std::to_string(tGame.nDifference)});
}

// MCP_JOINGAME: the request id, the name and password. The answer: the request id, the game's token (the game
// server's id for it), 0, the game server's address, the join's hash (the client sends it back with its 0x68, the
// game server checks it against the realm's EXPECT) and the result.
void Server::McpJoinGame(Client& tClient, Reader& r)
{
    const std::uint16_t nRequest = r.U16();
    const std::string sName = r.Str();
    const std::string sPassword = r.Str();
    const Character* pCharacter = Playable(tClient.sAccount, tClient.sCharacter);
    RealmGame* pGame = FindRealmGame(sName);
    std::uint32_t nResult = kGameOk;
    if (!pGame || !pCharacter)
        nResult = kGameMissing;
    else if (pGame->sPassword != sPassword)
        nResult = kGameBadPassword;
    else if (pGame->aPlayers.size() + pGame->aJoining.size() >= pGame->nMaxPlayers)
        nResult = kGameFull;
    else if ((pCharacter->nFlags & 0x0C) == 0x0C)
        nResult = kGameDeadHardcore;
    else if (((pGame->nFlags & 0x800) != 0) != ((pCharacter->nFlags & 0x04) != 0))
        nResult = kGameHardcore;
    else if ((pGame->nFlags & 0x100000) && !(pCharacter->nFlags & 0x20))
        nResult = kGameExpansion;
    else if (!(pGame->nFlags & 0x100000) && (pCharacter->nFlags & 0x20))
        nResult = kGameClassic;
    else if (((pGame->nFlags & 0x200000) != 0) != ((pCharacter->nFlags & 0x40) != 0))
        nResult = kGameLadder;
    Client* pLink = nullptr;
    if (!nResult)
    {
        auto it = m_aClients.find(pGame->nLink);
        if (it != m_aClients.end() && !LocksMatch(it->second.nLockToken, tClient.nLockToken))
            nResult = kGameOtherMods;
    }
    if (!nResult)
    {
        auto it = m_aClients.find(pGame->nLink);
        if (it == m_aClients.end() || !it->second.bLinked)
            nResult = kGameMissing;
        else
            pLink = &it->second;
    }
    Writer w;
    w.U16(nRequest);
    if (nResult)
    {
        w.U16(0);
        w.U16(0);
        w.U32(0);
        w.U32(0);
        w.U32(nResult);
        SendRealm(tClient, kMcpJoinGame, w);
        Log(tClient.sAccount + " joins \"" + sName + "\": " + std::to_string(nResult));
        return;
    }
    std::mt19937 tRandom(m_nSeed ^ static_cast<unsigned>(Clock()) ^ static_cast<unsigned>(tClient.nId * 2654435761u));
    std::uint32_t nHash = tRandom();
    if (!nHash)
        nHash = 1;
    const std::uint32_t nToken = tRandom() & 0x7FFFFFFF;
    // A game server on this computer is reached at the address the player reached the realm at.
    std::uint32_t nAddress = pLink->nGameAddress;
    if (!nAddress)
        nAddress = (ntohl(pLink->nAddress) >> 24) == 127 ? tClient.nLocalAddress4 : pLink->nAddress;
    SendLink(*pLink, {"EXPECT", std::to_string(pGame->nGameId), Field(pCharacter->sName), Field(tClient.sAccount),
                      std::to_string(nHash), std::to_string(nToken), pCharacter->nFlags & 0x40 ? "1" : "0"});
    pGame->aJoining.push_back(pCharacter->sName);
    w.U16(static_cast<std::uint16_t>(pGame->nGameId));
    w.U16(0);
    w.Bytes(&nAddress, 4);   // network order, as the client's inet_ntoa reads it
    w.U32(nHash);
    w.U32(0);
    SendRealm(tClient, kMcpJoinGame, w);
    Log(tClient.sAccount + " joins \"" + pGame->sName + "\" as \"" + pCharacter->sName + "\"");
}

// MCP_GAMELIST: the request id, a flags word, a search text. One answer a game the character may join (its
// hardcore, expansion and ladder), each with the same request id: the game's index, players, status, name and
// description. The list ends with the status -2 (the client then shows it, D2MCPClient's WINMAIN_HandleMcpGameList).
void Server::McpGameList(Client& tClient, Reader& r)
{
    const std::uint16_t nRequest = r.U16();
    r.U32();
    const std::string sSearch = Lower(r.Str());
    const Character* pCharacter = Playable(tClient.sAccount, tClient.sCharacter);
    std::uint32_t nIndex = 0;
    if (pCharacter)
        for (const RealmGame& t : m_aRealmGames)
        {
            if ((t.nFlags & (0x800 | 0x100000 | 0x200000)) != GameFlagsFor(*pCharacter))
                continue;
            if (!sSearch.empty() && Lower(t.sName).find(sSearch) == std::string::npos)
                continue;
            if (t.aPlayers.size() >= t.nMaxPlayers)
                continue;
            Writer w;
            w.U16(nRequest);
            w.U32(++nIndex);
            w.U8(static_cast<std::uint8_t>(t.aPlayers.size()));
            w.U32(t.sPassword.empty() ? 0x00300004 : 0x00300005);
            w.Str(t.sName);
            w.Str(t.sDescription);
            SendRealm(tClient, kMcpGameList, w);
        }
    Writer w;
    w.U16(nRequest);
    w.U32(0);
    w.U8(0);
    w.U32(0xFFFFFFFE);
    SendRealm(tClient, kMcpGameList, w);
    Log(tClient.sAccount + " lists the realm's games as \"" + tClient.sCharacter + "\": " + std::to_string(nIndex) + " of " +
        std::to_string(m_aRealmGames.size()));
}

// MCP_GAMEINFO: the request id and a game's name. The answer: the request id, its status, its time up in seconds,
// a word, the most players, the players, their classes and levels (16 each), a string (empty) and their names.
void Server::McpGameInfo(Client& tClient, Reader& r)
{
    const std::uint16_t nRequest = r.U16();
    const RealmGame* p = FindRealmGame(r.Str());
    Writer w;
    w.U16(nRequest);
    if (!p)
    {
        w.U32(0xFFFFFFFF);
        SendRealm(tClient, kMcpGameInfo, w);
        return;
    }
    w.U32(0x00300004);
    w.U32(Now() - p->nCreated);
    w.U16(0);
    w.U8(static_cast<std::uint8_t>(p->nMaxPlayers));
    const size_t nPlayers = std::min<size_t>(p->aPlayers.size(), 16);
    w.U8(static_cast<std::uint8_t>(nPlayers));
    for (size_t i = 0; i < 16; ++i)
        w.U8(static_cast<std::uint8_t>(i < nPlayers ? p->aPlayers[i].nClass : 0));
    for (size_t i = 0; i < 16; ++i)
        w.U8(static_cast<std::uint8_t>(i < nPlayers ? p->aPlayers[i].nLevel : 0));
    w.Str("");
    for (size_t i = 0; i < nPlayers; ++i)
        w.Str(p->aPlayers[i].sName);
    SendRealm(tClient, kMcpGameInfo, w);
}


// --- Open realms (docs/CROSSROADS.md, C11). With --characters open, the realm keeps no character: the engine's
// client lists each of the player's own characters after its realm logon (kMcpLocalCharacter: the name, the size,
// the save's header), the realm lists them back in character select and lets him play them; in the game his client
// sends the save to the game server and the game sends each save back to him, as in a TCP/IP game.

Character* Server::Playable(const std::string& sAccount, const std::string& sName, bool* pbLocal)
{
    if (pbLocal)
        *pbLocal = false;
    if (m_tOptions.eCharacters == Options::RealmCharacters)
    {
        Character* p = m_tCharacters.Find(sName);
        return p && Lower(p->sAccount) == Lower(sAccount) ? p : nullptr;
    }
    LocalCharacter* p = FindLocal(sName);
    if (!p || Lower(p->tCharacter.sAccount) != Lower(sAccount))
        return nullptr;
    if (pbLocal)
        *pbLocal = true;
    return &p->tCharacter;
}

LocalCharacter* Server::FindLocal(const std::string& sName)
{
    const auto it = m_aLocal.find(Lower(sName));
    return it == m_aLocal.end() ? nullptr : &it->second;
}

// kMcpLocalCharacter: the name, the size, the save's header (at least D2SaveHeaderStrc's 0x14F bytes). A name
// another player's listed character has is refused (one character a name on the realm, as on any).
void Server::TakeLocal(Client& tClient, Reader& r)
{
    const std::string sName = r.Str();
    const std::uint32_t nSize = r.U32();
    std::string sSave;
    if (!r.bad && nSize <= 0x4000)
    {
        sSave.resize(nSize);
        if (!r.Bytes(&sSave[0], nSize))
            sSave.clear();
    }
    if (m_tOptions.eCharacters != Options::OpenCharacters)
        return;
    std::uint16_t nFlags = 0;
    unsigned nLevel = 0;
    std::string sHeaderName;
    if (sSave.empty() || !ReadSaveHeader(sSave, nFlags, nLevel, sHeaderName) || Lower(sHeaderName) != Lower(sName) ||
        CheckCharacterName(sName) || static_cast<unsigned char>(sSave[0x28]) > 6)
    {
        Log(tClient.sAccount + " lists \"" + sName + "\": not a character's save");
        return;
    }
    LocalCharacter* p = FindLocal(sName);
    if (p && Lower(p->tCharacter.sAccount) != Lower(tClient.sAccount))
    {
        Log(tClient.sAccount + " lists \"" + sName + "\": another player's character has the name");
        return;
    }
    size_t nMine = 0;
    for (const auto& tEntry : m_aLocal)
        nMine += Lower(tEntry.second.tCharacter.sAccount) == Lower(tClient.sAccount) ? 1 : 0;
    if (!p && nMine >= 18)
        return;
    LocalCharacter t;
    t.tCharacter.sName = sHeaderName;
    t.tCharacter.sAccount = tClient.sAccount;
    t.tCharacter.nClass = static_cast<unsigned char>(sSave[0x28]);
    t.tCharacter.nFlags = static_cast<std::uint16_t>(nFlags & ~0x01);
    t.tCharacter.sPreview = NewCharacterPreview(t.tCharacter.nClass, t.tCharacter.nFlags);
    if (t.tCharacter.sPreview.size() > 25)
        t.tCharacter.sPreview[25] = static_cast<char>(nLevel ? nLevel : 1);
    t.tCharacter.nCreated = t.tCharacter.nPlayed = Now();
    m_aLocal[Lower(sName)] = t;
    Log(tClient.sAccount + " lists his own \"" + sHeaderName + "\" (level " + std::to_string(nLevel) + ")");
}

} // namespace crossroads
