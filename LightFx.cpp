//  LightFx.cpp -- DYNENV (Plan 3): richer lighting, not in the original game. See LightFx.h.
#include "DLLmain.h"
#include "D2Client.h"
#include "Game.h"
#include "dLightMap.h"
#include "Missile.h"
#include "EnvTxt.h"
#include "LightFx.h"

#include <cmath>

#include "EnvDefaults.inc"

namespace
{

constexpr int32_t LIGHTFX_MAX_ANIMATED = 512;
constexpr int32_t LIGHTFX_LIGHT_TYPE_STATIC = 2;
constexpr float LIGHTFX_NIGHT_STEP = 1.0f / 100.0f;     //  about four seconds from day to night at 25 frames a second

struct D2LightSourceStrc
{
    int32_t nUnitType;
    int32_t nClassId;
    int32_t nRadius;            //  -1: keep
    int32_t nRed;               //  -1: keep (each)
    int32_t nGreen;
    int32_t nBlue;
    int32_t nIntensity;         //  -1: keep
    int32_t nFlicker;           //  percent
    int32_t nFlickerRate;       //  frames
    int32_t nPulse;             //  percent
    int32_t nPulsePeriod;       //  frames
    int32_t nRadiusPulse;       //  subtiles
};

struct D2LightAnimStrc
{
    D2ClientLightStrc *pLight;
    const D2LightSourceStrc *pSource;
    int32_t nBaseIntensity;
    int32_t nBaseRadius;        //  subtiles
    int32_t nPhase;
    int32_t nFlickerLeft;
    int32_t nFlickerLoss;
};

struct D2NightScaleStrc
{
    int32_t nLevelId;           //  -1: an act row or the default row
    int32_t nAct;               //  0-based; -1: the default row
    int32_t nScale;             //  percent
};

BOOL gbLightFxLoaded;
D2LightSourceStrc *gpLightSources;
int32_t gnLightSources;

D2LightAnimStrc gLightAnims[LIGHTFX_MAX_ANIMATED];
int32_t gnLightAnims;

D2NightScaleStrc *gpNightScales;
int32_t gnNightScales;
float gflNight;                 //  0 day .. 1 night, eased
float gflNightScale = 1.0f;

uint32_t gnLightFxRand = 0x2545F491u;

uint32_t LIGHTFX_Rand(uint32_t nMax)
{
    gnLightFxRand = gnLightFxRand * 1664525u + 1013904223u;
    return nMax ? (gnLightFxRand >> 8) % nMax : 0;
}

int32_t LIGHTFX_ParseType(const char *szType)
{
    if (!_stricmp(szType, "missile"))
        return UNIT_MISSILE;
    if (!_stricmp(szType, "object"))
        return UNIT_OBJECT;
    if (!_stricmp(szType, "monster"))
        return UNIT_MONSTER;
    return -1;
}

D2EnvTxtTableStrc *LIGHTFX_LoadTable(const char *szPath, const char *szDefault)
{
    D2EnvTxtTableStrc *pTable = ENVTXT_Load(szPath);
    return pTable ? pTable : ENVTXT_LoadFromMemory(szDefault);
}

void LIGHTFX_ReadLightSources(D2EnvTxtTableStrc *pTable)
{
    gpLightSources = (D2LightSourceStrc *)FOG_Alloc(sizeof(D2LightSourceStrc) * (pTable->nRows + 1), __FILE__, __LINE__, 0);
    gnLightSources = 0;

    for (int32_t nRow = 0; nRow < pTable->nRows; ++nRow)
    {
        D2LightSourceStrc *pSource = &gpLightSources[gnLightSources];
        pSource->nUnitType = LIGHTFX_ParseType(ENVTXT_GetStringByName(pTable, nRow, "Type"));
        pSource->nClassId = ENVTXT_GetIntByName(pTable, nRow, "Id", -1);
        if (pSource->nUnitType < 0 || pSource->nClassId < 0)
            continue;

        pSource->nRadius = ENVTXT_GetIntByName(pTable, nRow, "Radius", -1);
        pSource->nRed = ENVTXT_GetIntByName(pTable, nRow, "Red", -1);
        pSource->nGreen = ENVTXT_GetIntByName(pTable, nRow, "Green", -1);
        pSource->nBlue = ENVTXT_GetIntByName(pTable, nRow, "Blue", -1);
        pSource->nIntensity = ENVTXT_GetIntByName(pTable, nRow, "Intensity", -1);
        pSource->nFlicker = ENVTXT_GetIntByName(pTable, nRow, "Flicker", 0);
        pSource->nFlickerRate = ENVTXT_GetIntByName(pTable, nRow, "FlickerRate", 3);
        pSource->nPulse = ENVTXT_GetIntByName(pTable, nRow, "Pulse", 0);
        pSource->nPulsePeriod = ENVTXT_GetIntByName(pTable, nRow, "PulsePeriod", 25);
        pSource->nRadiusPulse = ENVTXT_GetIntByName(pTable, nRow, "RadiusPulse", 0);
        if (pSource->nFlickerRate < 1)
            pSource->nFlickerRate = 1;
        if (pSource->nPulsePeriod < 2)
            pSource->nPulsePeriod = 2;
        ++gnLightSources;
    }
}

void LIGHTFX_ReadNightScales(D2EnvTxtTableStrc *pTable)
{
    gpNightScales = (D2NightScaleStrc *)FOG_Alloc(sizeof(D2NightScaleStrc) * (pTable->nRows + 1), __FILE__, __LINE__, 0);
    gnNightScales = 0;

    for (int32_t nRow = 0; nRow < pTable->nRows; ++nRow)
    {
        const int32_t nScale = ENVTXT_GetIntByName(pTable, nRow, "NightScale", -1);
        if (nScale < 0)
            continue;

        D2NightScaleStrc *pScale = &gpNightScales[gnNightScales++];
        pScale->nLevelId = ENVTXT_GetIntByName(pTable, nRow, "Level", -1);
        pScale->nAct = ENVTXT_GetIntByName(pTable, nRow, "Act", 0) - 1;
        pScale->nScale = nScale > 100 ? 100 : nScale;
    }
}

const D2LightSourceStrc *LIGHTFX_FindSource(int32_t nUnitType, int32_t nClassId)
{
    for (int32_t i = 0; i < gnLightSources; ++i)
    {
        if (gpLightSources[i].nUnitType == nUnitType && gpLightSources[i].nClassId == nClassId)
            return &gpLightSources[i];
    }
    return nullptr;
}

//  The level's NightScale row, else its act's, else the default row; 100 when none applies.
int32_t LIGHTFX_GetLevelNightScale(int32_t nLevelId)
{
    const int32_t nAct = nLevelId > 0 ? (int32_t)D2COMMON_DRLG_GetActNoFromLevelId((D2C_Levels)nLevelId) : -1;
    int32_t nActScale = -1;
    int32_t nDefaultScale = -1;

    for (int32_t i = 0; i < gnNightScales; ++i)
    {
        const D2NightScaleStrc *pScale = &gpNightScales[i];
        if (pScale->nLevelId > 0)
        {
            if (pScale->nLevelId == nLevelId)
                return pScale->nScale;
        }
        else if (pScale->nAct >= 0)
        {
            if (pScale->nAct == nAct)
                nActScale = pScale->nScale;
        }
        else
        {
            nDefaultScale = pScale->nScale;
        }
    }

    if (nActScale >= 0)
        return nActScale;
    return nDefaultScale >= 0 ? nDefaultScale : 100;
}

void LIGHTFX_Animate(D2LightAnimStrc *pAnim)
{
    const D2LightSourceStrc *pSource = pAnim->pSource;
    D2ClientLightStrc *pLight = pAnim->pLight;
    float fFactor = 1.0f;
    float fSine = 0.0f;

    if (pSource->nFlicker > 0)
    {
        if (--pAnim->nFlickerLeft <= 0)
        {
            pAnim->nFlickerLeft = pSource->nFlickerRate;
            pAnim->nFlickerLoss = (int32_t)LIGHTFX_Rand((uint32_t)pSource->nFlicker + 1);
        }
        fFactor -= (float)pAnim->nFlickerLoss / 100.0f;
    }

    if (pSource->nPulse > 0 || pSource->nRadiusPulse > 0)
    {
        pAnim->nPhase = (pAnim->nPhase + 1) % pSource->nPulsePeriod;
        fSine = sinf(6.2831853f * (float)pAnim->nPhase / (float)pSource->nPulsePeriod);
        fFactor -= (float)pSource->nPulse / 100.0f * (0.5f - 0.5f * fSine);
    }

    int32_t nIntensity = (int32_t)((float)pAnim->nBaseIntensity * fFactor + 0.5f);
    pLight->nIntensity = (uint8_t)(nIntensity < 0 ? 0 : nIntensity > 255 ? 255 : nIntensity);

    //  A static light's map is baked for its radius, so only the others swing their radius.
    if (pSource->nRadiusPulse > 0 && pLight->nType != LIGHTFX_LIGHT_TYPE_STATIC)
    {
        const int32_t nRadius = pAnim->nBaseRadius + (int32_t)floorf((float)pSource->nRadiusPulse * fSine + 0.5f);
        DLIGHTMAP_SetTargetRadius(pLight, nRadius < 1 ? 1 : nRadius);
    }
}

}

