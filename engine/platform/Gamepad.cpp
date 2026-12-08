// Iblis Engine: the gamepad (docs/CONTROLLER.md). -controller reads the first gamepad SDL 3 finds, each frame, for
// the client's controller code (engine/patches/0125-controller.patch) and the front end's menus
// (0126-controller-menus.patch). Without -controller nothing here runs and SDL's gamepad subsystem is never started.
//
// Modern code with its own compiler options; the game's 2005 options and the link lists don't apply to it.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>

extern "C" const char* IBLIS_CommandLine();   // Settings.cpp

// What the client reads each frame. Buttons are bits of IblisPadButton; nPressed and nReleased hold the changes since
// the last poll. Sticks are -1..1 after the dead zone (y down), triggers 0..1.
struct IblisPad
{
    int bConnected;
    float fLeftX, fLeftY, fRightX, fRightY;
    float fLeftTrigger, fRightTrigger;
    unsigned int nButtons, nPressed, nReleased;
};

enum IblisPadButton
{
    IBLIS_PAD_A = 1 << 0,        // south
    IBLIS_PAD_B = 1 << 1,        // east
    IBLIS_PAD_X = 1 << 2,        // west
    IBLIS_PAD_Y = 1 << 3,        // north
    IBLIS_PAD_LB = 1 << 4,
    IBLIS_PAD_RB = 1 << 5,
    IBLIS_PAD_BACK = 1 << 6,
    IBLIS_PAD_START = 1 << 7,
    IBLIS_PAD_LSTICK = 1 << 8,
    IBLIS_PAD_RSTICK = 1 << 9,
    IBLIS_PAD_UP = 1 << 10,
    IBLIS_PAD_DOWN = 1 << 11,
    IBLIS_PAD_LEFT = 1 << 12,
    IBLIS_PAD_RIGHT = 1 << 13,
    IBLIS_PAD_LT = 1 << 14,      // a trigger past half way
    IBLIS_PAD_RT = 1 << 15,
};

namespace
{
bool HasFlag(const char* szFlag)
{
    const size_t nLength = std::strlen(szFlag);
    const char* szLine = IBLIS_CommandLine();
    for (const char* p = szLine; p && *p; ++p)
    {
        if ((p[0] == '-' || p[0] == '/') && (p == szLine || p[-1] == ' ' || p[-1] == '\t') && _strnicmp(p + 1, szFlag, nLength) == 0
            && (!p[1 + nLength] || p[1 + nLength] == ' ' || p[1 + nLength] == '\t' || p[1 + nLength] == '\r' || p[1 + nLength] == '\n'))
            return true;
    }
    return false;
}

// -testpad FILE (a test switch, docs/CONTROLLER.md): a script of pad states in place of a gamepad, one line each:
// frames buttons leftX leftY [rightX rightY], buttons as names joined with + (A+RT) or - for none. The last line holds.
struct ScriptStep
{
    int nFrames;
    unsigned int nButtons;
    float fLeftX, fLeftY, fRightX, fRightY;
};

struct PadState
{
    int nEnabled = -1;
    bool bStarted = false;
    SDL_Gamepad* pPad = nullptr;
    unsigned long long nNextLook = 0;   // when to look for a gamepad again, in SDL ticks
    unsigned int nButtons = 0;
    bool bScript = false;
    std::vector<ScriptStep> aScript;
    size_t nStep = 0;
    int nStepFrame = 0;
};

PadState& State()
{
    static PadState sState;
    return sState;
}

// A stick's two axes with a round dead zone: inside it nothing, past it the rest of the travel rescaled to 0..1, so a
// small push still moves slowly.
void Stick(Sint16 nRawX, Sint16 nRawY, float& fX, float& fY)
{
    const float kDeadZone = 0.2f;
    float x = nRawX / 32767.0f, y = nRawY / 32767.0f;
    const float fLength = std::sqrt(x * x + y * y);
    if (fLength <= kDeadZone)
    {
        fX = fY = 0;
        return;
    }
    const float fScaled = std::min(1.0f, (fLength - kDeadZone) / (1.0f - kDeadZone));
    fX = x / fLength * fScaled;
    fY = y / fLength * fScaled;
}
}

