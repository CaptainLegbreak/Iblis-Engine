// Iblis Engine: mod folders over the game's MPQs (engine milestone E1, docs/MODDING.md).
//
// -profile NAME (on the command line or in IblisEngine.ini) loads Profiles/NAME.txt, next to the exe: the ids of the
// mods to load, one per line, in load order. Each mod is the folder Mods/<id>/, laid out as in the MPQs. Every file
// the game opens through Storm is looked up in those folders first, the last mod first, then in the MPQs as 1.14d
// does. -modlog also writes ModLog.txt next to the exe: each file served from a mod, once, with the mod it came
// from. Without -profile nothing here runs.
//
// Modern code with its own compiler options; the game's 2005 options and the link lists don't apply to it.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

extern "C" const char* IBLIS_CommandLine();   // Settings.cpp

namespace
{
struct ModState
{
    bool bActive = false;
    std::string sProfile;
    std::string sBase;                 // the exe's folder, with a trailing backslash
    std::vector<std::string> aFolders; // Mods\<id>\ for each mod, in load order
    bool bLog = false;                 // -modlog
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
    const char* p = IBLIS_CommandLine();
    for (; p && *p; ++p)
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
        const std::string sFolder = sState.sBase + "Mods\\" + sLine + "\\";
        if (!IsFolder(sFolder))
            Fail("Profile \"" + sProfile + "\" loads the mod \"" + sLine + "\", which isn't in " + sState.sBase + "Mods\\");
        for (const std::string& sOther : sState.aFolders)
        {
            if (_stricmp(sOther.c_str(), sFolder.c_str()) == 0)
                Fail("Profile \"" + sProfile + "\" lists the mod \"" + sLine + "\" twice.");
        }
        sState.aFolders.push_back(sFolder);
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
            for (const std::string& sFolder : sState.aFolders)
                sHeader += "  " + sFolder + "\r\n";
            sHeader += "Files served from a mod (each once):\r\n";
            DWORD nWritten = 0;
            WriteFile(hLog, sHeader.data(), static_cast<DWORD>(sHeader.size()), &nWritten, nullptr);
            CloseHandle(hLog);
        }
    }
    return sState;
}
}

// -modlog: a file served from a mod, the first time it is.
static void LogServed(const std::string& sName, const std::string& sPath)
{
    static std::vector<std::string> aLogged;
    std::string sKey = sName;
    for (char& c : sKey)
        c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    for (const std::string& sDone : aLogged)
    {
        if (sDone == sKey)
            return;
    }
    aLogged.push_back(sKey);
    HANDLE hLog = CreateFileA((State().sBase + "ModLog.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLog == INVALID_HANDLE_VALUE)
        return;
    const std::string sLine = "  " + sName + "  <-  " + sPath + "\r\n";
    DWORD nWritten = 0;
    WriteFile(hLog, sLine.data(), static_cast<DWORD>(sLine.size()), &nWritten, nullptr);
    CloseHandle(hLog);
}

// The profile's name, or "" without -profile.
extern "C" const char* IBLIS_ModProfile()
{
    return State().sProfile.c_str();
}

// The file a game path (data\global\excel\weapons.txt) comes from in the profile's mods, the last mod first: 1 and its
// full path in szOut, or 0 when no mod has it (or there is no profile). Paths that aren't relative to the game's data
// (a drive, a leading backslash, "..") are never looked up.
extern "C" int IBLIS_ModFindFile(const char* szName, char* szOut, int nOutSize)
{
    const ModState& tState = State();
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
    for (auto it = tState.aFolders.rbegin(); it != tState.aFolders.rend(); ++it)
    {
        const std::string sPath = *it + sName;
        const DWORD dwAttributes = GetFileAttributesA(sPath.c_str());
        if (dwAttributes == INVALID_FILE_ATTRIBUTES || (dwAttributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;
        if (sPath.size() + 1 > static_cast<size_t>(nOutSize))
            return 0;
        std::memcpy(szOut, sPath.c_str(), sPath.size() + 1);
        if (tState.bLog)
            LogServed(sName, sPath);
        return 1;
    }
    return 0;
}