void LIGHTFX_Load()
{
    D2EnvTxtTableStrc *pTable;

    if (gbLightFxLoaded)
        return;

    pTable = LIGHTFX_LoadTable("DATA\\GLOBAL\\EXCEL\\LightSources.txt", gszEnvDefaultLightSourcesTxt);
    if (pTable)
    {
        LIGHTFX_ReadLightSources(pTable);
        ENVTXT_Free(pTable);
    }

    pTable = LIGHTFX_LoadTable("DATA\\GLOBAL\\EXCEL\\EnvLevelLight.txt", gszEnvDefaultEnvLevelLightTxt);
    if (pTable)
    {
        LIGHTFX_ReadNightScales(pTable);
        ENVTXT_Free(pTable);
    }

    gnLightAnims = 0;
    gflNight = 0.0f;
    gflNightScale = 1.0f;
    gbLightFxLoaded = 1;
}

void LIGHTFX_OverrideLight(int32_t nUnitType, int32_t nClassId, int32_t *pnRadius, uint8_t *pnIntensity, uint8_t *pnRed, uint8_t *pnGreen, uint8_t *pnBlue)
{
    const D2LightSourceStrc *pSource = LIGHTFX_FindSource(nUnitType, nClassId);
    if (!pSource)
        return;

    if (pSource->nRadius >= 0 && pnRadius)
        *pnRadius = pSource->nRadius > 18 ? 18 : pSource->nRadius;
    if (pSource->nIntensity >= 0 && pnIntensity)
        *pnIntensity = (uint8_t)(pSource->nIntensity > 255 ? 255 : pSource->nIntensity);
    if (pSource->nRed >= 0)
        *pnRed = (uint8_t)pSource->nRed;
    if (pSource->nGreen >= 0)
        *pnGreen = (uint8_t)pSource->nGreen;
    if (pSource->nBlue >= 0)
        *pnBlue = (uint8_t)pSource->nBlue;
}

