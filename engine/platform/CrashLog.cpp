// Iblis Engine: a crash log of its own (docs/ENGINE_CRASHLOG.md). Fog's crash handler writes BlizzardError reports,
// but some ends never reach it: a fault Windows swallows, a fast-fail, a quiet exit() or ExitProcess on an error
// path. This file sees those too and appends what it saw to IblisCrash.txt beside the exe: the exception code, where
// it happened (module+offset) and the call stack, or the stack of whoever called exit/ExitProcess/TerminateProcess.
// It also notes a hang: a window of the game's that stops answering for 10 seconds gets every thread's stack written,
// and how long it took once it answers again.
// It changes nothing the game does: it only watches and writes. It starts itself (a static object), before main.
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>

namespace
{
char gszLogPath[MAX_PATH];
volatile LONG gnEvents;
const LONG kMaxEvents = 16;

void LogLine(const char* szText)
{
    HANDLE hFile = CreateFileA(gszLogPath, FILE_APPEND_DATA, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (hFile == INVALID_HANDLE_VALUE)
        return;
    DWORD dwWritten;
    WriteFile(hFile, szText, (DWORD)strlen(szText), &dwWritten, 0);
    CloseHandle(hFile);
}

void LogAddress(const char* szLabel, DWORD64 nAddress)
{
    char szModule[MAX_PATH] = "?";
    HMODULE hModule = 0;
    DWORD64 nOffset = nAddress;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)nAddress, &hModule) && hModule)
    {
        char szPath[MAX_PATH];
        if (GetModuleFileNameA(hModule, szPath, MAX_PATH))
        {
            const char* szName = strrchr(szPath, '\\');
            strncpy_s(szModule, szName ? szName + 1 : szPath, _TRUNCATE);
        }
        nOffset = nAddress - (DWORD64)hModule;
    }
    char szLine[MAX_PATH + 96];
    sprintf_s(szLine, "  %s %s+0x%llX\r\n", szLabel, szModule, (unsigned long long)nOffset);
    LogLine(szLine);
}

void LogHeader(const char* szWhat)
{
    SYSTEMTIME tTime;
    GetLocalTime(&tTime);
    char szLine[256];
    sprintf_s(szLine, "\r\n%04d-%02d-%02d %02d:%02d:%02d.%03d  %s  (thread %lu)\r\n", tTime.wYear, tTime.wMonth, tTime.wDay,
              tTime.wHour, tTime.wMinute, tTime.wSecond, tTime.wMilliseconds, szWhat, GetCurrentThreadId());
    LogLine(szLine);
}

// The caller's own stack, for exit paths.
void LogCallerStack()
{
    void* apFrames[48];
    const USHORT nFrames = RtlCaptureStackBackTrace(1, 48, apFrames, 0);
    for (USHORT i = 0; i < nFrames; ++i)
        LogAddress("at", (DWORD64)apFrames[i]);
}

// A thread's stack, unwound from its context: up to nMax return addresses into aOut, the first where it is. The
// addresses are only collected here (a hang's threads are suspended meanwhile) and written afterwards.
int WalkStack(const CONTEXT* pContext, DWORD64* aOut, int nMax)
{
    CONTEXT tContext = *pContext;
    int nOut = 0;
    if (!tContext.Rip && nMax > 0)
    {
        // a call through a null pointer: the caller's return address is on top of the stack
        aOut[nOut++] = 0;
        tContext.Rip = *(DWORD64*)tContext.Rsp;
        tContext.Rsp += 8;
    }
    while (nOut < nMax && tContext.Rip)
    {
        aOut[nOut++] = tContext.Rip;
        DWORD64 nImageBase;
        PRUNTIME_FUNCTION pFunction = RtlLookupFunctionEntry(tContext.Rip, &nImageBase, 0);
        if (!pFunction)
        {
            // A leaf function: the return address is on top of the stack.
            tContext.Rip = *(DWORD64*)tContext.Rsp;
            tContext.Rsp += 8;
            continue;
        }
        void* pHandlerData;
        DWORD64 nEstablisher;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, nImageBase, tContext.Rip, pFunction, &tContext, &pHandlerData, &nEstablisher, 0);
    }
    return nOut;
}

void LogFrames(const DWORD64* aFrames, int nFrames)
{
    for (int i = 0; i < nFrames; ++i)
        LogAddress(i ? "at" : "in", aFrames[i]);
}

// A faulting thread's stack.
void LogContextStack(const CONTEXT* pContext)
{
    DWORD64 aFrames[48];
    LogFrames(aFrames, WalkStack(pContext, aFrames, 48));
}

bool Claim()
{
    return InterlockedIncrement(&gnEvents) <= kMaxEvents;
}

