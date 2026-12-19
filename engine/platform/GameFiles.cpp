// Iblis Engine: the player's game files, looked for before the game starts (docs/ROADMAP.md, M8; engine/patches/0441).
//
// Iblis Engine plays from the player's own Diablo II: Lord of Destruction, patched to 1.14d, and ships none of its
// data. 1.14d, started where its archives aren't, ends with no word (d2data.mpq, d2sfx.mpq, d2speech.mpq, d2exp.mpq:
// ARCHIVE_LoadArchives fails and the program exits) or asks for its play disc (d2char.mpq). Here the archives it can't
// play without are looked for first, beside the program and in the working folder (the two places 1.14d's
// D2Win_10185_CheckCharMpq looks), and when one is missing a message names each missing file and the folder it was
// looked for in, and the program ends. With them all there nothing changes. With -direct (the game's data from loose
// files) nothing is looked for.
#include <windows.h>

#include <string>

#if defined(__linux__)
#include <SDL3/SDL.h>   // the message as a window too: the Win32 library's MessageBoxA only prints it
#endif

namespace
{
// Lord of Destruction's archives 1.14d can't play without (ARCHIVE_LoadArchives, D2Win_10185_CheckCharMpq), and
// 1.14d's own patch archive: music, movies and the expansion's speech are left out (the game plays without them).
// What 1.14d can't start without: ARCHIVE_LoadArchives' base archives with 1.14d's patch, and
// ARCHIVE_LoadExpansionArchives' (D2WinArchive.cpp), which asks for the "play disc" (d2char, d2music) or the
// "expansion disc" (d2xmusic, d2xtalk, d2xvideo) without end when one is missing. d2video.mpq is only the
// classic cinematics, played from the Cinematics menu, so it isn't required.
const char* const kRequired[] = { "d2data.mpq", "d2exp.mpq", "d2sfx.mpq", "d2speech.mpq", "patch_d2.mpq",
                                  "d2char.mpq", "d2music.mpq", "d2xmusic.mpq", "d2xtalk.mpq", "d2xvideo.mpq" };

bool Exists(const std::string& sPath)
{
    const DWORD n = GetFileAttributesA(sPath.c_str());
    return n != INVALID_FILE_ATTRIBUTES && !(n & FILE_ATTRIBUTE_DIRECTORY);
}

std::string ProgramPath()
{
    char szPath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, szPath, sizeof(szPath));
    return std::string(szPath);
}

std::string ProgramFolder()
{
    const std::string s = ProgramPath();
    const size_t n = s.find_last_of("\\/");
    return n == std::string::npos ? std::string(".") : s.substr(0, n);
}

std::string ProgramName()
{
    const std::string s = ProgramPath();
    const size_t n = s.find_last_of("\\/");
    const std::string sName = n == std::string::npos ? s : s.substr(n + 1);
    return sName.empty() ? std::string("IblisEngine64.exe") : sName;
}

// A folder as the player knows it: on Linux the Win32 library's Z:\ form made a Linux path again
std::string Shown(std::string s)
{
#if defined(__linux__)
    if (s.size() >= 2 && s[1] == ':')
        s = s.substr(2);
    for (char& c : s)
        if (c == '\\')
            c = '/';
    if (s.empty())
        s = "/";
#endif
    return s;
}

// Where the Blizzard installer said Diablo II is ("InstallPath" in its registry key, the user's or the machine's),
// when that folder holds d2data.mpq; "" otherwise
std::string RegisteredFolder()
{
#if defined(__linux__)
    return std::string();   // the Blizzard installer's key is Windows' only
#else
    const HKEY ahRoots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    for (HKEY hRoot : ahRoots)
    {
        HKEY hKey = nullptr;
        if (RegOpenKeyExA(hRoot, "Software\\Blizzard Entertainment\\Diablo II", 0, KEY_READ, &hKey) != ERROR_SUCCESS)
            continue;
        char szPath[MAX_PATH] = {};
        DWORD nSize = sizeof(szPath) - 1;
        DWORD nType = 0;
        const LONG nResult = RegQueryValueExA(hKey, "InstallPath", nullptr, &nType, (BYTE*)szPath, &nSize);
        RegCloseKey(hKey);
        if (nResult != ERROR_SUCCESS || nType != REG_SZ || !szPath[0])
            continue;
        std::string s(szPath);
        while (!s.empty() && (s.back() == '\\' || s.back() == '/'))
            s.pop_back();
        if (!s.empty() && Exists(s + "\\d2data.mpq"))
            return s;
    }
    return std::string();
#endif
}

bool HasFlag(const char* szArgs, const char* szFlag)
{
    if (!szArgs)
        return false;
    const std::string sArgs = std::string(" ") + szArgs + " ";
    std::string sLower;
    for (char c : sArgs)
        sLower += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
    return sLower.find(std::string(" ") + szFlag + " ") != std::string::npos;
}
}

// 1 to start the game, 0 (after the message) to end the program. szArgs: the game's flags (IBLIS_CommandLineArgs).
extern "C" int IBLIS_CheckGameFiles(const char* szArgs)
{
    if (HasFlag(szArgs, "-direct"))
        return 1;
    const std::string sFolder = ProgramFolder();
    std::string sMissing;
    for (const char* szName : kRequired)
        if (!Exists(sFolder + "\\" + szName) && !Exists(szName))
            sMissing += std::string("    ") + szName + "\n";
    if (sMissing.empty())
        return 1;

    std::string sText = "Iblis Engine plays from your own copy of Diablo II: Lord of Destruction, patched to 1.14d. "
                        "These of its files aren't in the folder it was started from:\n\n" + sMissing + "\nLooked for in:\n    " +
                        Shown(sFolder) + "\n\nPut " + ProgramName() + " (with its Mods folder, if you have one) in your Diablo II "
                        "folder, the one with d2data.mpq, and start it from there.";
    const std::string sRegistered = RegisteredFolder();
    if (!sRegistered.empty() && _stricmp(sRegistered.c_str(), sFolder.c_str()) != 0)
        sText += "\n\nYour Diablo II looks to be installed in:\n    " + sRegistered;
    MessageBoxA(nullptr, sText.c_str(), "Iblis Engine: Diablo II's files not found", MB_OK | MB_ICONERROR);
#if defined(__linux__)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Iblis Engine: Diablo II's files not found", sText.c_str(), nullptr);
#endif
    return 0;
}
