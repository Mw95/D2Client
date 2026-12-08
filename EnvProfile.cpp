#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "EnvTxt.h"
#include "EnvProfile.h"

//  EnvProfile.cpp -- loads Weather.txt and LevelEnv.txt. Not part of the original D2Client.dll.

#include "EnvDefaults.inc"

static const char szEnvProfileCpp[] = "EnvProfile.cpp";

enum
{
    ENV_MAX_PROFILES = 64,
    ENV_MAX_LEVELS = 512,
};

static D2EnvProfileStrc gEnvProfiles[ENV_MAX_PROFILES];
static int32_t gnEnvProfileCount;
static D2EnvLevelStrc gEnvLevels[ENV_MAX_LEVELS];
static int32_t gnEnvLevelCount;
static int32_t gbEnvProfilesLoaded;

static uint8_t ENVPROFILE_Byte(int32_t nValue)
{
    if (nValue < 0)
        return 0;
    if (nValue > 255)
        return 255;
    return (uint8_t)nValue;
}

static int32_t ENVPROFILE_ParseStyle(const char *szStyle)
{
    char szLower[16];
    int32_t i;

    for (i = 0; i < 15 && szStyle[i]; ++i)
        szLower[i] = (szStyle[i] >= 'A' && szStyle[i] <= 'Z') ? (char)(szStyle[i] - 'A' + 'a') : szStyle[i];
    szLower[i] = 0;

    if (!strcmp(szLower, "streak") || !strcmp(szLower, "1"))
        return ENVSTYLE_STREAK;
    if (!strcmp(szLower, "flake") || !strcmp(szLower, "2"))
        return ENVSTYLE_FLAKE;
    if (!strcmp(szLower, "mote") || !strcmp(szLower, "3"))
        return ENVSTYLE_MOTE;
    return ENVSTYLE_NONE;
}

static int32_t ENVPROFILE_FindByName(const char *szName)
{
    int32_t i;

    if (!szName || !*szName)
        return -1;

    for (i = 0; i < gnEnvProfileCount; ++i)
    {
        if (!_stricmp(gEnvProfiles[i].szName, szName))
            return i;
    }
    return -1;
}

