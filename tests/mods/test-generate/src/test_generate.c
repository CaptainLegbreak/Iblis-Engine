/* The generated-level test mod (docs/MODDING.md, "Generated levels"): its level.generate behaviour,
 * test-generate.mirror, makes each place from the Darkening's Anvil of Fury grid, mirrored by the game's seed (and the
 * place's param), and stands the place's one exit on the walkable square nearest a point by the middle. Nothing in it
 * is Diablo I's generator: it checks the engine's side (seeded levels made alike on server and client, exits linking
 * two places), and monsters planned for a place and thinking by a native AI. Needs the Darkening mod's converted
 * files. */
#include "IblisModApi.h"
#include <stdio.h>
#include <string.h>

static const IblisEngine* gpEngine;

static int Mirror(IblisLevelRequest* pRequest)
{
    unsigned int nSize = 0;
    const unsigned char* pData = (const unsigned char*)gpEngine->ReadFile("data\\global\\darkening\\levels\\anvil.d1lvl", &nSize);
    unsigned int aHead[3];
    if (!pData || nSize < 16 || memcmp(pData, "D1LV", 4) != 0)
    {
        gpEngine->Log("the Darkening's anvil.d1lvl isn't there");
        return 0;
    }
    memcpy(aHead, pData + 4, 12);
    const int nWidth = (int)aHead[1], nHeight = (int)aHead[2];
    if (nWidth > IBLIS_LEVEL_MAX || nHeight > IBLIS_LEVEL_MAX || nSize < 16 + 3u * nWidth * nHeight)
        return 0;
    const unsigned short* pPillars = (const unsigned short*)(pData + 16);
    const unsigned char* pSol = pData + 16 + 2 * nWidth * nHeight;
    /* the same game seed always gives the same level; A and B differ */
    unsigned int nMix = pRequest->nGameSeed ^ ((unsigned char)pRequest->szParam[0] * 0x9E3779B9u);
    nMix ^= nMix >> 16;
    nMix *= 0x7FEB352Du;
    nMix ^= nMix >> 15;
    nMix *= 0x846CA68Bu;
    nMix ^= nMix >> 16;
    const int bFlipX = (nMix >> 7) & 1, bFlipY = (nMix >> 11) & 1;
    for (int y = 0; y < nHeight; ++y)
    {
        for (int x = 0; x < nWidth; ++x)
        {
            const int nFrom = (bFlipX ? nWidth - 1 - x : x) + nWidth * (bFlipY ? nHeight - 1 - y : y);
            pRequest->pPillars[x + nWidth * y] = pPillars[nFrom];
            pRequest->pSol[x + nWidth * y] = pSol[nFrom];
        }
    }
    pRequest->nWidth = nWidth;
    pRequest->nHeight = nHeight;
    /* the exit: the walkable square nearest a point a little north-east of the middle, where a player coming in by
     * the way from the Rogue Encampment (the level's middle) finds it */
    const int nAimX = nWidth / 2 + 3, nAimY = nHeight / 2 - 1;
    int nBest = -1, nBestX = 0, nBestY = 0;
    for (int y = 1; y < nHeight - 1; ++y)
    {
        for (int x = 1; x < nWidth - 1; ++x)
        {
            const int i = x + nWidth * y;
            if (pRequest->pPillars[i] == 0xFFFF || (pRequest->pSol[i] & 1))
                continue;
            const int nDistance = (x - nAimX) * (x - nAimX) + (y - nAimY) * (y - nAimY);
            if (nBest < 0 || nDistance < nBest)
            {
                nBest = nDistance;
                nBestX = x;
                nBestY = y;
            }
        }
    }
    if (nBest < 0)
        return 0;
    pRequest->nExits = 1;
    pRequest->aExits[0].nExit = 0;
    pRequest->aExits[0].nX = nBestX;
    pRequest->aExits[0].nY = nBestY;
    char szLine[200];
    snprintf(szLine, sizeof(szLine), "%s for seed %u: mirrored %s%s%s, exit at %d,%d", pRequest->szLevelName, pRequest->nGameSeed,
             bFlipX ? "across" : "", bFlipX && bFlipY ? " and " : (!bFlipX && !bFlipY ? "not at all" : ""), bFlipY ? "down" : "", nBestX, nBestY);
    gpEngine->Log(szLine);
    return 1;
}

/* test-generate.monsters: four of Diablo II's zombies on walkable squares near the first place's middle (the
 * test mod's update patch gives zombie1 the AI below) */
static int Monsters(IblisPopulateRequest *pRequest)
{
    static const int kSquares[4][2] = { { 6, 6 }, { 11, 6 }, { 6, 11 }, { 11, 11 } };
    for (int i = 0; i < 4; ++i)
    {
        pRequest->pSpawns[i].szMonster = "zombie1";
        pRequest->pSpawns[i].nX = kSquares[i][0];
        pRequest->pSpawns[i].nY = kSquares[i][1];
    }
    pRequest->nSpawns = 4;
    return 1;
}

/* IblisTestChase (monai.txt row): attack in reach, walk to a target in sight, else stand; logs its first thinks */
static void Chase(const IblisMonster *pMonster)
{
    int *pThinks = &pMonster->pMemory[0];
    const char *szDid;
    if (pMonster->nTargetId && pMonster->bInMeleeRange)
        szDid = gpEngine->AiAttack(gpEngine->AiRandom(2) ? IBLIS_MODE_ATTACK1 : IBLIS_MODE_ATTACK2) ? "attacks" : "can't attack";
    else if (pMonster->nTargetId)
        szDid = gpEngine->AiApproach(0) ? "walks to its target" : "can't walk to its target";
    else
        szDid = gpEngine->AiIdle(25) ? "stands" : "can't stand";
    if (++*pThinks <= 6)
    {
        char szLine[200];
        snprintf(szLine, sizeof(szLine), "%s %u at %d,%d (%d/%d life), target %u at distance %d: %s", pMonster->szClass, pMonster->nUnitId,
                 pMonster->nX, pMonster->nY, pMonster->nHitPoints, pMonster->nMaxHitPoints, pMonster->nTargetId, pMonster->nTargetDistance, szDid);
        gpEngine->Log(szLine);
    }
}

IBLIS_MOD_EXPORT int IblisModInit(const IblisEngine* pEngine)
{
    gpEngine = pEngine;
    if (pEngine->nSize < (int)sizeof(IblisEngine))   /* ReadFile is newer than the first engine with interface 1 */
        return 0;
    pEngine->Register("level.generate", "test-generate.mirror", (void*)&Mirror);
    pEngine->Register("level.populate", "test-generate.monsters", (void*)&Monsters);
    pEngine->Register("monster.ai", "IblisTestChase", (void*)&Chase);
    return IBLIS_MOD_INTERFACE;
}