std::string SwitchText(const char* szName)
{
    const size_t nLength = std::strlen(szName);
    const char* szLine = IBLIS_CommandLine();
    for (const char* p = szLine; p && *p; ++p)
    {
        if ((p[0] == '-' || p[0] == '/') && (p == szLine || p[-1] == ' ' || p[-1] == '\t') && _strnicmp(p + 1, szName, nLength) == 0
            && (p[1 + nLength] == ' ' || p[1 + nLength] == '\t'))
        {
            const char* q = p + 1 + nLength;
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

void LoadScript(PadState& tState, const std::string& sFile)
{
    FILE* pFile = std::fopen(sFile.c_str(), "r");
    if (!pFile)
        return;
    static const struct { const char* szName; unsigned int nBit; } kNames[] = {
        { "A", IBLIS_PAD_A }, { "B", IBLIS_PAD_B }, { "X", IBLIS_PAD_X }, { "Y", IBLIS_PAD_Y }, { "LB", IBLIS_PAD_LB },
        { "RB", IBLIS_PAD_RB }, { "BACK", IBLIS_PAD_BACK }, { "START", IBLIS_PAD_START }, { "LS", IBLIS_PAD_LSTICK },
        { "RS", IBLIS_PAD_RSTICK }, { "UP", IBLIS_PAD_UP }, { "DOWN", IBLIS_PAD_DOWN }, { "LEFT", IBLIS_PAD_LEFT },
        { "RIGHT", IBLIS_PAD_RIGHT }, { "LT", IBLIS_PAD_LT }, { "RT", IBLIS_PAD_RT },
    };
    char szLine[256];
    while (std::fgets(szLine, sizeof(szLine), pFile))
    {
        ScriptStep tStep = {};
        char szButtons[128] = {};
        if (std::sscanf(szLine, "%d %127s %f %f %f %f", &tStep.nFrames, szButtons, &tStep.fLeftX, &tStep.fLeftY, &tStep.fRightX, &tStep.fRightY) < 4)
            continue;
        for (char* szName = std::strtok(szButtons, "+"); szName; szName = std::strtok(nullptr, "+"))
        {
            for (const auto& t : kNames)
            {
                if (_stricmp(szName, t.szName) == 0)
                    tStep.nButtons |= t.nBit;
            }
        }
        tState.aScript.push_back(tStep);
    }
    std::fclose(pFile);
}

// -controller: the option is on (it doesn't say a gamepad is connected).
extern "C" int IBLIS_PadEnabled()
{
    PadState& tState = State();
    if (tState.nEnabled < 0)
        tState.nEnabled = HasFlag("controller") ? 1 : 0;
    return tState.nEnabled;
}

// Reads the gamepad into *pPad; 0 (and bConnected 0) when the option is off or no gamepad is connected. Looks for a
// gamepad once a second while there is none, so one plugged in during play is picked up.
extern "C" int IBLIS_PadPoll(IblisPad* pPad)
{
    std::memset(pPad, 0, sizeof(*pPad));
    if (!IBLIS_PadEnabled())
        return 0;
    PadState& tState = State();
    if (!tState.bStarted && !SwitchText("testpad").empty())
    {
        tState.bStarted = true;
        tState.bScript = true;
        LoadScript(tState, SwitchText("testpad"));
    }
    if (tState.bScript)
    {
        if (tState.aScript.empty())
            return 0;
        const ScriptStep& tStep = tState.aScript[tState.nStep];
        pPad->bConnected = 1;
        pPad->fLeftX = tStep.fLeftX;
        pPad->fLeftY = tStep.fLeftY;
        pPad->fRightX = tStep.fRightX;
        pPad->fRightY = tStep.fRightY;
        pPad->fLeftTrigger = (tStep.nButtons & IBLIS_PAD_LT) ? 1.0f : 0.0f;
        pPad->fRightTrigger = (tStep.nButtons & IBLIS_PAD_RT) ? 1.0f : 0.0f;
        pPad->nButtons = tStep.nButtons;
        pPad->nPressed = tStep.nButtons & ~tState.nButtons;
        pPad->nReleased = tState.nButtons & ~tStep.nButtons;
        tState.nButtons = tStep.nButtons;
        if (++tState.nStepFrame >= tStep.nFrames && tState.nStep + 1 < tState.aScript.size())
        {
            ++tState.nStep;
            tState.nStepFrame = 0;
        }
        return 1;
    }
    if (!tState.bStarted)
    {
        tState.bStarted = true;
        // the game's message loop pumps the window; SDL reads the pads on its own thread
        SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        {
            tState.nEnabled = 0;
            return 0;
        }
    }
    SDL_UpdateGamepads();
    if (tState.pPad && !SDL_GamepadConnected(tState.pPad))
    {
        SDL_CloseGamepad(tState.pPad);
        tState.pPad = nullptr;
        tState.nButtons = 0;
    }
    if (!tState.pPad && SDL_GetTicks() >= tState.nNextLook)
    {
        tState.nNextLook = SDL_GetTicks() + 1000;
        int nCount = 0;
        SDL_JoystickID* pIds = SDL_GetGamepads(&nCount);
        if (pIds)
        {
            for (int i = 0; i < nCount && !tState.pPad; ++i)
                tState.pPad = SDL_OpenGamepad(pIds[i]);
            SDL_free(pIds);
        }
    }
    SDL_Gamepad* p = tState.pPad;
    if (!p)
        return 0;

    pPad->bConnected = 1;
    Stick(SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTX), SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTY), pPad->fLeftX, pPad->fLeftY);
    Stick(SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_RIGHTX), SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_RIGHTY), pPad->fRightX, pPad->fRightY);
    pPad->fLeftTrigger = std::max(0, static_cast<int>(SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFT_TRIGGER))) / 32767.0f;
    pPad->fRightTrigger = std::max(0, static_cast<int>(SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER))) / 32767.0f;

    static const struct { SDL_GamepadButton eButton; unsigned int nBit; } kButtons[] = {
        { SDL_GAMEPAD_BUTTON_SOUTH, IBLIS_PAD_A }, { SDL_GAMEPAD_BUTTON_EAST, IBLIS_PAD_B },
        { SDL_GAMEPAD_BUTTON_WEST, IBLIS_PAD_X }, { SDL_GAMEPAD_BUTTON_NORTH, IBLIS_PAD_Y },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, IBLIS_PAD_LB }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, IBLIS_PAD_RB },
        { SDL_GAMEPAD_BUTTON_BACK, IBLIS_PAD_BACK }, { SDL_GAMEPAD_BUTTON_START, IBLIS_PAD_START },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK, IBLIS_PAD_LSTICK }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, IBLIS_PAD_RSTICK },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, IBLIS_PAD_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, IBLIS_PAD_DOWN },
        { SDL_GAMEPAD_BUTTON_DPAD_LEFT, IBLIS_PAD_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, IBLIS_PAD_RIGHT },
    };
    unsigned int nButtons = 0;
    for (const auto& t : kButtons)
    {
        if (SDL_GetGamepadButton(p, t.eButton))
            nButtons |= t.nBit;
    }
    if (pPad->fLeftTrigger > 0.5f)
        nButtons |= IBLIS_PAD_LT;
    if (pPad->fRightTrigger > 0.5f)
        nButtons |= IBLIS_PAD_RT;
    pPad->nButtons = nButtons;
    pPad->nPressed = nButtons & ~tState.nButtons;
    pPad->nReleased = tState.nButtons & ~nButtons;
    tState.nButtons = nButtons;
    return 1;
}