static void ENVPROFILE_ReadWeather(D2EnvTxtTableStrc *pTable)
{
    static const char *const szPeriodPrefix[ENV_NUM_PERIODS] = { "Day", "Twi", "Night" };
    char szColumn[32];
    int32_t nRow;
    int32_t nPeriod;
    int32_t nPhase;
    D2EnvProfileStrc *pProfile;

    for (nRow = 0; nRow < pTable->nRows && gnEnvProfileCount < ENV_MAX_PROFILES; ++nRow)
    {
        pProfile = &gEnvProfiles[gnEnvProfileCount];
        memset(pProfile, 0, sizeof(*pProfile));

        strncpy(pProfile->szName, ENVTXT_GetStringByName(pTable, nRow, "Name"), sizeof(pProfile->szName) - 1);
        pProfile->nStyle = ENVPROFILE_ParseStyle(ENVTXT_GetStringByName(pTable, nRow, "Style"));
        pProfile->nCountMin = ENVTXT_GetIntByName(pTable, nRow, "CountMin", 0);
        pProfile->nCountRange = ENVTXT_GetIntByName(pTable, nRow, "CountRange", 0);
        pProfile->nSpeedBase = ENVTXT_GetIntByName(pTable, nRow, "SpeedBase", 15);
        pProfile->nSpeedDepth = ENVTXT_GetIntByName(pTable, nRow, "SpeedDepth", 15);
        pProfile->nSizeBase = ENVTXT_GetIntByName(pTable, nRow, "SizeBase", 4);
        pProfile->nSizeDepth = ENVTXT_GetIntByName(pTable, nRow, "SizeDepth", 8);
        pProfile->nLinger = ENVTXT_GetIntByName(pTable, nRow, "Linger", 1);
        pProfile->nSway = ENVTXT_GetIntByName(pTable, nRow, "Sway", 0);
        pProfile->nWindMin = ENVTXT_GetIntByName(pTable, nRow, "WindMin", 92) & 0x1FF;
        pProfile->nWindRange = ENVTXT_GetIntByName(pTable, nRow, "WindRange", 0);
        pProfile->nWindStep = ENVTXT_GetIntByName(pTable, nRow, "WindStep", 1);
        pProfile->nWindChangeMin = ENVTXT_GetIntByName(pTable, nRow, "WindChangeMin", 250);
        pProfile->nWindChangeRange = ENVTXT_GetIntByName(pTable, nRow, "WindChangeRange", 250);

        for (nPeriod = 0; nPeriod < ENV_NUM_PERIODS; ++nPeriod)
        {
            wsprintfA(szColumn, "%sR", szPeriodPrefix[nPeriod]);
            pProfile->nRampRGB[nPeriod][0] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, szColumn, 0));
            wsprintfA(szColumn, "%sG", szPeriodPrefix[nPeriod]);
            pProfile->nRampRGB[nPeriod][1] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, szColumn, 0));
            wsprintfA(szColumn, "%sB", szPeriodPrefix[nPeriod]);
            pProfile->nRampRGB[nPeriod][2] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, szColumn, 0));
            wsprintfA(szColumn, "%sRamp", szPeriodPrefix[nPeriod]);
            pProfile->nRamp[nPeriod] = ENVTXT_GetIntByName(pTable, nRow, szColumn, 0);
            wsprintfA(szColumn, "%sAlpha", szPeriodPrefix[nPeriod]);
            pProfile->nAlpha[nPeriod] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, szColumn, 255));
        }

        pProfile->bSplashes = ENVTXT_GetIntByName(pTable, nRow, "Splashes", 0);
        pProfile->nSound = ENVTXT_GetIntByName(pTable, nRow, "Sound", 0);
        pProfile->nLightningRate = ENVTXT_GetIntByName(pTable, nRow, "LightningRate", 0);

        for (nPhase = 0; nPhase < ENV_NUM_RAIN_STATES; ++nPhase)
        {
            wsprintfA(szColumn, "Phase%dMin", nPhase);
            pProfile->nPhaseMin[nPhase] = ENVTXT_GetIntByName(pTable, nRow, szColumn, 250);
            wsprintfA(szColumn, "Phase%dRange", nPhase);
            pProfile->nPhaseRange[nPhase] = ENVTXT_GetIntByName(pTable, nRow, szColumn, 250);
            //  A phase must last at least a frame, and SEED_RollLimitedRandomNumber wants a range of at least one.
            if (pProfile->nPhaseMin[nPhase] < 1)
                pProfile->nPhaseMin[nPhase] = 1;
            if (pProfile->nPhaseRange[nPhase] < 1)
                pProfile->nPhaseRange[nPhase] = 1;
        }

        pProfile->nFogRGB[0] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "FogR", 0));
        pProfile->nFogRGB[1] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "FogG", 0));
        pProfile->nFogRGB[2] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "FogB", 0));
        pProfile->nFogAlpha = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "FogAlpha", 0));
        pProfile->nFogTop = ENVTXT_GetIntByName(pTable, nRow, "FogTop", 100);
        pProfile->nTintRGB[0] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "TintR", 255));
        pProfile->nTintRGB[1] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "TintG", 255));
        pProfile->nTintRGB[2] = ENVPROFILE_Byte(ENVTXT_GetIntByName(pTable, nRow, "TintB", 255));
        pProfile->nTintIntensity = ENVTXT_GetIntByName(pTable, nRow, "TintIntensity", 100);
        pProfile->nTintBlend = ENVTXT_GetIntByName(pTable, nRow, "TintBlend", 150);
        if (pProfile->nTintBlend < 1)
            pProfile->nTintBlend = 1;

        if (pProfile->nWindStep < 1)
            pProfile->nWindStep = 1;
        if (pProfile->nWindChangeMin < 1)
            pProfile->nWindChangeMin = 1;
        if (pProfile->nWindChangeRange < 1)
            pProfile->nWindChangeRange = 1;

        ++gnEnvProfileCount;
    }
}

