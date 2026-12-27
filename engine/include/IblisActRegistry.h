#pragma once
// Iblis Engine: acts a mod adds (docs/ACTS_REGISTRY.md; the manifest's "acts", engine/patches/0700).
//
// The stock game has five acts. A mod's acts are numbered from 5, in load order, up to D2_ACT_SLOTS (Include/D2GameStrc.h)
// with the stock five. Each is its own act: its own map, units, town and place in the game's record. Its tiles, colours,
// light, weather and chests are those of one of the stock five, its look. Without a mod's act every loop and lookup does
// what it did, as the slots past the fifth stay empty.
//
// Defined in D2Common/DRLG/Drlg.cpp and engine/platform/Mods.cpp. Included by the game-source files that need them.

extern "C" int IBLIS_ActLook(int nAct);             // the stock act (0 to 4) an act looks like; the stock five, themselves
extern "C" int IBLIS_ActLookOfLevel(int nLevelId);  // the same for the act a level is in
extern "C" int IBLIS_ModActOfLevel(int nLevelId);   // the mod's act a level is in, or -1
extern "C" int IBLIS_ModActTown(int nAct);          // the town (levels.txt Id) of a mod's act, or 0