// Rumble, each motor 0..1, for nMs milliseconds (D2R's ControllerRumbleData: low and high frequency, a length).
extern "C" void IBLIS_PadRumble(float fLow, float fHigh, int nMs)
{
    PadState& tState = State();
    if (!tState.pPad || nMs <= 0)
        return;
    auto Motor = [](float f) -> Uint16 { return static_cast<Uint16>(std::min(1.0f, std::max(0.0f, f)) * 65535.0f); };
    SDL_RumbleGamepad(tState.pPad, Motor(fLow), Motor(fHigh), static_cast<Uint32>(nMs));
}

// The OS cursor, moved by a stick while a panel or menu is open (docs/CONTROLLER.md, "Cursor"), and its buttons.
// Screen pixels; the game sees the moves and clicks as it sees the mouse's.
extern "C" void IBLIS_PadMoveCursor(int nDeltaX, int nDeltaY)
{
    POINT tPoint;
    if (!GetCursorPos(&tPoint))
        return;
    SetCursorPos(tPoint.x + nDeltaX, tPoint.y + nDeltaY);
}

// bRight: the right button; bDown: press (1) or release (0).
// The OS cursor put on a point of the game's screen (nX, nY of nWidth x nHeight), wherever and however large the
// window shows it: the d-pad's steps between cells (0127-controller-cells.patch).
extern "C" void IBLIS_PadCursorTo(int nX, int nY, int nWidth, int nHeight)
{
    HWND hWindow = GetActiveWindow();
    RECT tClient;
    if (!hWindow || nWidth <= 0 || nHeight <= 0 || !GetClientRect(hWindow, &tClient))
        return;
    POINT tPoint;
    tPoint.x = static_cast<LONG>(static_cast<long long>(nX) * (tClient.right - tClient.left) / nWidth);
    tPoint.y = static_cast<LONG>(static_cast<long long>(nY) * (tClient.bottom - tClient.top) / nHeight);
    ClientToScreen(hWindow, &tPoint);
    SetCursorPos(tPoint.x, tPoint.y);
}

