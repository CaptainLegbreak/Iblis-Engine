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
    std::string sRealm = "Crossroads";              // the realm's name, as the realm list shows it
    std::string sRealmDescription = "Characters kept on this server";
    int nRealmPort = 0;         // the realm's own port; 0 is the lobby's port + 1
    int nLinkPort = 0;          // where the realm's game servers connect (C8); 0 is the realm's port + 1
    std::string sLinkKey;       // the key a game server gives; without one, game servers on this computer only
    // The characters the realm plays (C11): its own, kept on the server ("realm"), or the players' own, kept on
    // their computers as in a TCP/IP game ("open": the realm keeps no character, only lists the player's).
    enum CharacterKinds { RealmCharacters, OpenCharacters } eCharacters = RealmCharacters;
};

// A player's own character on an open realm (C11), as his client lists it at its realm logon (the save's header).
// The save itself goes from his client to the game server when he joins, and back when the game saves.
struct LocalCharacter
{
    Character tCharacter;
};

struct Client
{
    int nId = 0;
    SocketHandle hSocket = kNoSocket;
    enum Mode { New, Game, Files, Realm, Link } eMode = New;
    bool bRealmSocket = false;          // accepted on the realm's port
    bool bLinkSocket = false;           // accepted on the game servers' port (C8)
    bool bLinked = false;               // a game server the realm took (HELLO)
    std::uint32_t nGameAddress = 0;     // the address a game server gave for its players, network order; 0: none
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
    std::string sCharacter;             // the realm character it logged on with (MCP_CHARLOGON)
    std::uint32_t nLockToken = 0;   // its mod lock (E6), given with kSetLock or (the realm) MCP_STARTUP; 0 before
    std::string sLock;              // the lock's lines; a game server's comes with its HELLO
    bool bInChat = false;
    std::uint32_t nLocalAddress4 = 0;   // the server's own address on this connection, network order
};

// A realm logon handed out by the lobby (SID_LOGONREALMEX), taken up by MCP_STARTUP on the realm's port.
struct RealmTicket
{
    std::uint32_t nCookie = 0;
    std::string sAccount, sUnique;
    std::uint32_t nIssued = 0;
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

// A player in a realm game, as the game server reports it (ENTER).
struct RealmPlayer
{
    std::string sName;
    unsigned nClass = 0, nLevel = 1;
};

// A game on the realm (C8): made on a game server (CREATE), its players reported by it.
struct RealmGame
{
    std::string sName, sPassword, sDescription;
    int nLink = 0;                      // the game server's connection
    int nGameId = 0;                    // the game server's id for it: the token MCP_JOINGAME gives
    std::uint32_t nFlags = 0;           // as SrvCreateNewEmptyGame takes them
    unsigned nMaxPlayers = 8, nDifference = 0xFF;
    std::uint32_t nCreated = 0;
    std::vector<RealmPlayer> aPlayers;
    std::vector<std::string> aJoining;  // characters given the game (MCP_JOINGAME) that haven't entered yet
};

// A game the realm asked a game server for and hasn't heard back about.
struct PendingCreate
{
    std::uint32_t nRequest = 0;         // the link's request number
    int nClient = 0;                    // the realm connection that asked
    std::uint16_t nMcpRequest = 0;      // its request id
    RealmGame tGame;
};

class Server
{
public:
    explicit Server(const Options& tOptions);
    ~Server();
    bool Listen();
    void Poll(int nTimeoutMs);
    int Port() const { return m_tOptions.nPort; }
    int RealmPort() const { return m_tOptions.nRealmPort; }
    int LinkPort() const { return m_tOptions.nLinkPort; }
    std::string StatusLine() const;

private:
    const Client* RealmLock() const;   // the game server whose lock the realm's games run (C10), or null
    void Log(const std::string& sText);
    void Drop(int nId);
    void Receive(Client& tClient);
    void Send(Client& tClient, std::uint8_t nId, const Writer& tBody);
    void Handle(Client& tClient, std::uint8_t nMessage, const std::string& sBody);
    void FileRequest(Client& tClient);
    void ReceiveRealm(Client& tClient);
    void HandleRealm(Client& tClient, std::uint8_t nMessage, const std::string& sBody);
    void SendRealm(Client& tClient, std::uint8_t nId, const Writer& tBody);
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
    // The realm's games (C8).
    void ReceiveLink(Client& tClient);
    void HandleLink(Client& tLink, const std::vector<std::string>& a);
    void SendLink(Client& tLink, const std::vector<std::string>& a);
    void McpCreateGame(Client& tClient, Reader& r);
    void McpJoinGame(Client& tClient, Reader& r);
    void McpGameList(Client& tClient, Reader& r);
    void McpGameInfo(Client& tClient, Reader& r);
    RealmGame* FindRealmGame(const std::string& sName);
    std::uint32_t GameFlagsFor(const Character& t) const;
    std::string LoadSave(const Character& t) const;
    void StoreSave(const Character& t, const std::string& sSave);
    // The character an account plays by this name: the realm's, or on an open realm the one its client listed;
    // bLocal says which (C11).
    Character* Playable(const std::string& sAccount, const std::string& sName, bool* pbLocal = nullptr);
    LocalCharacter* FindLocal(const std::string& sName);
    void TakeLocal(Client& tClient, Reader& r);
    static std::uint64_t Clock();

    Options m_tOptions;
    Accounts m_tAccounts;
    Characters m_tCharacters;
    SocketHandle m_hListen = kNoSocket;
    SocketHandle m_hRealmListen = kNoSocket;
    SocketHandle m_hLinkListen = kNoSocket;
    std::vector<RealmGame> m_aRealmGames;
    std::vector<PendingCreate> m_aCreates;
    std::uint32_t m_nNextRequest = 0;
    std::map<std::string, std::string> m_aMemorySaves;   // the saves, by lower-case name, without a data folder
    std::map<std::string, LocalCharacter> m_aLocal;     // the players' own characters (C11), by lower-case name
    std::vector<RealmTicket> m_aTickets;
    std::map<int, Client> m_aClients;
    std::vector<Game> m_aGames;
    int m_nNextId = 0;
    unsigned m_nSeed = 0;
};

} // namespace crossroads
