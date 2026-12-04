// Iblis Engine: mod folders and packed mods over the game's MPQs (engine milestone E1, docs/MODDING.md).
//
// -profile NAME (on the command line or in IblisEngine.ini) loads Profiles/NAME.txt, next to the exe: the ids of the
// mods to load, one per line, in load order. A mod is Mods/<id>/ (a folder laid out as in the MPQs), Mods/<id>.mpq
// or Mods/<id>.zip (the same layout, packed). Every file the game opens through Storm is looked up in the mods first,
// the last mod first, then in the MPQs as 1.14d does. -modlog also writes ModLog.txt next to the exe: each file
// served from a mod, once, with where it came from. Without -profile nothing here runs.
//
// Modern code with its own compiler options; the game's 2005 options and the link lists don't apply to it.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

extern "C" const char* IBLIS_CommandLine();   // Settings.cpp

// Storm (Source/Storm/SOURCE/SFILE.CPP): an .mpq mod is one more archive, asked by its handle.
int __stdcall SFileOpenArchive(const char* szMpqName, int nPriority, unsigned int dwFlags, void** phMpq);
int __stdcall SFileFileExistsEx(void* hArchive, const char* szFileName, int nFlags);

// Storm's zlib (Source/Storm/zlib), for a .zip mod's deflated files; its stream record, as Storm's zlib.h has it.
namespace stormzlib
{
typedef void* (__fastcall* alloc_func)(void* opaque, unsigned int items, unsigned int size);
typedef void (__fastcall* free_func)(void* opaque, void* address);
struct z_stream
{
    unsigned char* next_in;
    unsigned int avail_in;
    unsigned long total_in;
    unsigned char* next_out;
    unsigned int avail_out;
    unsigned long total_out;
    char* msg;
    void* state;
    alloc_func zalloc;
    free_func zfree;
    void* opaque;
    int data_type;
    unsigned long adler;
    unsigned long reserved;
};
}
extern "C" int __fastcall inflateInit2_(stormzlib::z_stream* strm, int windowBits, const char* version, int stream_size);
extern "C" int __fastcall inflate(stormzlib::z_stream* strm, int flush);
extern "C" int __fastcall inflateEnd(stormzlib::z_stream* strm);

