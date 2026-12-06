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

/* "level.generate": the layout of a Diablo I place (manifest "places", "d1": { "generate": the behaviour's name,
 * "param": any text for it }), made when the place is first needed in a game, on the server and on each client
 * alike, so it must depend only on what the request gives it. The engine fills the request's first part and the
 * buffers; the behaviour writes the size, every square's pillar and SOL, and where the place's exits stand. 1 when it
 * made the level; 0 stops the game naming the mod. */
typedef struct IblisLevelExit
{
    int nExit;                  /* which of the place's "exits" (0 the first) */
    int nX, nY;                 /* the square it stands on (from the level's top corner) */
} IblisLevelExit;

#define IBLIS_LEVEL_MAX 256     /* squares across and down */
#define IBLIS_LEVEL_EXITS 16

typedef struct IblisLevelRequest
{
    int nSize;                  /* sizeof(IblisLevelRequest) as the engine has it */
    int nLevelId;
    const char* szLevelName;
    const char* szParam;        /* the place's "param", or "" */
    unsigned int nGameSeed;     /* the game's seed: every level of a game is made from it */
    /* written by the behaviour */
    int nWidth, nHeight;        /* squares, at most IBLIS_LEVEL_MAX */
    unsigned short* pPillars;   /* nWidth * nHeight, rows top first: the pillar (a frame of the place's cel files), 0xFFFF none */
    unsigned char* pSol;        /* the same squares' SOL: 1 blocks walking, 2 sight, 4 missiles */
    int nExits;                 /* at most IBLIS_LEVEL_EXITS */
    IblisLevelExit aExits[IBLIS_LEVEL_EXITS];
} IblisLevelRequest;
typedef int (*IblisLevelGenerateFn)(IblisLevelRequest* pRequest);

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
    /* A file from the profile's mods (the last mod in the load order that has it wins), its size in *pnSize; null
     * when no mod has it. The bytes stay while the game runs. */
    const void* (*ReadFile)(const char* szPath, unsigned int* pnSize);
} IblisEngine;

typedef int (*IblisModInitFn)(const IblisEngine* pEngine);

#ifdef __cplusplus
}
#endif

#endif