void LIGHTFX_AttachLight(D2ClientLightStrc *pLight, int32_t nUnitType, int32_t nClassId)
{
    const D2LightSourceStrc *pSource;

    if (!pLight)
        return;

    pSource = LIGHTFX_FindSource(nUnitType, nClassId);
    if (!pSource || (pSource->nFlicker <= 0 && pSource->nPulse <= 0 && pSource->nRadiusPulse <= 0))
        return;

    //  Already animated (a light handed back to its owner): keep the first entry.
    for (int32_t i = 0; i < gnLightAnims; ++i)
    {
        if (gLightAnims[i].pLight == pLight)
            return;
    }
    if (gnLightAnims >= LIGHTFX_MAX_ANIMATED)
        return;

    D2LightAnimStrc *pAnim = &gLightAnims[gnLightAnims++];
    pAnim->pLight = pLight;
    pAnim->pSource = pSource;
    pAnim->nBaseIntensity = pLight->nIntensity;
    pAnim->nBaseRadius = pLight->nTargetRadius >> 3;
    pAnim->nPhase = (int32_t)LIGHTFX_Rand((uint32_t)pSource->nPulsePeriod);
    pAnim->nFlickerLeft = 0;
    pAnim->nFlickerLoss = 0;
}

D2ClientLightStrc *LIGHTFX_AddLight(D2UnitStrc *pUnit, int32_t nType, int32_t nRadiusSubtiles, uint8_t nIntensity, uint8_t nRed, uint8_t nGreen, uint8_t nBlue, int32_t nUnitType, int32_t nClassId)
{
    D2ClientLightStrc *pLight;

    LIGHTFX_OverrideLight(nUnitType, nClassId, &nRadiusSubtiles, &nIntensity, &nRed, &nGreen, &nBlue);
    pLight = DLIGHTMAP_AddLight(pUnit, nType, nRadiusSubtiles, nIntensity, nRed, nGreen, nBlue);
    LIGHTFX_AttachLight(pLight, nUnitType, nClassId);
    return pLight;
}