static void ENVPROFILE_ReadLevels(D2EnvTxtTableStrc *pTable)
{
    int32_t nRow;
    D2EnvLevelStrc *pLevel;

    for (nRow = 0; nRow < pTable->nRows && gnEnvLevelCount < ENV_MAX_LEVELS; ++nRow)
    {
        pLevel = &gEnvLevels[gnEnvLevelCount];
        pLevel->nLevelId = ENVTXT_GetIntByName(pTable, nRow, "Level", 0);
        pLevel->nAct = ENVTXT_GetIntByName(pTable, nRow, "Act", 0);
        if (!pLevel->nLevelId && (pLevel->nAct < 1 || pLevel->nAct > 5))
            continue;

        pLevel->nProfile = ENVPROFILE_FindByName(ENVTXT_GetStringByName(pTable, nRow, "Profile"));
        pLevel->nAltProfile = ENVPROFILE_FindByName(ENVTXT_GetStringByName(pTable, nRow, "AltProfile"));
        pLevel->nChance = ENVTXT_GetIntByName(pTable, nRow, "Chance", 100);
        pLevel->bForced = ENVTXT_GetIntByName(pTable, nRow, "Forced", 0);
        pLevel->nFadeIn = ENVTXT_GetIntByName(pTable, nRow, "FadeIn", 0);
        ++gnEnvLevelCount;
    }
}

void ENVPROFILE_Load()
{
    D2EnvTxtTableStrc *pTable;

    if (gbEnvProfilesLoaded)
        return;

    gnEnvProfileCount = 0;
    gnEnvLevelCount = 0;

    pTable = ENVTXT_Load("DATA\\GLOBAL\\EXCEL\\Weather.txt");
    if (!pTable)
        pTable = ENVTXT_LoadFromMemory(gszEnvDefaultWeatherTxt);
    if (pTable)
    {
        ENVPROFILE_ReadWeather(pTable);
        ENVTXT_Free(pTable);
    }

    //  The levels are read second: their Profile columns name rows of Weather.txt.
    pTable = ENVTXT_Load("DATA\\GLOBAL\\EXCEL\\LevelEnv.txt");
    if (!pTable)
        pTable = ENVTXT_LoadFromMemory(gszEnvDefaultLevelEnvTxt);
    if (pTable)
    {
        ENVPROFILE_ReadLevels(pTable);
        ENVTXT_Free(pTable);
    }

    gbEnvProfilesLoaded = 1;
}

void ENVPROFILE_Unload()
{
    gnEnvProfileCount = 0;
    gnEnvLevelCount = 0;
    gbEnvProfilesLoaded = 0;
}

int32_t ENVPROFILE_GetCount()
{
    return gnEnvProfileCount;
}

const D2EnvProfileStrc *ENVPROFILE_Get(int32_t nIndex)
{
    if (nIndex < 0 || nIndex >= gnEnvProfileCount)
        return nullptr;
    return &gEnvProfiles[nIndex];
}

const D2EnvLevelStrc *ENVPROFILE_GetLevel(int32_t nLevelId)
{
    int32_t i;
    int32_t nAct;

    if (nLevelId <= 0)
        return nullptr;

    for (i = 0; i < gnEnvLevelCount; ++i)
    {
        if (gEnvLevels[i].nLevelId == nLevelId)
            return &gEnvLevels[i];
    }

    if (!D2COMMON_DATATBLS_GetRainFromLevelsTxt(nLevelId))
        return nullptr;

    nAct = D2COMMON_DRLG_GetActNoFromLevelId((D2C_Levels)nLevelId) + 1;
    for (i = 0; i < gnEnvLevelCount; ++i)
    {
        if (!gEnvLevels[i].nLevelId && gEnvLevels[i].nAct == nAct)
            return &gEnvLevels[i];
    }
    return nullptr;
}
