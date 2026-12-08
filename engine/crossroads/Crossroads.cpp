// Crossroads: the lobby server that takes Battle.net's place (docs/CROSSROADS.md, M6). It answers 1.14d's own open
// Battle.net client: accounts, channels and chat, whispers, the game list and game creation. Games are hosted by
// their creators, as TCP/IP games are; this program never runs one. It is written from the client's side of the
// protocol (Iblis Codex's D2BNClient) and the public protocol notes, holds no Blizzard code or data, and never
// answers as Blizzard's service.
//
//     crossroads [--port 6112] [--data FOLDER] [--name "Server name"] [--motd "text"] [--log]
//
// It builds on Windows and Linux with a C++17 compiler and nothing else (engine/crossroads/CMakeLists.txt).

#include "Crossroads.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <vector>

namespace crossroads
{

// --- Battle.net's broken SHA-1 (the client's BNDOWNLOAD_HashBuffer): blocks zero-padded with no length, the
// expansion rotating 1 by the mixed word rather than the word by 1, words little-endian. tests/crossroads/
// hash_check.sh compares it with the client's own function, compiled from Source/.
static std::uint32_t Rol(std::uint32_t n, unsigned nShift)
{
    nShift &= 31;
    return nShift ? (n << nShift) | (n >> (32 - nShift)) : n;
}

Digest BrokenSha1(const void* pData, size_t nSize)
{
    std::uint32_t s[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    const unsigned char* p = static_cast<const unsigned char*>(pData);
    for (size_t nAt = 0; nAt < nSize; nAt += 64)   // as the client: no data, no block
    {
        unsigned char aBlock[64] = {};
        const size_t nTake = std::min<size_t>(64, nSize - nAt);
        // As 1.14d's client: every block is read from the start of the data, never from its own offset. Its
        // inputs are a password or a 28-byte proof, so only one block counts in practice.
        std::memcpy(aBlock, p, nTake);
        std::uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = aBlock[i * 4] | (aBlock[i * 4 + 1] << 8) | (aBlock[i * 4 + 2] << 16) | (std::uint32_t(aBlock[i * 4 + 3]) << 24);
        for (int i = 16; i < 80; ++i)
            w[i] = Rol(1, (w[i - 3] ^ w[i - 8] ^ w[i - 16] ^ w[i - 14]) & 31);
        std::uint32_t a = s[0], b = s[1], c = s[2], d = s[3], e = s[4], t;
        for (int n = 0; n < 80; ++n)
        {
            std::uint32_t f, k;
            if (n < 20) { f = (~b & d) | (c & b); k = 0x5A827999; }
            else if (n < 40) { f = d ^ c ^ b; k = 0x6ED9EBA1; }
            else if (n < 60) { f = ((c | b) & d) | (c & b); k = 0x8F1BBCDC; }
            else { f = d ^ c ^ b; k = 0xCA62C1D6; }
            t = Rol(a, 5) + f + w[n] + e + k;
            e = d; d = c; c = Rol(b, 30); b = a; a = t;
        }
        s[0] += a; s[1] += b; s[2] += c; s[3] += d; s[4] += e;
    }
    Digest tOut;
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 4; ++j)
            tOut.a[i * 4 + j] = static_cast<unsigned char>(s[i] >> (8 * j));
    return tOut;
}

Digest LogonProof(std::uint32_t nClientToken, std::uint32_t nServerToken, const Digest& tPasswordHash)
{
    unsigned char aInput[28];
    for (int j = 0; j < 4; ++j)
    {
        aInput[j] = static_cast<unsigned char>(nClientToken >> (8 * j));
        aInput[4 + j] = static_cast<unsigned char>(nServerToken >> (8 * j));
    }
    std::memcpy(aInput + 8, tPasswordHash.a, 20);
    return BrokenSha1(aInput, sizeof(aInput));
}

std::string Hex(const Digest& t)
{
    static const char* k = "0123456789abcdef";
    std::string s;
    for (unsigned char c : t.a)
    {
        s += k[c >> 4];
        s += k[c & 15];
    }
    return s;
}

bool FromHex(const std::string& s, Digest& t)
{
    if (s.size() != 40)
        return false;
    for (size_t i = 0; i < 20; ++i)
    {
        int n = 0;
        for (int j = 0; j < 2; ++j)
        {
            const char c = s[i * 2 + j];
            n <<= 4;
            if (c >= '0' && c <= '9') n |= c - '0';
            else if (c >= 'a' && c <= 'f') n |= c - 'a' + 10;
            else return false;
        }
        t.a[i] = static_cast<unsigned char>(n);
    }
    return true;
}

// --- Packets: 0xFF, the message id, a little-endian 16-bit length that includes the 4-byte header.
void Writer::U8(std::uint8_t n) { s.push_back(static_cast<char>(n)); }
void Writer::U16(std::uint16_t n) { U8(n & 0xFF); U8(n >> 8); }
void Writer::U32(std::uint32_t n) { U16(n & 0xFFFF); U16(n >> 16); }
void Writer::Str(const std::string& t) { s += t; s.push_back('\0'); }
void Writer::Bytes(const void* p, size_t n) { s.append(static_cast<const char*>(p), n); }

std::string Packet(std::uint8_t nId, const Writer& tBody)
{
    Writer w;
    w.U8(0xFF);
    w.U8(nId);
    w.U16(static_cast<std::uint16_t>(tBody.s.size() + 4));
    w.s += tBody.s;
    return w.s;
}

std::uint8_t Reader::U8() { if (n + 1 > s.size()) { bad = true; return 0; } return static_cast<unsigned char>(s[n++]); }
std::uint16_t Reader::U16() { const std::uint16_t a = U8(); return static_cast<std::uint16_t>(a | (U8() << 8)); }
std::uint32_t Reader::U32() { const std::uint32_t a = U16(); return a | (std::uint32_t(U16()) << 16); }
std::string Reader::Str()
{
    const size_t nEnd = s.find('\0', n);
    if (nEnd == std::string::npos) { bad = true; n = s.size(); return std::string(); }
    std::string t = s.substr(n, nEnd - n);
    n = nEnd + 1;
    return t;
}
bool Reader::Bytes(void* p, size_t nSize)
{
    if (n + nSize > s.size()) { bad = true; return false; }
    std::memcpy(p, s.data() + n, nSize);
    n += nSize;
    return true;
}

// --- Names.
std::string Lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// 1.14d's own account name rules, as Battle.net answered SID_CREATEACCOUNT2: 2 to 15 characters, letters, digits
// and the punctuation it allowed, no two punctuation marks together. 0 when it's good, else the reply's status.
std::uint32_t CheckAccountName(const std::string& sName)
{
    if (sName.size() < 2)
        return 1;   // too short
    if (sName.size() > 15)
        return 2;
    static const std::string kPunctuation = "-_.[]()`";
    int nAlnum = 0, nPunctuation = 0;
    bool bLastPunctuation = false;
    for (char c : sName)
    {
        const bool bAlnum = std::isalnum(static_cast<unsigned char>(c)) != 0;
        const bool bPunct = kPunctuation.find(c) != std::string::npos;
        if (!bAlnum && !bPunct)
            return 2;   // a character it doesn't allow
        if (bPunct && bLastPunctuation)
            return 7;   // two punctuation marks together
        nAlnum += bAlnum;
        nPunctuation += bPunct;
        bLastPunctuation = bPunct;
    }
    if (nAlnum < 1)
        return 6;
    if (nPunctuation > 3)
        return 8;
    return 0;
}

// --- Accounts: one line each in accounts.txt, "name<TAB>password hash<TAB>friend,friend".
Accounts::Accounts(const std::string& sFile) : m_sFile(sFile)
{
    std::ifstream tIn(m_sFile);
    std::string sLine;
    while (std::getline(tIn, sLine))
    {
        if (!sLine.empty() && sLine.back() == '\r')
            sLine.pop_back();
        std::stringstream ss(sLine);
        std::string sName, sHash, sFriends;
        if (!std::getline(ss, sName, '\t') || !std::getline(ss, sHash, '\t'))
            continue;
        std::getline(ss, sFriends);
        Account t;
        t.sName = sName;
        if (!FromHex(sHash, t.tHash))
            continue;
        std::stringstream sf(sFriends);
        std::string sFriend;
        while (std::getline(sf, sFriend, ','))
            if (!sFriend.empty())
                t.aFriends.push_back(sFriend);
        m_aAccounts[Lower(sName)] = t;
    }
}

Account* Accounts::Find(const std::string& sName)
{
    const auto it = m_aAccounts.find(Lower(sName));
    return it == m_aAccounts.end() ? nullptr : &it->second;
}

bool Accounts::Create(const std::string& sName, const Digest& tHash)
{
    if (Find(sName))
        return false;
    Account t;
    t.sName = sName;
    t.tHash = tHash;
    m_aAccounts[Lower(sName)] = t;
    Save();
    return true;
}

void Accounts::Save() const
{
    if (m_sFile.empty())
        return;
    const std::string sTemp = m_sFile + ".new";
    {
        std::ofstream tOut(sTemp, std::ios::binary | std::ios::trunc);
        for (const auto& tEntry : m_aAccounts)
        {
            tOut << tEntry.second.sName << '\t' << Hex(tEntry.second.tHash) << '\t';
            for (size_t i = 0; i < tEntry.second.aFriends.size(); ++i)
                tOut << (i ? "," : "") << tEntry.second.aFriends[i];
            tOut << "\n";
        }
    }
    std::remove(m_sFile.c_str());
    std::rename(sTemp.c_str(), m_sFile.c_str());
}

// --- The realm's characters.
static std::string HexBytes(const std::string& s)
{
    static const char* k = "0123456789abcdef";
    std::string t;
    for (unsigned char c : s)
    {
        t += k[c >> 4];
        t += k[c & 15];
    }
    return t;
}

static std::string FromHexBytes(const std::string& s)
{
    std::string t;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
    {
        int n = 0;
        for (int j = 0; j < 2; ++j)
        {
            const char c = s[i + j];
            n = n * 16 + (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0');
        }
        t.push_back(static_cast<char>(n));
    }
    return t;
}

Characters::Characters(const std::string& sFile) : m_sFile(sFile)
{
    std::ifstream tIn(m_sFile);
    std::string sLine;
    while (std::getline(tIn, sLine))
    {
        if (!sLine.empty() && sLine.back() == '\r')
            sLine.pop_back();
        std::vector<std::string> a;
        std::stringstream ss(sLine);
        std::string sField;
        while (std::getline(ss, sField, '\t'))
            a.push_back(sField);
        if (a.size() < 7)
            continue;
        Character t;
        t.sName = a[0];
        t.sAccount = a[1];
        t.nClass = static_cast<std::uint32_t>(std::strtoul(a[2].c_str(), nullptr, 10));
        t.nFlags = static_cast<std::uint16_t>(std::strtoul(a[3].c_str(), nullptr, 10));
        t.sPreview = FromHexBytes(a[4]);
        t.nCreated = static_cast<std::uint32_t>(std::strtoul(a[5].c_str(), nullptr, 10));
        t.nPlayed = static_cast<std::uint32_t>(std::strtoul(a[6].c_str(), nullptr, 10));
        m_aCharacters[Lower(t.sName)] = t;
    }
}

Character* Characters::Find(const std::string& sName)
{
    const auto it = m_aCharacters.find(Lower(sName));
    return it == m_aCharacters.end() ? nullptr : &it->second;
}

std::vector<Character*> Characters::OfAccount(const std::string& sAccount)
{
    std::vector<Character*> a;
    for (auto& tEntry : m_aCharacters)
        if (Lower(tEntry.second.sAccount) == Lower(sAccount))
            a.push_back(&tEntry.second);
    std::sort(a.begin(), a.end(), [](const Character* x, const Character* y) { return x->nPlayed > y->nPlayed || (x->nPlayed == y->nPlayed && x->nCreated > y->nCreated); });
    return a;
}

bool Characters::Add(const Character& tCharacter)
{
    if (Find(tCharacter.sName))
        return false;
    m_aCharacters[Lower(tCharacter.sName)] = tCharacter;
    Save();
    return true;
}

bool Characters::Remove(const std::string& sName)
{
    if (!m_aCharacters.erase(Lower(sName)))
        return false;
    Save();
    return true;
}

void Characters::Save() const
{
    if (m_sFile.empty())
        return;
    const std::string sTemp = m_sFile + ".new";
    {
        std::ofstream tOut(sTemp, std::ios::binary | std::ios::trunc);
        for (const auto& tEntry : m_aCharacters)
        {
            const Character& t = tEntry.second;
            tOut << t.sName << '\t' << t.sAccount << '\t' << t.nClass << '\t' << t.nFlags << '\t' << HexBytes(t.sPreview) << '\t'
                 << t.nCreated << '\t' << t.nPlayed << "\n";
        }
    }
    std::remove(m_sFile.c_str());
    std::rename(sTemp.c_str(), m_sFile.c_str());
}

// Diablo II's character names: 2 to 15 letters, with at most one '-' or '_', and not first or last.
std::uint32_t CheckCharacterName(const std::string& sName)
{
    const std::uint32_t kInvalid = 0x15;
    if (sName.size() < 2 || sName.size() > 15)
        return kInvalid;
    int nMarks = 0;
    for (size_t i = 0; i < sName.size(); ++i)
    {
        const char c = sName[i];
        if (std::isalpha(static_cast<unsigned char>(c)))
            continue;
        if ((c == '-' || c == '_') && i != 0 && i + 1 != sName.size() && ++nMarks == 1)
            continue;
        return kInvalid;
    }
    return 0;
}

static void Encode14(std::string& s, std::uint16_t n)
{
    s.push_back(static_cast<char>((n & 0x7F) | 0x80));
    s.push_back(static_cast<char>(((n >> 7) & 0x7F) | 0x80));
}

std::string NewCharacterPreview(std::uint32_t nClass, std::uint16_t nFlags)
{
    std::string s;
    Encode14(s, 0x0E);                          // PREVIEW_VERSION
    s.append(11, '\xFF');                       // the gear: none
    s.push_back(static_cast<char>(nClass + 1));
    s.append(11, '\xFF');                       // its colours: none
    s.push_back(1);                             // level 1
    Encode14(s, nFlags);
    Encode14(s, 0);                             // the guild's flags
    s.append(3, '\xFF');                        // no guild colours or emblem; the guild tag (0) ends the string
    return s;
}

std::uint32_t SaveChecksum(const std::string& sSave)
{
    std::uint32_t n = 0;
    for (size_t i = 0; i < sSave.size(); ++i)
    {
        const std::uint32_t nByte = i >= 12 && i < 16 ? 0 : static_cast<unsigned char>(sSave[i]);
        n = (n << 1) + nByte + (n >> 31);
    }
    return n;
}

static void PutU32(std::string& s, size_t nAt, std::uint32_t n)
{
    for (int i = 0; i < 4; ++i)
        s[nAt + i] = static_cast<char>((n >> (8 * i)) & 0xFF);
}

static std::uint32_t GetU32(const std::string& s, size_t nAt)
{
    std::uint32_t n = 0;
    for (int i = 3; i >= 0; --i)
        n = (n << 8) | static_cast<unsigned char>(s[nAt + i]);
    return n;
}

std::string NewbieSave(const std::string& sName, std::uint32_t nClass, std::uint16_t nFlags)
{
    std::string s(0x14F, '\0');                 // D2SaveHeaderStrc
    PutU32(s, 0x00, 0xAA55AA55);
    PutU32(s, 0x04, 96);
    PutU32(s, 0x08, 0x14F);
    s.replace(0x14, std::min<size_t>(sName.size(), 15), sName.substr(0, 15));
    PutU32(s, 0x24, 0x01 | (nFlags & (0x04 | 0x20 | 0x40)));
    s[0x28] = static_cast<char>(nClass);
    s[0x2B] = 1;
    PutU32(s, 0x0C, SaveChecksum(s));
    return s;
}

bool ReadSaveHeader(const std::string& sSave, std::uint16_t& nFlags, unsigned& nLevel, std::string& sName)
{
    if (sSave.size() < 0x14F || GetU32(sSave, 0) != 0xAA55AA55)
        return false;
    nFlags = static_cast<std::uint16_t>(GetU32(sSave, 0x24) & 0xFFFF);
    nLevel = static_cast<unsigned char>(sSave[0x2B]);
    sName = sSave.substr(0x14, 16);
    sName = sName.substr(0, sName.find('\0'));
    return true;
}

bool LocksMatch(std::uint32_t nA, std::uint32_t nB)
{
    const std::uint32_t kStockJoinKey = 0x91A519B6, kNoLockToken = 0x1B115000;
    auto Norm = [&](std::uint32_t n) { return n == kStockJoinKey || n == 0 ? kNoLockToken : n; };
    return Norm(nA) == Norm(nB);
}

bool CheckGameName(const std::string& sName)
{
    if (sName.empty() || sName.size() > 15 || sName[0] == ' ')
        return false;
    for (unsigned char c : sName)
        if (c < 0x20 || c >= 0x7F || c == '\t')
            return false;
    return true;
}

} // namespace crossroads
