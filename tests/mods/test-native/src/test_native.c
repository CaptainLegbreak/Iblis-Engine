/* The native test mod (docs/MODDING.md, "Native mods"): registers one behaviour, test-native.hello, which the place
 * it adds calls when a player comes in, and writes what it was told to ModLog.txt (-modlog). Built by the engine's
 * CMake as test_native.dll; built with IBLIS_TEST_WRONG_INTERFACE as test_native_wrong.dll, which answers interface 2,
 * to check the engine refuses it. */
#include "IblisModApi.h"
#include <stdio.h>

static const IblisEngine* gpEngine;

static void Hello(const IblisPlaceEvent* pEvent)
{
    char szLine[256];
    snprintf(szLine, sizeof(szLine), "hello, %s: you came into %s (level %d) from level %d; the place is level %d by name",
             pEvent->szPlayerName, pEvent->szLevelName, pEvent->nLevelId, pEvent->nPreviousLevelId,
             gpEngine->LevelIdByName(pEvent->szLevelName));
    gpEngine->Log(szLine);
}

IBLIS_MOD_EXPORT int IblisModInit(const IblisEngine* pEngine)
{
    gpEngine = pEngine;
    pEngine->Log("initialised");
    pEngine->Register("place.enter", "test-native.hello", (void*)&Hello);
#ifdef IBLIS_TEST_WRONG_INTERFACE
    return IBLIS_MOD_INTERFACE + 1;
#else
    return IBLIS_MOD_INTERFACE;
#endif
}