void LIGHTFX_DetachLight(D2ClientLightStrc *pLight)
{
    if (!pLight)
    {
        gnLightAnims = 0;
        return;
    }

    for (int32_t i = 0; i < gnLightAnims; ++i)
    {
        if (gLightAnims[i].pLight == pLight)
        {
            gLightAnims[i] = gLightAnims[--gnLightAnims];
            return;
        }
    }
}

void LIGHTFX_AddFlash(int32_t nSubtileX, int32_t nSubtileY, int32_t nRadius, uint8_t nIntensity, uint8_t nRed, uint8_t nGreen, uint8_t nBlue)
{
    D2UnitStrc *pPlayer;
    D2ClientLightStrc *pLight;

    //  DLIGHTMAP_AddLight needs a unit for the position it starts with; the light is then cut loose from it.
    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer || !gnLightQuality)
        return;

    pLight = DLIGHTMAP_AddLight(pPlayer, 1, nRadius, nIntensity, nRed, nGreen, nBlue);
    if (!pLight)
        return;

    pLight->dwUnitType = UNIT_TYPES_COUNT;      //  DLIGHTMAP_Update no longer moves it with a unit
    pLight->dwUnitId = (uint32_t)-1;
    pLight->nSubtileX = 8 * nSubtileX + 4;
    pLight->nSubtileY = 8 * nSubtileY + 4;
    pLight->bOrphaned = 1;                      //  removed once its radius reaches 0
    pLight->nTargetRadius = 0;
}

void LIGHTFX_FlashAroundPlayer()
{
    D2UnitStrc *pPlayer = CUNIT_GetPlayer();
    if (pPlayer)
        LIGHTFX_AddFlash(UNITS_GetXPosition(pPlayer), UNITS_GetYPosition(pPlayer), 18, 200, 215, 225, 255);
}

