// Crossroads, the lobby server (docs/CROSSROADS.md): the pieces the server and its tests share.
#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace crossroads
{

struct Digest
{
    unsigned char a[20] = {};
    bool operator==(const Digest& o) const { return std::equal(a, a + 20, o.a); }
};

// Battle.net's broken SHA-1, as the client hashes passwords and logon proofs.
Digest BrokenSha1(const void* pData, size_t nSize);
// SID_LOGONRESPONSE2's proof: the hash of the client token, the server token and the password's hash.
Digest LogonProof(std::uint32_t nClientToken, std::uint32_t nServerToken, const Digest& tPasswordHash);
std::string Hex(const Digest& t);
bool FromHex(const std::string& s, Digest& t);

struct Writer
{
    std::string s;
    void U8(std::uint8_t n);
    void U16(std::uint16_t n);
    void U32(std::uint32_t n);
    void Str(const std::string& t);
    void Bytes(const void* p, size_t n);
};
std::string Packet(std::uint8_t nId, const Writer& tBody);

struct Reader
{
    const std::string& s;
    size_t n = 0;
    bool bad = false;
    explicit Reader(const std::string& t) : s(t) {}
    std::uint8_t U8();
    std::uint16_t U16();
    std::uint32_t U32();
    std::string Str();
    bool Bytes(void* p, size_t nSize);
};

std::string Lower(std::string s);
std::uint32_t CheckAccountName(const std::string& sName);

struct Account
{
    std::string sName;
    Digest tHash;                       // the broken SHA-1 of the lower-case password, as the client sends it
    std::vector<std::string> aFriends;  // account names, in the order added
};

// A character kept on the realm (C7). Its game state is its .d2s, which the game server writes (C8); the realm
// keeps what character select shows.
struct Character
{
    std::string sName, sAccount;
    std::uint32_t nClass = 0;           // 0 to 6, as the client sends it
    std::uint16_t nFlags = 0;           // the save flags: 0x04 hardcore, 0x08 dead, 0x20 expansion, 0x40 ladder
    std::string sPreview;               // the character select record (the game server's preview, C8 updates it)
    std::uint32_t nCreated = 0, nPlayed = 0;
};

// The realm's characters: characters.txt, one a line, "name<TAB>account<TAB>class<TAB>flags<TAB>preview in
// hex<TAB>created<TAB>last played". Names are the realm's: one character a name, whatever its case.
class Characters
{
public:
    explicit Characters(const std::string& sFile);   // "" keeps them in memory only
    Character* Find(const std::string& sName);
    std::vector<Character*> OfAccount(const std::string& sAccount);
    bool Add(const Character& tCharacter);
    bool Remove(const std::string& sName);
    void Save() const;

private:
    std::string m_sFile;
    std::map<std::string, Character> m_aCharacters;   // by lower-case name
};

std::uint32_t CheckCharacterName(const std::string& sName);
// The multiplayer lock (E6, C10): two tokens that let their players play together. 1.14d's join constant (a client
// with no profile) and the engine's "no gameplay mods" token are the same lock.
bool LocksMatch(std::uint32_t nA, std::uint32_t nB);   // 0, or MCP_CHARCREATE's "invalid name"
// A new character's select record, laid out as the game server's (D2Game's CLIENTS_FillCharacterPreviewInfo):
// its version, the gear (none), the class + 1, the colours (none), level 1, the save flags, no guild.
std::string NewCharacterPreview(std::uint32_t nClass, std::uint16_t nFlags);
// A new character's save as the realm hands it to the game server (C8): only the save's header, version 96, with
// the save flag 0x01 (D2Game's PLRSAVE2_ReadSaveHeader then makes a new player, PLRSAVE2_CreateNewbiePlayer: the
// class's starting items and stats, as 1.14d's realms started characters).
std::string NewbieSave(const std::string& sName, std::uint32_t nClass, std::uint16_t nFlags);
// The save checksum (Fog's FOG_ComputeChecksum), over the bytes with the checksum field zero.
std::uint32_t SaveChecksum(const std::string& sSave);
// What the realm reads back from a save: its save flags and level ("" or not a save: false).
bool ReadSaveHeader(const std::string& sSave, std::uint16_t& nFlags, unsigned& nLevel, std::string& sName);
// Diablo II's game names on a realm: 1 to 15 characters the client allows in its game-name box.
bool CheckGameName(const std::string& sName);

class Accounts
{
public:
    explicit Accounts(const std::string& sFile);   // "" keeps them in memory only
    Account* Find(const std::string& sName);
    bool Create(const std::string& sName, const Digest& tHash);
    void Save() const;

private:
    std::string m_sFile;
    std::map<std::string, Account> m_aAccounts;   // by lower-case name
};

// The Battle.net message ids the server answers (SID_*), by the names the public notes give them.
enum : std::uint8_t
{
    kNull = 0x00, kStopAdv = 0x02, kClientId = 0x05, kStartVersioning = 0x06, kReportVersion = 0x07,
    kGetAdvListEx = 0x09, kEnterChat = 0x0A, kGetChannelList = 0x0B, kJoinChannel = 0x0C, kChatCommand = 0x0E,
    kChatEvent = 0x0F, kLeaveChat = 0x10, kLocaleInfo = 0x12, kCheckAd = 0x15, kStartAdvEx3 = 0x1C,
    kClientId2 = 0x1E, kLeaveGame = 0x1F, kDisplayAd = 0x21, kNotifyJoin = 0x22, kPing = 0x25,
    kReadUserData = 0x26, kWriteUserData = 0x27, kGetFileTime = 0x33, kLogonResponse2 = 0x3A,
    kCreateAccount2 = 0x3D, kLogonRealmEx = 0x3E, kQueryRealms2 = 0x40, kNewsInfo = 0x46, kAuthInfo = 0x50, kAuthCheck = 0x51,
    // Crossroads' own, which 1.14d's client never sends (docs/CROSSROADS.md, "The content lock"):
    kSetLock = 0xA0,    // the client's mod lock (E6): token, then the lock's text
    kGameLock = 0xA1,   // a listed game's lock, by name: name in; name, found, token and text out
};

// The realm's messages (MCP), by the public notes' names: a 3-byte header, a 16-bit length and the id.
enum : std::uint8_t
{
    kMcpNull = 0x00, kMcpStartup = 0x01, kMcpCharCreate = 0x02, kMcpCreateGame = 0x03, kMcpJoinGame = 0x04,
    kMcpGameList = 0x05, kMcpGameInfo = 0x06, kMcpCharLogon = 0x07, kMcpCharDelete = 0x0A, kMcpMotd = 0x12,
    kMcpCharList = 0x17, kMcpCharUpgrade = 0x18, kMcpCharList2 = 0x19,
    // Crossroads' own (C11), which only the engine's client sends:
    kMcpLocalCharacter = 0x50,  // client to an open realm: one of his own characters (name, size, its save's header)
};

// MCP_CREATEGAME's and MCP_JOINGAME's results, by what the client shows for them (D2Multi's ChatDlg.cpp).
enum : std::uint32_t
{
    kGameOk = 0, kGameBadName = 0x1E, kGameExists = 0x1F, kGameServersDown = 0x20, kGameBadPassword = 0x29,
    kGameMissing = 0x2A, kGameFull = 0x2B, kGameLevel = 0x2C, kGameDeadHardcore = 0x6E, kGameHardcore = 0x71,
    kGameNightmare = 0x73, kGameHell = 0x74, kGameExpansion = 0x78, kGameClassic = 0x79, kGameLadder = 0x7D,
    kGameOtherMods = 0x30,   // Crossroads' own (C10): the realm's games run other gameplay mods; the engine's client names them
};

// Chat events (SID_CHATEVENT).
enum : std::uint32_t
{
    kEvShowUser = 0x01, kEvJoin = 0x02, kEvLeave = 0x03, kEvWhisper = 0x04, kEvTalk = 0x05, kEvBroadcast = 0x06,
    kEvChannel = 0x07, kEvUserFlags = 0x09, kEvWhisperSent = 0x0A, kEvChannelFull = 0x0D,
    kEvChannelMissing = 0x0E, kEvInfo = 0x12, kEvError = 0x13, kEvEmote = 0x17,
};

} // namespace crossroads