LONG CALLBACK OnException(PEXCEPTION_POINTERS pInfo)
{
    const DWORD dwCode = pInfo->ExceptionRecord->ExceptionCode;
    // Errors only (0xC...), and not the debugger and C++ notifications the game's normal running raises.
    if ((dwCode & 0xF0000000) != 0xC0000000 || dwCode == 0xE06D7363)
        return EXCEPTION_CONTINUE_SEARCH;
    if (!Claim())
        return EXCEPTION_CONTINUE_SEARCH;
    char szWhat[128];
    if (dwCode == EXCEPTION_ACCESS_VIOLATION && pInfo->ExceptionRecord->NumberParameters >= 2)
        sprintf_s(szWhat, "exception 0x%08lX (%s 0x%llX)", dwCode,
                  pInfo->ExceptionRecord->ExceptionInformation[0] == 1 ? "writing" :
                  pInfo->ExceptionRecord->ExceptionInformation[0] == 8 ? "executing" : "reading",
                  (unsigned long long)pInfo->ExceptionRecord->ExceptionInformation[1]);
    else
        sprintf_s(szWhat, "exception 0x%08lX", dwCode);
    LogHeader(szWhat);
    LogContextStack(pInfo->ContextRecord);
    return EXCEPTION_CONTINUE_SEARCH;   // the game's own handlers still run as before
}

void LogExit(const char* szWhat)
{
    if (!Claim())
        return;
    LogHeader(szWhat);
    LogCallerStack();
}

typedef VOID(WINAPI* EXITPROCESS)(UINT);
typedef BOOL(WINAPI* TERMINATEPROCESS)(HANDLE, UINT);
EXITPROCESS gpfnExitProcess;
TERMINATEPROCESS gpfnTerminateProcess;

VOID WINAPI LoggedExitProcess(UINT nCode)
{
    char szWhat[64];
    sprintf_s(szWhat, "ExitProcess(%u)", nCode);
    LogExit(szWhat);
    gpfnExitProcess(nCode);
}

BOOL WINAPI LoggedTerminateProcess(HANDLE hProcess, UINT nCode)
{
    if (hProcess == GetCurrentProcess() || GetProcessId(hProcess) == GetCurrentProcessId())
    {
        char szWhat[64];
        sprintf_s(szWhat, "TerminateProcess(self, %u)", nCode);
        LogExit(szWhat);
    }
    return gpfnTerminateProcess(hProcess, nCode);
}

// Points the exe's own imports of ExitProcess and TerminateProcess at the logging versions above.
void HookImports()
{
    BYTE* pBase = (BYTE*)GetModuleHandleA(0);
    IMAGE_NT_HEADERS* pNt = (IMAGE_NT_HEADERS*)(pBase + ((IMAGE_DOS_HEADER*)pBase)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& tDir = pNt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!tDir.VirtualAddress)
        return;
    for (IMAGE_IMPORT_DESCRIPTOR* pImport = (IMAGE_IMPORT_DESCRIPTOR*)(pBase + tDir.VirtualAddress); pImport->Name; ++pImport)
    {
        if (_stricmp((const char*)(pBase + pImport->Name), "KERNEL32.dll") || !pImport->OriginalFirstThunk)
            continue;
        IMAGE_THUNK_DATA* pName = (IMAGE_THUNK_DATA*)(pBase + pImport->OriginalFirstThunk);
        IMAGE_THUNK_DATA* pSlot = (IMAGE_THUNK_DATA*)(pBase + pImport->FirstThunk);
        for (; pName->u1.AddressOfData; ++pName, ++pSlot)
        {
            if (IMAGE_SNAP_BY_ORDINAL(pName->u1.Ordinal))
                continue;
            const char* szName = (const char*)((IMAGE_IMPORT_BY_NAME*)(pBase + pName->u1.AddressOfData))->Name;
            ULONGLONG nNew = 0;
            if (!strcmp(szName, "ExitProcess"))
            {
                gpfnExitProcess = (EXITPROCESS)pSlot->u1.Function;
                nNew = (ULONGLONG)&LoggedExitProcess;
            }
            else if (!strcmp(szName, "TerminateProcess"))
            {
                gpfnTerminateProcess = (TERMINATEPROCESS)pSlot->u1.Function;
                nNew = (ULONGLONG)&LoggedTerminateProcess;
            }
            if (nNew)
            {
                DWORD dwOld;
                VirtualProtect(&pSlot->u1.Function, sizeof(ULONGLONG), PAGE_READWRITE, &dwOld);
                pSlot->u1.Function = nNew;
                VirtualProtect(&pSlot->u1.Function, sizeof(ULONGLONG), dwOld, &dwOld);
            }
        }
    }
}