void LIGHTFX_UpdateFrame()
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    D2LevelsTxt *pLevelsTxt;
    int32_t nLevelId;
    float fTarget;

    for (int32_t i = 0; i < gnLightAnims; ++i)
        LIGHTFX_Animate(&gLightAnims[i]);

    //  The night: 1 at night, a half at dusk and dawn, 0 by day or indoors.
    fTarget = 0.0f;
    nLevelId = 0;
    pPlayer = CUNIT_GetPlayer();
    pRoom = pPlayer ? D2COMMON_UNITS_GetRoom(pPlayer) : nullptr;
    if (pRoom && gpAct)
    {
        nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);
        pLevelsTxt = D2COMMON_DATATBLS_GetLevelsTxtRecord(nLevelId);
        if (pLevelsTxt && !pLevelsTxt->nIsInside)
        {
            switch (D2COMMON_ENVIRONMENT_GetPeriodOfDayFromAct(gpAct, nullptr))
            {
            case 2:
                fTarget = 1.0f;
                break;
            case 1:
            case 3:
                fTarget = 0.5f;
                break;
            default:
                break;
            }
        }
    }

    if (gflNight < fTarget)
        gflNight = (gflNight + LIGHTFX_NIGHT_STEP > fTarget) ? fTarget : gflNight + LIGHTFX_NIGHT_STEP;
    else
        gflNight = (gflNight - LIGHTFX_NIGHT_STEP < fTarget) ? fTarget : gflNight - LIGHTFX_NIGHT_STEP;

    gflNightScale = 1.0f - gflNight * (1.0f - (float)LIGHTFX_GetLevelNightScale(nLevelId) / 100.0f);
}

float LIGHTFX_GetNightScale()
{
    return gflNightScale;
}

void LIGHTFX_SmoothGrid()
{
    static D2LightGridCellStrc tCopy[48 * 48];
    int32_t eDisplayType;

    eDisplayType = D2GFX_GetDisplayType();
    if (eDisplayType != DISPLAYTYPE_GLIDE && eDisplayType != DISPLAYTYPE_OPENGL && eDisplayType != DISPLAYTYPE_DIRECT3D)
        return;

    memcpy(tCopy, gPlayerLightGrid, sizeof(tCopy));

    //  A 1-2-1 kernel in both directions; the colour is weighted by intensity so that a dark cell does not grey a lit neighbour.
    for (int32_t nY = 0; nY < 48; ++nY)
    {
        for (int32_t nX = 0; nX < 48; ++nX)
        {
            int32_t nWeightSum = 0;
            int32_t nIntensitySum = 0;
            int32_t nRedSum = 0;
            int32_t nGreenSum = 0;
            int32_t nBlueSum = 0;

            for (int32_t dY = -1; dY <= 1; ++dY)
            {
                const int32_t nCellY = nY + dY;
                if (nCellY < 0 || nCellY >= 48)
                    continue;
                for (int32_t dX = -1; dX <= 1; ++dX)
                {
                    const int32_t nCellX = nX + dX;
                    if (nCellX < 0 || nCellX >= 48)
                        continue;

                    const D2LightGridCellStrc *pCell = &tCopy[nCellX + 48 * nCellY];
                    const int32_t nWeight = (dX ? 1 : 2) * (dY ? 1 : 2);
                    nWeightSum += nWeight;
                    nIntensitySum += nWeight * pCell->nIntensity;
                    nRedSum += nWeight * pCell->nIntensity * pCell->nRed;
                    nGreenSum += nWeight * pCell->nIntensity * pCell->nGreen;
                    nBlueSum += nWeight * pCell->nIntensity * pCell->nBlue;
                }
            }

            D2LightGridCellStrc *pOut = &gPlayerLightGrid[nX + 48 * nY];
            pOut->nIntensity = (uint8_t)(nIntensitySum / nWeightSum);
            if (nIntensitySum)
            {
                pOut->nRed = (uint8_t)(nRedSum / nIntensitySum);
                pOut->nGreen = (uint8_t)(nGreenSum / nIntensitySum);
                pOut->nBlue = (uint8_t)(nBlueSum / nIntensitySum);
            }
        }
    }
}
