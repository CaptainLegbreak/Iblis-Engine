#pragma once
// Iblis Engine: acts as a registry (docs/ACTS_REGISTRY.md).
//
// The stock game is hard-wired to five acts (NUM_ACTS). This is a runtime act table, seeded to
// exactly the stock five, that the act-count loops read instead of the compile-time constant, so a
// later step can let a mod append an act (Unearthed's Act IV, Uber Iblis Adventure Mode) without
// touching every call site. Default build: gnIblisActCount == NUM_ACTS == 5, so behaviour and the
// replays are unchanged.
//
// Defined in D2Game/GAME/Game.cpp. Included by the game-source files that read the act count,
// through the module include dir (-I<tree>/Source/<module>), as the engine's other headers are.

#define IBLIS_NUM_ACTS_MAX 8   // the stock 5, with room for mod acts; the real ceiling is tuned when the mod hook lands

struct IblisActDef
{
    int nTownLevelId;       // seeded from gnTownLevelIdsByAct via DUNGEON_GetTownLevelIdFromActNo
    int nFirstLevelId;      // wired from the first-level-by-act table in a later step
    int nStartTargetLevel;  // seeded from gnStartingActTargetLevels
    int nEnvironment;       // wired in a later step (today the light/day cycle branches on act number)
    int nGenerator;         // 0 = stock act level-chains; a mod act names its own generator
};

extern int gnIblisActCount;                             // current total acts (stock, later stock + mod); starts at NUM_ACTS
extern IblisActDef gIblisActRegistry[IBLIS_NUM_ACTS_MAX];

void IBLIS_SeedActRegistry();   // fill the stock five entries from the game's own per-act data