void OnAtExit()
{
    LogExit("exit()");
}

void OnAbort(int)
{
    LogExit("abort()");
}

void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
{
    LogExit("CRT invalid parameter");
}

void OnPureCall()
{
    LogExit("pure virtual call");
}

// ---- Hangs ----
// A thread watches the game's windows: one Windows calls hung (IsHungAppWindow: no messages taken for 5 seconds) for
// 10 seconds running gets one entry with every other thread's stack; each thread is suspended only while its stack is
// read. When the window answers again, how long it was out is written. At most 4 hangs a run.
DWORD gdwMainThread;
const DWORD kHangMs = 10000;

BOOL CALLBACK FindHungWindow(HWND hWnd, LPARAM lParam)
{
    DWORD dwProcess = 0;
    GetWindowThreadProcessId(hWnd, &dwProcess);
    if (dwProcess == GetCurrentProcessId() && IsWindowVisible(hWnd) && IsHungAppWindow(hWnd))
    {
        *(HWND*)lParam = hWnd;
        return FALSE;
    }
    return TRUE;
}

void LogAllThreads()
{
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnap == INVALID_HANDLE_VALUE)
        return;
    THREADENTRY32 tEntry;
    tEntry.dwSize = sizeof(tEntry);
    for (BOOL bMore = Thread32First(hSnap, &tEntry); bMore; bMore = Thread32Next(hSnap, &tEntry))
    {
        if (tEntry.th32OwnerProcessID != GetCurrentProcessId() || tEntry.th32ThreadID == GetCurrentThreadId())
            continue;
        HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tEntry.th32ThreadID);
        if (!hThread)
            continue;
        DWORD64 aFrames[32];
        int nFrames = 0;
        if (SuspendThread(hThread) != (DWORD)-1)
        {
            CONTEXT tContext = {};
            tContext.ContextFlags = CONTEXT_FULL;
            if (GetThreadContext(hThread, &tContext))
                nFrames = WalkStack(&tContext, aFrames, 32);
            ResumeThread(hThread);
        }
        CloseHandle(hThread);
        char szLine[96];
        sprintf_s(szLine, "  thread %lu%s:\r\n", tEntry.th32ThreadID, tEntry.th32ThreadID == gdwMainThread ? " (main)" : "");
        LogLine(szLine);
        LogFrames(aFrames, nFrames);
    }
    CloseHandle(hSnap);
}

DWORD WINAPI WatchHangs(void*)
{
    int nHangs = 0;
    DWORD dwHungSince = 0;
    bool bLogged = false;
    for (;;)
    {
        Sleep(1000);
        HWND hHung = 0;
        EnumWindows(FindHungWindow, (LPARAM)&hHung);
        const DWORD dwNow = GetTickCount();
        if (!hHung)
        {
            if (bLogged)
            {
                char szWhat[96];
                sprintf_s(szWhat, "answering again after %lu s", (dwNow - dwHungSince) / 1000);
                LogHeader(szWhat);
            }
            dwHungSince = 0;
            bLogged = false;
            continue;
        }
        if (!dwHungSince)
            dwHungSince = dwNow - 5000;   // Windows calls a window hung after 5 seconds without messages
        if (bLogged || nHangs >= 4 || dwNow - dwHungSince < kHangMs)
            continue;
        ++nHangs;
        bLogged = true;
        char szWhat[96];
        sprintf_s(szWhat, "not answering for %lu s; every thread's stack follows", (dwNow - dwHungSince) / 1000);
        LogHeader(szWhat);
        LogAllThreads();
    }
}

struct Install
{
    Install()
    {
        GetModuleFileNameA(0, gszLogPath, MAX_PATH);
        char* szSlash = strrchr(gszLogPath, '\\');
        strcpy_s(szSlash ? szSlash + 1 : gszLogPath, MAX_PATH - (szSlash ? szSlash + 1 - gszLogPath : 0), "IblisCrash.txt");
        AddVectoredExceptionHandler(1, OnException);
        HookImports();
        atexit(OnAtExit);
        signal(SIGABRT, OnAbort);
        _set_invalid_parameter_handler(OnInvalidParameter);
        _set_purecall_handler(OnPureCall);
        gdwMainThread = GetCurrentThreadId();
        if (HANDLE hWatch = CreateThread(0, 64 * 1024, WatchHangs, 0, 0, 0))
            CloseHandle(hWatch);
        char szLine[MAX_PATH + 64];
        sprintf_s(szLine, "\r\n---- started, Game base %p\r\n", (void*)GetModuleHandleA(0));
        LogLine(szLine);
    }
} gInstall;
}
