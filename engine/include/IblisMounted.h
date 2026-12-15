#pragma once
// Iblis Engine: mounted player modes (docs/MOUNTED_MODES.md).
//
// A player on horseback is drawn and timed from the mounted art (one DCC per component layer + a COF per mode)
// already built for all eight classes, under three animation-mode tokens: MN (mounted idle), MW (mounted walk),
// MR (mounted gallop), weapon class HTH. Rather than grow the hard-wired 20-mode set (enum D2C_PlayerModes,
// gaPlayerModesAnimModulators, gadwModeTokens, gaPlrModeTokens, gnModeTokens and their switches), the engine keeps
// dwAnimMode as the ordinary NEUTRAL/WALK/RUN while mounted and remaps only the animation tokens at the points
// where a mode becomes a sprite/COF/AnimData name. Everything here is inert until a unit is actually mounted, so
// with nobody mounted the game behaves exactly as 1.14d and the replays are unchanged (docs/X64_REPLAY.md).
//
// Defined in D2Common (COMPOSIT/Composit.cpp); included through the module include dir
// (-I<tree>/Source/<module>), as the engine's other headers are.

struct D2UnitStrc;

// Mounted animation-mode tokens, packed as gadwModeTokens stores them (little-endian: byte0 byte1 ' ' ' ').
#define IBLIS_MOUNTED_MODE_MN 0x20204E4Du   // "MN  " mounted idle
#define IBLIS_MOUNTED_MODE_MW 0x2020574Du   // "MW  " mounted walk
#define IBLIS_MOUNTED_MODE_MR 0x2020524Du   // "MR  " mounted gallop
#define IBLIS_MOUNTED_WCLASS_HTH 0x20687468u // "hth " weapon class (weapons hidden while riding)
#define IBLIS_MOUNTED_SPEED_PCT 150          // mounted move speed, as a percent of the on-foot speed (+50%)

// The MN/MW/MR token for a movement/idle player mode; 0 for any other mode, meaning "not remapped" so the caller
// keeps the stock token. Mode values are D2C_PlayerModes (Source/Include/D2PlayerModes.h).
inline unsigned int IBLIS_MountedModeToken(int nMode)
{
    switch (nMode)
    {
    case 1:  return IBLIS_MOUNTED_MODE_MN;   // PLRMODE_NEUTRAL
    case 2:  return IBLIS_MOUNTED_MODE_MW;   // PLRMODE_WALK
    case 3:  return IBLIS_MOUNTED_MODE_MR;   // PLRMODE_RUN
    case 5:  return IBLIS_MOUNTED_MODE_MN;   // PLRMODE_TOWNNEUTRAL (a player in town idles in TN, not NU)
    case 6:  return IBLIS_MOUNTED_MODE_MW;   // PLRMODE_TOWNWALK (and walks in TW; there is no running in town)
    default: return 0;
    }
}

// True while this player unit is riding. Keyed by unit type (players only: monsters have their own id space) and
// dwUnitId, so the client's and the server's copy of the player agree. With nobody mounted it is always false and
// every mounted hook is a no-op, so the game behaves exactly as 1.14d.
bool IBLIS_IsPlayerMounted(const D2UnitStrc* pUnit);

// Mount (bMounted != 0) or dismount (0) this player. Defined in D2Common (Composit.cpp).
void IBLIS_SetPlayerMounted(const D2UnitStrc* pUnit, int bMounted);

// Counts mount state changes; *pChangedUnitId receives the id of the player whose state changed last. The client
// compares it with what it last loaded art for (D2Common, Composit.cpp).
unsigned int IBLIS_MountGeneration(unsigned int* pChangedUnitId);

// Client only (D2Client, ENGINE/Gfx.cpp): if this player's mount state changed since its art was loaded, drop the
// cached art so the next draw loads the mounted (or on-foot) set. Called where the client refreshes a unit's art
// for a mode change, and right after the H toggle.
void IBLIS_GfxSyncMount(D2UnitStrc* pUnit);

// Whether the player's class has mounted art: its mounted idle COF (DATA\GLOBAL\CHARS\<token>\COF\<token>MNHTH.COF)
// in one of the profile's mods or the MPQs (Storm's SFileFileExists looks in the mods first). The H key mounts only
// when it does, so without the mounts mod, or for a class it has no rider for, H is 1.14d's Help key (0410).
// Defined in D2Common/COMPOSIT/Composit.cpp.
int IBLIS_HasMountedArt(const D2UnitStrc* pUnit);
