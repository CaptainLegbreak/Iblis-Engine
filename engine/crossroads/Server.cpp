// Crossroads, the lobby server (docs/CROSSROADS.md): connections, the lobby and the game list.
#include "Crossroads.h"
#include "Server.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <random>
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
    Log("listening on port " + std::to_string(m_tOptions.nPort) + ", the realm on " + std::to_string(m_tOptions.nRealmPort));
    return true;
}

// One pass: wait up to nTimeoutMs for traffic, then accept, read, answer and write.
void Server::Poll(int nTimeoutMs)
{
    fd_set tRead, tWrite;
    FD_ZERO(&tRead);
    FD_ZERO(&tWrite);
    SocketHandle nMax = m_hListen > m_hRealmListen ? m_hListen : m_hRealmListen;
    FD_SET(m_hListen, &tRead);
    FD_SET(m_hRealmListen, &tRead);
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

    for (const SocketHandle hListen : {m_hListen, m_hRealmListen})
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
        // The cookie the lobby gave (SID_LOGONREALMEX), then the words it gave back and the unique name.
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
        Log("realm startup for \"" + tClient.sAccount + "\": " + std::to_string(nResult));
        Writer w;
        w.U32(nResult);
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
        const std::vector<Character*> aMine = m_tCharacters.OfAccount(tClient.sAccount);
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
        std::uint32_t nResult = r.bad || nClass > 6 ? 0x15 : CheckCharacterName(sName);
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
        const Character* p = m_tCharacters.Find(sName);
        const std::uint32_t nResult = p && Lower(p->sAccount) == Lower(tClient.sAccount) ? 0 : 0x46;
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

} // namespace crossroads
