// Crossroads, the lobby server (docs/CROSSROADS.md): the server's state.
#pragma once

#include "Crossroads.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET SocketHandle;
const SocketHandle kNoSocket = INVALID_SOCKET;
#else
typedef int SocketHandle;
const SocketHandle kNoSocket = -1;
#endif

namespace crossroads
{

const char* const kVersion = "0.1";
const char* const kDefaultChannel = "Crossroads";
const int kGamePort = 4000;   // 1.14d's game port: the creator hosts the game, as in a TCP/IP game

struct Options
{
    int nPort = 6112;           // 1.14d's client connects to its gateway on this port
    std::string sData;          // the folder for accounts.txt; "" keeps accounts in memory only
    std::string sName = "Crossroads";
    std::string sMotd;
    bool bLog = false;
    bool bLocalOnly = false;    // listen on 127.0.0.1 only (tests)
};

struct Client
{
    int nId = 0;
    SocketHandle hSocket = kNoSocket;
    enum Mode { New, Game, Files } eMode = New;
    std::string sIn, sOut;
    bool bClosing = false;      // close once its output is sent
    bool bDead = false;         // close now
    std::uint32_t nAddress = 0;         // its address, network order
    std::uint32_t nLocalAddress = 0;    // the address it reported (SID_AUTH_INFO)
    std::uint32_t nServerToken = 0;
    std::uint32_t nProduct = 0;
    std::uint64_t nPingSentMs = 0;
    int nPing = 0;
    bool bChecked = false;      // SID_AUTH_CHECK answered
    Account* pAccount = nullptr;
    std::string sAccount, sUser, sStat, sChannel, sGame, sLastWhisperFrom;
    std::uint32_t nLockToken = 0;   // its mod lock (E6), given with kSetLock; 0 before
    std::string sLock;
    bool bInChat = false;
};

struct Game
{
    std::string sName, sPassword, sStat, sHost;
    std::uint16_t nType = 0, nSubType = 0;
    std::uint32_t nState = 0, nCreated = 0, nAddress = 0;
    int nPort = kGamePort;
    int nHost = 0;   // the creator's connection
    std::uint32_t nLockToken = 0;   // the creator's mod lock when the game was listed
    std::string sLock;
};

class Server
{
public:
    explicit Server(const Options& tOptions);
    ~Server();
    bool Listen();
    void Poll(int nTimeoutMs);
    int Port() const { return m_tOptions.nPort; }
    std::string StatusLine() const;

private:
    void Log(const std::string& sText);
    void Drop(int nId);
    void Receive(Client& tClient);
    void Send(Client& tClient, std::uint8_t nId, const Writer& tBody);
    void Handle(Client& tClient, std::uint8_t nMessage, const std::string& sBody);
    void FileRequest(Client& tClient);
    std::string UniqueName(const std::string& sAccount, int nId) const;
    std::vector<std::string> Channels() const;
    void Event(Client& tTo, std::uint32_t nEvent, std::uint32_t nFlags, int nPing, const std::string& sUser, const std::string& sText);
    void Info(Client& tTo, const std::string& sText);
    void Error(Client& tTo, const std::string& sText);
    Client* FindUser(const std::string& sName);
    void JoinChannel(Client& tClient, const std::string& sChannel);
    void LeaveChannel(Client& tClient);
    void Whisper(Client& tFrom, const std::string& sTo, const std::string& sText);
    std::string Where(const Client& tClient) const;
    void ChatCommand(Client& tClient, const std::string& sLine);
    void FriendsCommand(Client& tClient, std::string sRest);
    void StartGame(Client& tClient, Reader& r);
    void RemoveGamesOf(Client& tClient);
    void GameList(Client& tClient, Reader& r);
    static std::uint64_t Clock();

    Options m_tOptions;
    Accounts m_tAccounts;
    SocketHandle m_hListen = kNoSocket;
    std::map<int, Client> m_aClients;
    std::vector<Game> m_aGames;
    int m_nNextId = 0;
    unsigned m_nSeed = 0;
};

} // namespace crossroads
