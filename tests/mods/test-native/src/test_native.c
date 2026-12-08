/* The native test mod (docs/MODDING.md, "Native mods"): registers one behaviour, test-native.hello, which the place
 * it adds calls when a player comes in, and writes what it was told to ModLog.txt (-modlog). Built by the engine's
 * CMake as test_native.dll; test-native.quest logs every quest.event (docs/QUESTS.md Q2); built with IBLIS_TEST_WRONG_INTERFACE as test_native_wrong.dll, which answers interface 2,
 * to check the engine refuses it. */
#include "IblisModApi.h"
#include <stdio.h>
#include <stddef.h>

static const IblisEngine* gpEngine;

static void Hello(const IblisPlaceEvent* pEvent)
{
    char szLine[256];
    snprintf(szLine, sizeof(szLine), "hello, %s: you came into %s (level %d) from level %d; the place is level %d by name",
             pEvent->szPlayerName, pEvent->szLevelName, pEvent->nLevelId, pEvent->nPreviousLevelId,
             gpEngine->LevelIdByName(pEvent->szLevelName));
    gpEngine->Log(szLine);
}

/* skill.cast: Teeth (a Necromancer skill no test casts otherwise) runs this instead, to check every Skill command:
 * a missile at the target, the skill's own hit and a fixed one on the target, the freeze state on it, armour on the
 * caster for 250 frames, a draw, a heal; the log line lists what each returned (-testuse 67 at the dummy) */
static int Teeth(const IblisSkillCast* pCast)
{
    char szLine[256];
    const int nMissile = gpEngine->SkillMissile("firebolt", pCast->nX, pCast->nY, pCast->nTargetX, pCast->nTargetY);
    const int nHit = gpEngine->SkillHit(pCast->nTargetType, pCast->nTargetId, 100);
    const int nDamage = gpEngine->SkillDamage(pCast->nTargetType, pCast->nTargetId, 50, "fire");
    const int nFreeze = gpEngine->SkillState(pCast->nTargetType, pCast->nTargetId, "freeze", 50, 0, 0);
    const int nArmour = gpEngine->SkillState(pCast->nCasterType, pCast->nCasterId, "frozenarmor", 250, "armorclass", 100);
    const int nDraw = gpEngine->SkillRandom(10);
    const int nHeal = gpEngine->SkillHeal(pCast->nCasterType, pCast->nCasterId, 1, 1);
    snprintf(szLine, sizeof(szLine), "skill.cast %s (level %d, class %s) at %d,%d: missile %d, hit %d, damage %d, freeze %d, armour %d, draw %d, heal %d",
             pCast->szSkill, pCast->nSkillLevel, pCast->szCasterClass, pCast->nTargetX, pCast->nTargetY, nMissile, nHit,
             nDamage, nFreeze, nArmour, nDraw, nHeal);
    gpEngine->Log(szLine);
    return 1;
}

/* monster.drop: three drops in turn, to check each kind the engine makes (-testdummy with -testdrop 3 in a place whose
 * "drop" names it): 50 gold; a magic Short Sword with the prefix Bronze and the suffix quality; the unique The
 * Butcher's Cleaver on its base. Then nothing (1: the drop is nothing). Names are the Darkening's rows. */
static int Drop(IblisMonsterDrop* pDrop)
{
    static int nDrops;
    char szLine[256];
    switch (nDrops++)
    {
    case 0:
        pDrop->nGold = 50;
        break;
    case 1:
        pDrop->szItem = "d01";
        pDrop->nQuality = IBLIS_QUALITY_MAGIC;
        pDrop->szPrefix = "Bronze";
        pDrop->szSuffix = "quality";
        break;
    case 2:
        pDrop->szItem = "d06";
        pDrop->nQuality = IBLIS_QUALITY_UNIQUE;
        pDrop->szUnique = "The Butcher's Cleaver";
        break;
    }
    snprintf(szLine, sizeof(szLine), "monster.drop %s (level %d, base %d, difficulty %d, unique %d, level id %d, seed %u): drop %d",
             pDrop->szMonster, pDrop->nLevel, pDrop->nBaseLevel, pDrop->nDifficulty, pDrop->bUnique, pDrop->nLevelId, pDrop->nSeed, nDrops);
    gpEngine->Log(szLine);
    return 1;
}

/* quest.event: logs every event it is given, one line each (docs/QUESTS.md Q2: the check logs each kind once) */
static void Quest(const IblisQuestEvent* pEvent)
{
    static const char* const aszKinds[] = { "?", "enter", "kill", "pickup", "drop", "use", "object" };
    char szLine[320];
    snprintf(szLine, sizeof(szLine), "quest.event %s: player %u (%s), difficulty %d, level %d at %d,%d (square %d,%d); from level %d by exit %d; "
             "monster %s unique %d superunique %d; unit %u; item %s; object %s",
             aszKinds[pEvent->nEvent >= 1 && pEvent->nEvent <= 6 ? pEvent->nEvent : 0], pEvent->nPlayerId, pEvent->szPlayerName,
             pEvent->nDifficulty, pEvent->nLevelId, pEvent->nX, pEvent->nY, (pEvent->nX - pEvent->nOriginX) / 2,
             (pEvent->nY - pEvent->nOriginY) / 2, pEvent->nPreviousLevelId, pEvent->nExit, pEvent->szMonster, pEvent->bUnique,
             pEvent->nSuperUnique, pEvent->nUnitId, pEvent->szItem, pEvent->szObject);
    gpEngine->Log(szLine);
    /* Q3's check: the town's way in ("fromOpen": false) opens with the first object a player operates */
    if (pEvent->nEvent == IBLIS_QUEST_OBJECT && gpEngine->nSize >= (int)(offsetof(IblisEngine, WayInSet) + sizeof(gpEngine->WayInSet)))
        gpEngine->WayInSet(gpEngine->LevelIdByName("Iblis Native Town"), 1);
}

IBLIS_MOD_EXPORT int IblisModInit(const IblisEngine* pEngine)
{
    gpEngine = pEngine;
    pEngine->Log("initialised");
    pEngine->Register("place.enter", "test-native.hello", (void*)&Hello);
    pEngine->Register("skill.cast", "teeth", (void*)&Teeth);
    pEngine->Register("monster.drop", "test-native.drop", (void*)&Drop);
    pEngine->Register("quest.event", "test-native.quest", (void*)&Quest);
#ifdef IBLIS_TEST_WRONG_INTERFACE
    return IBLIS_MOD_INTERFACE + 1;
#else
    return IBLIS_MOD_INTERFACE;
#endif
}
