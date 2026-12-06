/* Iblis Engine: the native mod interface (docs/ARCHITECTURE.md section 4; docs/MODDING.md, "Native mods").
 *
 * A native mod is a DLL in the mod's folder, named by its manifest:
 *     "native": { "library": "native\\mymod.dll", "interface": 1 }
 * The engine loads it after the profile's mods are read, in load order, and calls its one export:
 *     IBLIS_MOD_EXPORT int IblisModInit(const IblisEngine* pEngine);
 * which registers the mod's behaviours by name and returns IBLIS_MOD_INTERFACE as the mod was built with it. *pEngine
 * stays valid while the game runs, so the mod may keep the pointer. A
 * library that is missing, has no IblisModInit, or was built for another interface stops the game with a message
 * naming the mod.
 *
 * Mods reach the engine only through these functions and plain structs, never through the game's own structures:
 * those are still being named and reshaped, and a mod built against them would break with every change. A struct's
 * first field is its size, so the engine can add fields at the end without breaking a mod built against an older
 * header; a field the engine removes or changes means a new interface number.
 *
 * The header is plain C so a mod can be written in C, C++ or anything that can export a C function. */
#ifndef IBLIS_MOD_API_H
#define IBLIS_MOD_API_H

#define IBLIS_MOD_INTERFACE 1

#if defined(_WIN32)
#define IBLIS_MOD_EXPORT __declspec(dllexport)
#else
#define IBLIS_MOD_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* "place.enter": a player has come into a place a mod adds (manifest "places", "onEnter": the behaviour's name).
 * Called on the server, once per arrival. */
typedef struct IblisPlaceEvent
{
    int nSize;                  /* sizeof(IblisPlaceEvent) as the engine has it */
    int nLevelId;               /* the place's level */
    int nPreviousLevelId;       /* where the player came from (0 when he starts there) */
    unsigned int nPlayerId;     /* the player's unit id */
    const char* szPlayerName;
    const char* szLevelName;    /* the place's levels.txt Name */
} IblisPlaceEvent;
typedef void (*IblisPlaceEnterFn)(const IblisPlaceEvent* pEvent);

typedef struct IblisEngine
{
    int nSize;                  /* sizeof(IblisEngine) as the engine has it */
    int nInterface;             /* IBLIS_MOD_INTERFACE as the engine has it */
    const char* szEngineVersion;
    const char* szModId;        /* the mod being initialised */

    /* A line in ModLog.txt (with -modlog), under the mod's id. */
    void (*Log)(const char* szLine);
    /* A behaviour, by kind ("place.enter") and name ("<mod id>.<name>" by convention). 1, or 0 when another mod has
     * the name (the report lists both) or the kind is unknown. */
    int (*Register)(const char* szKind, const char* szName, void* pfnBehaviour);
    /* A level's id by its levels.txt Name, or -1 (the tables load after the mods: call it from a behaviour). */
    int (*LevelIdByName)(const char* szName);
} IblisEngine;

typedef int (*IblisModInitFn)(const IblisEngine* pEngine);

#ifdef __cplusplus
}
#endif

#endif