extern "C" void IBLIS_PadMouseButton(int bRight, int bDown)
{
    INPUT tInput = {};
    tInput.type = INPUT_MOUSE;
    tInput.mi.dwFlags = bRight ? (bDown ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP) : (bDown ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
    SendInput(1, &tInput, sizeof(tInput));
}

// A key, as the keyboard sends it (a virtual-key code): the game's own key settings apply.
extern "C" void IBLIS_PadKey(int nVirtualKey, int bDown)
{
    INPUT tInput = {};
    tInput.type = INPUT_KEYBOARD;
    tInput.ki.wVk = static_cast<WORD>(nVirtualKey);
    tInput.ki.wScan = static_cast<WORD>(MapVirtualKeyA(static_cast<UINT>(nVirtualKey), MAPVK_VK_TO_VSC));
    tInput.ki.dwFlags = bDown ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &tInput, sizeof(tInput));
}

// The front end's menus by pad (engine/patches/0126-controller-menus.patch calls this from D2Win's message loop, every
// 40 ms): the sticks move the cursor and A clicks, as the panels in the game do; the d-pad sends the arrow keys and
// Start Enter, which the lists and dialogs take; B sends Escape, the screen's back button, except where Escape would
// leave the game (the main menu's is Exit Diablo II), which the menus say through IBLIS_PadSetMenuEscape.
static int gbPadMenuEscape = 1;

extern "C" void IBLIS_PadSetMenuEscape(int bAllowed)
{
    gbPadMenuEscape = bAllowed;
}

extern "C" void IBLIS_PadMenuUpdate()
{
    IblisPad tPad;
    if (!IBLIS_PadEnabled() || !IBLIS_PadPoll(&tPad))
        return;
    const float fSpeed = 14.0f;   // as the panels' cursor (PLAYER_IblisPadCursor)
    const float fX = tPad.fLeftX + tPad.fRightX;
    const float fY = tPad.fLeftY + tPad.fRightY;
    if (fX != 0.0f || fY != 0.0f)
        IBLIS_PadMoveCursor(static_cast<int>(fX * std::fabs(fX) * fSpeed), static_cast<int>(fY * std::fabs(fY) * fSpeed));
    if (tPad.nPressed & IBLIS_PAD_A)
        IBLIS_PadMouseButton(0, 1);
    if (tPad.nReleased & IBLIS_PAD_A)
        IBLIS_PadMouseButton(0, 0);
    static const struct { unsigned int nBit; int nKey; } kKeys[] = {
        { IBLIS_PAD_UP, VK_UP }, { IBLIS_PAD_DOWN, VK_DOWN }, { IBLIS_PAD_LEFT, VK_LEFT }, { IBLIS_PAD_RIGHT, VK_RIGHT },
        { IBLIS_PAD_START, VK_RETURN }, { IBLIS_PAD_B, VK_ESCAPE },
    };
    for (const auto& t : kKeys)
    {
        if (t.nKey == VK_ESCAPE && !gbPadMenuEscape && !(tPad.nReleased & t.nBit))
            continue;
        if (tPad.nPressed & t.nBit)
            IBLIS_PadKey(t.nKey, 1);
        if (tPad.nReleased & t.nBit)
            IBLIS_PadKey(t.nKey, 0);
    }
}