namespace
{
std::string Lower(std::string s)
{
    for (char& c : s)
    {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        else if (c == '/')
            c = '\\';
    }
    return s;
}

// A .zip mod: its central directory, read once; each file it serves is unpacked once into the cache folder.
struct ZipEntry
{
    std::uint32_t nLocalOffset = 0;
    std::uint32_t nPacked = 0;
    std::uint32_t nSize = 0;
    std::uint16_t nMethod = 0;   // 0 stored, 8 deflated
};

struct Mod
{
    enum Kind { Folder, Mpq, Zip } eKind = Folder;
    std::string sId;
    std::string sPath;    // the folder (with a trailing backslash) or the packed file
    void* hArchive = nullptr;              // .mpq, opened on first use
    bool bOpened = false;
    std::map<std::string, ZipEntry> aZip;  // .zip: lower-case name with backslashes -> entry
    std::string sCache;                    // .zip: where its files are unpacked, with a trailing backslash
};

struct ModState
{
    bool bActive = false;
    std::string sProfile;
    std::string sBase;   // the exe's folder, with a trailing backslash
    std::vector<std::unique_ptr<Mod>> aMods;   // in load order
    bool bLog = false;   // -modlog
};

bool HasFlag(const char* szFlag)
{
    const size_t nLength = std::strlen(szFlag);
    for (const char* p = IBLIS_CommandLine(); p && *p; ++p)
    {
        if ((p[0] == '-' || p[0] == '/') && _strnicmp(p + 1, szFlag, nLength) == 0 && (!p[1 + nLength] || p[1 + nLength] == ' ' || p[1 + nLength] == '\t'))
            return true;
    }
    return false;
}

std::string ExeFolder()
{
    char szPath[MAX_PATH];
    const DWORD nLength = GetModuleFileNameA(nullptr, szPath, MAX_PATH);
    if (!nLength || nLength >= MAX_PATH)
        return std::string();
    std::string sPath(szPath, nLength);
    const size_t nSlash = sPath.find_last_of("\\/");
    return nSlash == std::string::npos ? std::string() : sPath.substr(0, nSlash + 1);
}

// A profile name or a mod id: letters, digits, '-', '_' and '.', not starting with '.'.
bool ValidName(const std::string& sName)
{
    if (sName.empty() || sName.size() > 64 || sName[0] == '.')
        return false;
    for (const char c : sName)
    {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'))
            return false;
    }
    return true;
}

// The first -profile on the line (the command line's, then the settings file's).
std::string ProfileArgument()
{
    for (const char* p = IBLIS_CommandLine(); p && *p; ++p)
    {
        if ((p[0] == '-' || p[0] == '/') && _strnicmp(p + 1, "profile", 7) == 0 && (p[8] == ' ' || p[8] == '\t'))
        {
            const char* q = p + 8;
            while (*q == ' ' || *q == '\t')
                ++q;
            const char* szEnd = q;
            while (*szEnd && *szEnd != ' ' && *szEnd != '\t')
                ++szEnd;
            return std::string(q, szEnd - q);
        }
    }
    return std::string();
}

[[noreturn]] void Fail(const std::string& sMessage)
{
    MessageBoxA(nullptr, sMessage.c_str(), "Iblis Engine: mods", MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

bool IsFolder(const std::string& sPath)
{
    const DWORD dwAttributes = GetFileAttributesA(sPath.c_str());
    return dwAttributes != INVALID_FILE_ATTRIBUTES && (dwAttributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool IsFile(const std::string& sPath)
{
    const DWORD dwAttributes = GetFileAttributesA(sPath.c_str());
    return dwAttributes != INVALID_FILE_ATTRIBUTES && !(dwAttributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool ReadAt(HANDLE hFile, std::uint64_t nOffset, void* pBuffer, DWORD nSize)
{
    LARGE_INTEGER tAt;
    tAt.QuadPart = static_cast<LONGLONG>(nOffset);
    DWORD nRead = 0;
    return SetFilePointerEx(hFile, tAt, nullptr, FILE_BEGIN) && ReadFile(hFile, pBuffer, nSize, &nRead, nullptr) && nRead == nSize;
}

std::uint16_t U16(const unsigned char* p)
{
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t U32(const unsigned char* p)
{
    return static_cast<std::uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16)) | (static_cast<std::uint32_t>(p[3]) << 24);
}

// A .zip's central directory (no Zip64: a mod's files are far below 4 GB). Folders and encrypted entries are left
// out; an entry packed another way than stored or deflated is listed and refused when it's asked for.
void ReadZip(Mod& tMod)
{
    HANDLE hFile = CreateFileA(tMod.sPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        Fail("Can't open the mod \"" + tMod.sId + "\": " + tMod.sPath);
    LARGE_INTEGER tSize;
    GetFileSizeEx(hFile, &tSize);
    const std::uint64_t nFileSize = static_cast<std::uint64_t>(tSize.QuadPart);
    // The end-of-central-directory record: in the last 22 + 65535 bytes.
    const DWORD nTail = static_cast<DWORD>(nFileSize < 22 + 65535 ? nFileSize : 22 + 65535);
    std::vector<unsigned char> aTail(nTail);
    if (nTail < 22 || !ReadAt(hFile, nFileSize - nTail, aTail.data(), nTail))
    {
        CloseHandle(hFile);
        Fail("The mod \"" + tMod.sId + "\" isn't a zip file: " + tMod.sPath);
    }
    long nEnd = -1;
    for (long i = static_cast<long>(nTail) - 22; i >= 0; --i)
    {
        if (U32(&aTail[i]) == 0x06054B50)
        {
            nEnd = i;
            break;
        }
    }
    if (nEnd < 0)
    {
        CloseHandle(hFile);
        Fail("The mod \"" + tMod.sId + "\" isn't a zip file: " + tMod.sPath);
    }
    const std::uint32_t nDirSize = U32(&aTail[nEnd + 12]), nDirOffset = U32(&aTail[nEnd + 16]);
    std::vector<unsigned char> aDir(nDirSize);
    if (!nDirSize || nDirOffset + static_cast<std::uint64_t>(nDirSize) > nFileSize || !ReadAt(hFile, nDirOffset, aDir.data(), nDirSize))
    {
        CloseHandle(hFile);
        Fail("The mod \"" + tMod.sId + "\" is an empty or broken zip file: " + tMod.sPath);
    }
    CloseHandle(hFile);
    size_t nAt = 0;
    while (nAt + 46 <= aDir.size() && U32(&aDir[nAt]) == 0x02014B50)
    {
        const std::uint16_t nFlags = U16(&aDir[nAt + 8]), nNameLength = U16(&aDir[nAt + 28]);
        const std::uint16_t nExtraLength = U16(&aDir[nAt + 30]), nCommentLength = U16(&aDir[nAt + 32]);
        if (nAt + 46 + nNameLength > aDir.size())
            break;
        ZipEntry tEntry;
        tEntry.nMethod = U16(&aDir[nAt + 10]);
        tEntry.nPacked = U32(&aDir[nAt + 20]);
        tEntry.nSize = U32(&aDir[nAt + 24]);
        tEntry.nLocalOffset = U32(&aDir[nAt + 42]);
        const std::string sName(reinterpret_cast<const char*>(&aDir[nAt + 46]), nNameLength);
        if (!(nFlags & 1) && !sName.empty() && sName.back() != '/' && sName.back() != '\\' && sName.find("..") == std::string::npos)
            tMod.aZip[Lower(sName)] = tEntry;
        nAt += 46 + nNameLength + nExtraLength + nCommentLength;
    }
    // The cache: under %LOCALAPPDATA%, named by the zip's id, size and time, so a changed zip unpacks afresh.
    FILETIME tWrite = {};
    WIN32_FILE_ATTRIBUTE_DATA tData;
    if (GetFileAttributesExA(tMod.sPath.c_str(), GetFileExInfoStandard, &tData))
        tWrite = tData.ftLastWriteTime;
    char szLocal[MAX_PATH];
    const DWORD nLocal = GetEnvironmentVariableA("LOCALAPPDATA", szLocal, MAX_PATH);
    const std::string sRoot = nLocal && nLocal < MAX_PATH ? std::string(szLocal) + "\\IblisEngine\\ModCache\\" : ExeFolder() + "ModCache\\";
    char szStamp[64];
    wsprintfA(szStamp, "-%I64u-%08lx%08lx\\", nFileSize, tWrite.dwHighDateTime, tWrite.dwLowDateTime);
    tMod.sCache = sRoot + tMod.sId + szStamp;
}

void* __fastcall ZAlloc(void*, unsigned int nItems, unsigned int nSize)
{
    return std::calloc(nItems, nSize);
}

void __fastcall ZFree(void*, void* pAddress)
{
    std::free(pAddress);
}

bool MakeFolders(const std::string& sPath)
{
    for (size_t i = 3; i < sPath.size(); ++i)
    {
        if (sPath[i] == '\\')
        {
            const std::string sDir = sPath.substr(0, i);
            if (!CreateDirectoryA(sDir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
        }
    }
    return true;
}

// A .zip mod's file, unpacked into the cache if it isn't there yet: its path there, or "" on failure.
std::string Unpack(const Mod& tMod, const std::string& sKey, const ZipEntry& tEntry)
{
    const std::string sOut = tMod.sCache + sKey;
    WIN32_FILE_ATTRIBUTE_DATA tData;
    if (GetFileAttributesExA(sOut.c_str(), GetFileExInfoStandard, &tData) && !tData.nFileSizeHigh && tData.nFileSizeLow == tEntry.nSize)
        return sOut;
    if (tEntry.nMethod != 0 && tEntry.nMethod != 8)
        return std::string();
    HANDLE hFile = CreateFileA(tMod.sPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        return std::string();
    unsigned char aLocal[30];
    std::vector<unsigned char> aPacked(tEntry.nPacked);
    bool bOk = ReadAt(hFile, tEntry.nLocalOffset, aLocal, 30) && U32(aLocal) == 0x04034B50;
    if (bOk)
    {
        const std::uint64_t nData = tEntry.nLocalOffset + 30ull + U16(aLocal + 26) + U16(aLocal + 28);
        bOk = !tEntry.nPacked || ReadAt(hFile, nData, aPacked.data(), tEntry.nPacked);
    }
    CloseHandle(hFile);
    if (!bOk)
        return std::string();
    std::vector<unsigned char> aData;
    if (tEntry.nMethod == 0)
    {
        aData.swap(aPacked);
        aData.resize(tEntry.nSize);
    }
    else
    {
        aData.resize(tEntry.nSize ? tEntry.nSize : 1);
        stormzlib::z_stream tStream = {};
        tStream.next_in = aPacked.data();
        tStream.avail_in = tEntry.nPacked;
        tStream.next_out = aData.data();
        tStream.avail_out = tEntry.nSize;
        tStream.zalloc = ZAlloc;
        tStream.zfree = ZFree;
        if (inflateInit2_(&tStream, -15, "1.2.8", static_cast<int>(sizeof(tStream))) != 0)
            return std::string();
        const int nResult = inflate(&tStream, 4);   // Z_FINISH
        inflateEnd(&tStream);
        if (nResult != 1 || tStream.total_out != tEntry.nSize)   // Z_STREAM_END
            return std::string();
        aData.resize(tEntry.nSize);
    }
    if (!MakeFolders(sOut))
        return std::string();
    const std::string sTemp = sOut + ".part";
    HANDLE hOut = CreateFileA(sTemp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (hOut == INVALID_HANDLE_VALUE)
        return std::string();
    DWORD nWritten = 0;
    const bool bWritten = aData.empty() || (WriteFile(hOut, aData.data(), static_cast<DWORD>(aData.size()), &nWritten, nullptr) && nWritten == aData.size());
    CloseHandle(hOut);
    if (!bWritten || !MoveFileExA(sTemp.c_str(), sOut.c_str(), MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileA(sTemp.c_str());
        return std::string();
    }
    return sOut;
}

const ModState& State()
{
    static ModState sState;
    static bool bLoaded = false;
    if (bLoaded)
        return sState;
    bLoaded = true;

    const std::string sProfile = ProfileArgument();
    if (sProfile.empty())
        return sState;
    if (!ValidName(sProfile))
        Fail("-profile \"" + sProfile + "\": a profile name is letters, digits, '-', '_' and '.'.");
    sState.sBase = ExeFolder();
    const std::string sFile = sState.sBase + "Profiles\\" + sProfile + ".txt";

    HANDLE hFile = CreateFileA(sFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        Fail("Profile \"" + sProfile + "\" not found: " + sFile);
    std::string sText;
    char aBuffer[4096];
    DWORD nRead = 0;
    while (sText.size() < 65536 && ReadFile(hFile, aBuffer, sizeof(aBuffer), &nRead, nullptr) && nRead)
        sText.append(aBuffer, nRead);
    CloseHandle(hFile);

    // One mod id per line; text after '#' is a comment.
    const std::string sMods = sState.sBase + "Mods\\";
    size_t nStart = 0;
    while (nStart < sText.size())
    {
        size_t nEnd = sText.find('\n', nStart);
        if (nEnd == std::string::npos)
            nEnd = sText.size();
        std::string sLine = sText.substr(nStart, nEnd - nStart);
        nStart = nEnd + 1;
        const size_t nHash = sLine.find('#');
        if (nHash != std::string::npos)
            sLine.resize(nHash);
        const size_t nFirst = sLine.find_first_not_of(" \t\r");
        if (nFirst == std::string::npos)
            continue;
        sLine = sLine.substr(nFirst, sLine.find_last_not_of(" \t\r") - nFirst + 1);
        if (!ValidName(sLine))
            Fail("Profile \"" + sProfile + "\": \"" + sLine + "\" isn't a mod id (letters, digits, '-', '_' and '.').");
        for (const auto& pOther : sState.aMods)
        {
            if (_stricmp(pOther->sId.c_str(), sLine.c_str()) == 0)
                Fail("Profile \"" + sProfile + "\" lists the mod \"" + sLine + "\" twice.");
        }
        const bool bFolder = IsFolder(sMods + sLine), bMpq = IsFile(sMods + sLine + ".mpq"), bZip = IsFile(sMods + sLine + ".zip");
        if (bFolder + bMpq + bZip > 1)
            Fail("The mod \"" + sLine + "\" is in " + sMods + " more than once (as a folder, an .mpq or a .zip): keep one.");
        if (!bFolder && !bMpq && !bZip)
            Fail("Profile \"" + sProfile + "\" loads the mod \"" + sLine + "\", which isn't in " + sMods + " (as a folder, an .mpq or a .zip).");
        auto pMod = std::make_unique<Mod>();
        pMod->sId = sLine;
        if (bFolder)
        {
            pMod->eKind = Mod::Folder;
            pMod->sPath = sMods + sLine + "\\";
        }
        else if (bMpq)
        {
            pMod->eKind = Mod::Mpq;
            pMod->sPath = sMods + sLine + ".mpq";
        }
        else
        {
            pMod->eKind = Mod::Zip;
            pMod->sPath = sMods + sLine + ".zip";
            ReadZip(*pMod);
        }
        sState.aMods.push_back(std::move(pMod));
    }
    sState.sProfile = sProfile;
    sState.bActive = true;
    sState.bLog = HasFlag("modlog");
    if (sState.bLog)
    {
        HANDLE hLog = CreateFileA((sState.sBase + "ModLog.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (hLog != INVALID_HANDLE_VALUE)
        {
            std::string sHeader = "Profile " + sProfile + ", mods in load order:\r\n";
            for (const auto& pMod : sState.aMods)
                sHeader += "  " + pMod->sPath + "\r\n";
            sHeader += "Files served from a mod (each once):\r\n";
            DWORD nWritten = 0;
            WriteFile(hLog, sHeader.data(), static_cast<DWORD>(sHeader.size()), &nWritten, nullptr);
            CloseHandle(hLog);
        }
    }
    return sState;
}

// -modlog: a file served from a mod, the first time it is.
void LogServed(const std::string& sName, const std::string& sFrom)
{
    static std::vector<std::string> aLogged;
    const std::string sKey = Lower(sName);
    for (const std::string& sDone : aLogged)
    {
        if (sDone == sKey)
            return;
    }
    aLogged.push_back(sKey);
    HANDLE hLog = CreateFileA((State().sBase + "ModLog.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLog == INVALID_HANDLE_VALUE)
        return;
    const std::string sLine = "  " + sName + "  <-  " + sFrom + "\r\n";
    DWORD nWritten = 0;
    WriteFile(hLog, sLine.data(), static_cast<DWORD>(sLine.size()), &nWritten, nullptr);
    CloseHandle(hLog);
}
}

// The profile's name, or "" without -profile.
extern "C" const char* IBLIS_ModProfile()
{
    return State().sProfile.c_str();
}

// Where a game path (data\global\excel\weapons.txt) comes from in the profile's mods, the last mod first:
// 1 and a file on disk in szOut (a folder mod's file, or a .zip mod's unpacked into the cache), 2 and an .mpq mod's
// archive in *phArchive, or 0 when no mod has it (or there is no profile). Paths that aren't relative to the game's
// data (a drive, a leading backslash, "..") are never looked up. Called under Storm's file lock.
extern "C" int IBLIS_ModFindFile(const char* szName, char* szOut, int nOutSize, void** phArchive)
{
    const ModState& tState = State();
    if (phArchive)
        *phArchive = nullptr;
    if (!tState.bActive || !szName || !*szName || !szOut || nOutSize <= 0)
        return 0;
    std::string sName(szName);
    for (char& c : sName)
    {
        if (c == '/')
            c = '\\';
    }
    if (sName[0] == '\\' || sName.find(':') != std::string::npos || sName.find("..") != std::string::npos)
        return 0;
    for (auto it = tState.aMods.rbegin(); it != tState.aMods.rend(); ++it)
    {
        Mod& tMod = **it;
        if (tMod.eKind == Mod::Folder)
        {
            const std::string sPath = tMod.sPath + sName;
            if (!IsFile(sPath))
                continue;
            if (sPath.size() + 1 > static_cast<size_t>(nOutSize))
                return 0;
            std::memcpy(szOut, sPath.c_str(), sPath.size() + 1);
            if (tState.bLog)
                LogServed(sName, sPath);
            return 1;
        }
        if (tMod.eKind == Mod::Mpq)
        {
            if (!tMod.bOpened)
            {
                tMod.bOpened = true;
                // The lowest priority: a search of every archive still finds the game's files first, and this one is
                // asked by its handle, at its place in the load order.
                if (!SFileOpenArchive(tMod.sPath.c_str(), 1, 0, &tMod.hArchive))
                    Fail("Can't open the mod \"" + tMod.sId + "\" as an MPQ: " + tMod.sPath);
            }
            if (!tMod.hArchive || !phArchive || !SFileFileExistsEx(tMod.hArchive, sName.c_str(), 0))
                continue;
            *phArchive = tMod.hArchive;
            if (tState.bLog)
                LogServed(sName, tMod.sPath);
            return 2;
        }
        const std::string sKey = Lower(sName);
        const auto itEntry = tMod.aZip.find(sKey);
        if (itEntry == tMod.aZip.end())
            continue;
        const std::string sPath = Unpack(tMod, sKey, itEntry->second);
        if (sPath.empty())
            Fail("Can't unpack " + sName + " from the mod \"" + tMod.sId + "\" (" + tMod.sPath + "): only stored and deflated files are read.");
        if (sPath.size() + 1 > static_cast<size_t>(nOutSize))
            return 0;
        std::memcpy(szOut, sPath.c_str(), sPath.size() + 1);
        if (tState.bLog)
            LogServed(sName, tMod.sPath + " (unpacked to " + sPath + ")");
        return 1;
    }
    return 0;
}
