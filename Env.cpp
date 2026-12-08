#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "Game.h"
#include "Env.h"
#include "Draw.h"
#include "CoreArchive.h"
#include "LightFx.h"
#include "WorldFx.h"


//  Env.cpp -- the weather of D2Client.dll 1.10: the rain, snow and mud-bubble particle pools, the per-frame weather tick, the lightning flash
//  and its thunderclap, and the drawing of the particles, splashes and bubbles.
//  The original source file is GAME\Env.cpp (the asserts in this unit name it). Address range 0x6FAA6A10..0x6FAA893D; the two out-of-line seed
//  functions at the end of it, SEED_RollRandomNumber and SEED_RollLimitedRandomNumber, are written in Shared.cpp.

//  DYNENV: the helpers of the dynamic-environment extensions, defined at the end of this file.
static void ENV_SelectProfile(int32_t nProfile, int32_t bForceReset);
static void ENV_ApplyServerWeather(int32_t nLevelId);
static uint32_t ENV_RollPeakParticleCount(D2SeedStrc *pSeed);
static int32_t ENV_GetPeriodIndex();
static void ENV_UpdateAtmosphere(BOOL bWeatherOn);
static void ENV_DrawFog();

//1.10f: D2Client.0x6FAA6A10
//  Creates the three slot pools the weather runs on and primes the wind; ENV_Shutdown is the other half.
//      ghEnvParticles   "Environment Particles"   ENV_MAX_PARTICLES slots x 40 bytes
//      ghEnvSplashes    "Environment Splashes"    512 slots x 24 bytes
//      ghEnvBubbles     "Environment Bubbles"     128 slots x 24 bytes
//  DYNENV: the particle pool has ENV_MAX_PARTICLES slots (256 in the original) so that a blizzard can be dense, and the weather profiles
//  (Weather.txt, LevelEnv.txt) are loaded here.
void __cdecl ENV_Init()
{
    ghEnvParticles = FOG_DATAARRAYS_Alloc("Environment Particles", ENV_MAX_PARTICLES, 40);
    FOG_DATAARRAYS_Init(ghEnvParticles);

    gnEnvTargetParticleCount = 0;

    ghEnvSplashes = FOG_DATAARRAYS_Alloc("Environment Splashes", 512, 24);
    FOG_DATAARRAYS_Init(ghEnvSplashes);

    ghEnvBubbles = FOG_DATAARRAYS_Alloc("Environment Bubbles", 128, 24);
    FOG_DATAARRAYS_Init(ghEnvBubbles);

    gbEnvThunderScheduled = 0;
    gnEnvWindTargetBase2 = 42;
    gnEnvWindTargetBase = 42;
    gbEnvLightningActive = 0;
    gnEnvLastWeatherFrame = 0;
    gnEnvWindTargetRange2 = 170;
    gnEnvWindTargetRange = 170;

    ENVPROFILE_Load();
    gnEnvProfileIndex = -1;
    gpEnvProfile = nullptr;
    gpEnvLevel = nullptr;
    gnEnvLevelId = 0;
    gflEnvPhaseStrength = 0.0f;
    gflEnvTint[0] = gflEnvTint[1] = gflEnvTint[2] = gflEnvTint[3] = 1.0f;
    gflEnvFogAlpha = 0.0f;
    gnEnvFogTop = 100;
    gnEnvFadeFramesLeft = 0;
    gnEnvFadeFramesTotal = 0;

    gbEnvServerWeather = 0;
    gnEnvServerLevelId = -1;
    gnEnvServerProfile = -1;
    gnEnvServerState = 0;
    gnEnvServerFramesLeft = 0;
    gnEnvServerFramesTotal = 0;
    gbEnvServerForced = 0;
}

//  The source file, as every assert in this unit hands it to FOG_DisplayAssert (0x6FB7522C).
static const char szSourceFile[] = "C:\\projects\\D2\\head\\Diablo2\\Source\\D2Client\\GAME\\Env.cpp";

//  The data root the image paths are built on (0x6FB743EC); it is upper case in the original.
static const char aDataGlobal[] = "DATA\\GLOBAL";

//  Resets the particle pool and asserts it came back empty (Env.cpp:347). The original has this as an inline function: three copies in
//  ENV_ResetWeather.
static void ENV_ResetParticlePool()
{
    FOG_DATAARRAYS_Reset(ghEnvParticles);

    //  The original's assert calls this member nTotalCount (D2DataArrayStrc +0x114).
    if (ghEnvParticles->nUsedCount)
    {
        FOG_DisplayAssert("spParticleData->nTotalCount == 0", szSourceFile, 347);
        exit(-1);
    }
}

//  The level ids ENV_SetRainState switches on, as the numbers the original compares against.
static_assert(LEVEL_HARROGATH == 109, "cmp against 6Dh -- 'm'");
static_assert(LEVEL_BLOODYFOOTHILLS == 110, "6Eh -- 'n'");
static_assert(LEVEL_ID_ACT5_BARRICADE_1 == 111, "6Fh -- 'o'");
static_assert(LEVEL_ARREATPLATEAU == 112, "70h -- 'p'");
static_assert(LEVEL_TUNDRAWASTELANDS == 117, "75h -- 'u'");
static_assert(LEVEL_ROCKYSUMMIT == 120, "78h -- 'x'");
static_assert(LEVEL_NIHLATHAKSTEMPLE == 121, "79h -- 'y'");

//  The pool field the assert at Env.cpp:347 reads.
static_assert(offsetof(D2DataArrayStrc, nUsedCount) == 0x114,
              "ENV_ResetParticlePool tests [pool+114h] after the reset");
static_assert(offsetof(D2DataArrayStrc, pSlots) == 0x11C,
              "the splash and bubble spawners index off [pool+11Ch]");

//1.10f: D2Client.0x6FAA6AB0
//  Releases the three pools ENV_Init created. void: the original leaves in eax whatever the last DATAARRAYS_Free left there.
void __cdecl ENV_Shutdown()
{
    FOG_DATAARRAYS_Free(ghEnvParticles);
    FOG_DATAARRAYS_Free(ghEnvSplashes);
    FOG_DATAARRAYS_Free(ghEnvBubbles);
}

//1.10f: D2Client.0x6FAA6AE0
//  Sets the weather state, 0..3: 0 clear, 1 fading in, 2 full strength, 3 fading out (the original asserts eState < NUMBER_OF_RAIN_STATES at
//  Env.cpp:298). gbEnvRainStateLocked is never written; gbEnvWeatherForced refuses state changes away from 2.
//  DYNENV: the original's per-level switch is gone. State 1 re-rolls the level's profile (ENV_ResetWeather) and draws the peak particle count
//  from it; state 2 holds the peak, and on a forced level draws a fresh one and sets the wind to the profile's minimum. A profile with a
//  LightningRate keeps a storm in progress through state 2; otherwise state 2 ends one, unless it snows, as the original does.
void __fastcall ENV_SetRainState(uint32_t eState)
{
    D2UnitStrc *pPlayer;

    if (eState >= 4)
    {
        FOG_DisplayAssert("eState >= 0 && eState < NUMBER_OF_RAIN_STATES", szSourceFile, 298);
        exit(-1);
    }

    if ((gbEnvRainStateLocked && eState) || (gbEnvWeatherForced && eState != 2))
        return;

    gnEnvRainState = eState;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
    {
        FOG_DisplayAssert("hCtrlUnit", szSourceFile, 311);
        exit(-1);
    }

    switch (eState)
    {
    case 0:
        gnEnvTargetParticleCount = 0;
        break;

    case 1:
        //  DYNENV: the server chooses the profile (packet 0x2D).
        if (!gbEnvServerWeather)
            ENV_ResetWeather(0);
        gnEnvPeakParticleCount = ENV_RollPeakParticleCount(&pPlayer->pSeed);
        break;

    case 2:
        if (gbEnvWeatherForced)
        {
            gnEnvPeakParticleCount = ENV_RollPeakParticleCount(&pPlayer->pSeed);
            if (gpEnvProfile)
            {
                gnEnvWind = gpEnvProfile->nWindMin;
                gnEnvWindTarget = gpEnvProfile->nWindMin;
            }
        }

        gnEnvTargetParticleCount = gnEnvPeakParticleCount;

        if (gpEnvProfile && gpEnvProfile->nLightningRate > 0)
            break;
        if (gbEnvWeatherIsSnow)
            break;
        gbEnvLightningActive = 0;
        break;

    case 3:
        gbEnvLightningActive = 0;
        break;

    default:
        return;
    }
}

//1.10f: D2Client.0x6FAA6D40
//  Resets the weather for the player's level. int: every exit returns 0, and ENV_OnLevelChange tail-jumps here.
//  DYNENV: the original decided only snow or rain, and only in act 5, from a switch over seven levels. Here the level's LevelEnv.txt row (or
//  its act's default row, for a levels.txt Rain level) names a profile and an alternative; the player's seed rolls the row's Chance to choose
//  between them, so a given character still sees the same weather on a given visit. bForce resets the particle pool even when the profile is
//  the same one. The wind is re-rolled as in the original, then set inside the profile's range.
int32_t __fastcall ENV_ResetWeather(int32_t bForce)
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    const D2EnvLevelStrc *pLevel;
    int32_t nLevelId;
    int32_t nProfile;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
        return 0;

    pRoom = CUNIT_GetPlayerRoom();
    if (!pRoom)
        return 0;

    nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);
    pLevel = ENVPROFILE_GetLevel(nLevelId);
    gpEnvLevel = pLevel;
    gnEnvLevelId = nLevelId;

    gnEnvWindChangeTimer = SEED_RollLimitedRandomNumber(&pPlayer->pSeed, 375) + 125;
    gnEnvThunderTimer = SEED_RollLimitedRandomNumber(&pPlayer->pSeed, 1500) + 500;
    gnEnvWind = (uint32_t)SEED_RollRandomNumber(&pPlayer->pSeed) % 0x47 + 92;
    gnEnvWindTarget = gnEnvWind;

    nProfile = -1;
    if (gbEnvServerWeather)
    {
        //  DYNENV: the server's profile, once its packet for this level has come (ENV_ApplyServerWeather then sets the state).
        if (gnEnvServerLevelId == nLevelId)
            nProfile = gnEnvServerProfile;
    }
    else if (pLevel)
    {
        nProfile = pLevel->nProfile;
        if (pLevel->nChance < 100 && SEED_RollLimitedRandomNumber(&pPlayer->pSeed, 100) >= pLevel->nChance)
            nProfile = pLevel->nAltProfile;
    }

    ENV_SelectProfile(nProfile, bForce);

    if (gpEnvProfile)
    {
        gnEnvWind = gpEnvProfile->nWindMin + SEED_RollLimitedRandomNumber(&pPlayer->pSeed, gpEnvProfile->nWindRange + 1);
        gnEnvWindTarget = gnEnvWind;
    }

    if (gbEnvServerWeather)
    {
        ENV_ApplyServerWeather(nLevelId);
    }
    else
    {
        gbEnvWeatherForced = (pLevel && pLevel->bForced && gpEnvProfile) ? 1 : 0;
        if (gbEnvWeatherForced)
            ENV_SetRainState(2u);
    }

    //  The original ends a storm on switching to snow.
    if (gbEnvWeatherIsSnow && gbEnvLightningActive)
        gbEnvLightningActive = 0;

    return 0;
}

//1.10f: D2Client.0x6FAA7050
//  Resets the weather for the level being entered and loads its sprites: Rain1..4 and bubble1..4 under DATA\GLOBAL\UncompOverlays, each
//  followed by D2CMP_CELCMP_CelFileGetCelsPerDirection to record its frame count. The wind is primed once per process.
//  DYNENV: the colour ramps and the phase durations are no longer built here: they come from the current profile (ENV_SelectProfile, called
//  through ENV_ResetWeather).
void __fastcall ENV_LoadImages(D2C_Levels nLevelId)
{
    D2UnitStrc *pPlayer;
    uint32_t nWind;
    int32_t i;
    uint8_t *pImageSize;
    CHAR szPath[260];

    UNREFERENCED_PARAMETER(nLevelId);

    ENV_ResetWeather(1);

    //  The wind is primed once per process, not once per level.
    if (!gbEnvWindInitDone)
    {
        pPlayer = CUNIT_GetPlayer();
        if (pPlayer)
        {
            gnEnvWindChangeTimer = (uint32_t)SEED_RollRandomNumber(&pPlayer->pSeed) % 0x177 + 125;
            gnEnvThunderTimer = (uint32_t)SEED_RollRandomNumber(&pPlayer->pSeed) % 0x5DC + 500;
            nWind = (uint32_t)SEED_RollRandomNumber(&pPlayer->pSeed) % 0x47 + 92;
        }
        else
        {
            FOG_Trace("Env problem with latency at line %d of file %s", 399, szSourceFile);
            gnEnvWindChangeTimer = 312;
            gnEnvThunderTimer = 1250;
            nWind = 127;
        }

        if (!gpEnvProfile)
        {
            gnEnvWind = nWind;
            gnEnvWindTarget = nWind;
        }
        gbEnvWindInitDone = 1;
    }

    wsprintfA(szPath, "%s\\UncompOverlays\\Rain1", aDataGlobal);
    gpEnvRainImages[0] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\Rain2", aDataGlobal);
    gpEnvRainImages[1] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\Rain3", aDataGlobal);
    gpEnvRainImages[2] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\Rain4", aDataGlobal);
    gpEnvRainImages[3] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);

    for (i = 0; i < 4; ++i)
        gnEnvRainFrameCounts[i] = D2CMP_CELCMP_CelFileGetCelsPerDirection(gpEnvRainImages[i]);

    wsprintfA(szPath, "%s\\UncompOverlays\\bubble1", aDataGlobal);
    gpEnvBubbleImages[0] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\bubble2", aDataGlobal);
    gpEnvBubbleImages[1] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\bubble3", aDataGlobal);
    gpEnvBubbleImages[2] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);
    wsprintfA(szPath, "%s\\UncompOverlays\\bubble4", aDataGlobal);
    gpEnvBubbleImages[3] = ARCHIVE_CellFileLoadWithSize(szPath, (uint32_t *)&pImageSize, 0);

    for (i = 0; i < 4; ++i)
        gnEnvBubbleFrameCounts[i] = D2CMP_CELCMP_CelFileGetCelsPerDirection(gpEnvBubbleImages[i]);

    gflWeatherParticleIntensity = 0.0f;
}

//  SEED_RollLimitedRandomNumberInline is D2Common's seed inline, which the original compiles into each unit that uses it (defined in Shared.cpp).
//
//  The two record strides are the arithmetic the slot address is built from: pSlots + 24 * (handle >> 16) and pSlots + 40 * (handle >> 16).
static_assert(sizeof(D2ClientEnvSplashStrc) == 24,
              "24 * (handle >> 16) in both spawners");
static_assert(sizeof(D2ClientEnvParticleStrc) == 40,
              "40 * (handle >> 16) in ENV_SpawnParticle");
static_assert(offsetof(D2ClientEnvParticleStrc, nTransIndex) == 0x25,
              "gaEnvSnowTransByPeriod's byte lands here");
static_assert(offsetof(D2ClientEnvParticleStrc, nColour) == 0x24,
              "and the ramp entry here, one byte below it");
static_assert(offsetof(D2ClientEnvSplashStrc, nWhichRain) == 0x0C,
              "asserted 0..3 at Env.cpp:744");

//1.10f: D2Client.0x6FAA7590
//  Rolls one rain splash into a free slot. The caller, DFLOOR_DrawFloorTile, spawns splashes where the ground is drawn, not where the rain
//  particle is, hence the two coordinate pairs. The flat arm writes whole pixels with a triangular scatter:
//      u = roll(80);  half = 80 - 2 * |u - 40|;  x = nX + roll(2 * half) - half;  y = nY + u
//  The perspective arm writes nPerspX + (roll(5) << 16) on both axes, 16.16 fixed point: a 0..4 pixel jitter in the high half.
//  DATAARRAYS_AllocSlot returns -1 when the 512-slot pool is full, otherwise a handle whose high word is the slot index: the record is at
//  pSlots + 24 * (handle >> 16). nWhichRain is (roll(2)) + 2, asserted >= 0 && < 4 at Env.cpp:744; the assert cannot fire.
void __fastcall ENV_SpawnSplash(int32_t nX, int32_t nY, int32_t nPerspX, int32_t nPerspY)
{
    D2UnitStrc *pPlayer;
    int32_t nSlotHandle;
    D2ClientEnvSplashStrc *pSplash;
    uint32_t nBandRoll;
    int32_t nDistFromMid;
    int32_t nHalfWidth;
    int32_t nWhichRain;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
    {
        FOG_DisplayAssert("hCtrlUnit", szSourceFile, 720);
        exit(-1);
    }

    nSlotHandle = FOG_DATAARRAYS_AllocSlot(ghEnvSplashes);
    if (nSlotHandle == -1)
        return;

    pSplash = (D2ClientEnvSplashStrc *)((char *)ghEnvSplashes->pSlots + 24 * (nSlotHandle >> 16));

    if (!D2GFX_CheckPerspective())
    {
        nBandRoll = SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 0x50);

        nDistFromMid = (int32_t)nBandRoll - 40;
        if (nDistFromMid < 0)
            nDistFromMid = -nDistFromMid;
        nHalfWidth = 80 - 2 * nDistFromMid;

        pSplash->nX = nX + (int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 2 * nHalfWidth)
                      - nHalfWidth;
        pSplash->nY = nY + (int32_t)nBandRoll;
    }
    else
    {
        //  16.16 fixed point: the jitter is in the high half.
        pSplash->nX = nPerspX + ((int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 5) << 16);
        pSplash->nY = nPerspY + ((int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 5) << 16);
    }

    nWhichRain = (int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 2) + 2;
    pSplash->nWhichRain = nWhichRain;

    if ((uint32_t)nWhichRain >= 4)
    {
        FOG_DisplayAssert("tSplash->nWhichRain >= 0 && tSplash->nWhichRain < 4", szSourceFile, 744);
        exit(-1);
    }

    pSplash->nFrame = 0;
    pSplash->nFrameDelay = 2;
}

//1.10f: D2Client.0x6FAA7760
//  Rolls one mud bubble, the near-twin of ENV_SpawnSplash: the same 24-byte record, pool shape and triangular scatter. The differences:
//      the assert line           762 here, 720 there
//      the vertical offset       nY + u - 30 here, nY + u there
//      the perspective jitter    (roll(5) - 2) << 16 here, centred on -2..+2; (roll(5) << 16) there, 0..+4
//      nWhichRain                the constant 2 here, with no roll and no assert; a rolled 2 or 3 there
void __fastcall ENV_SpawnBubble(int32_t nX, int32_t nY, int32_t nPerspX, int32_t nPerspY)
{
    D2UnitStrc *pPlayer;
    int32_t nSlotHandle;
    D2ClientEnvSplashStrc *pBubble;
    uint32_t nBandRoll;
    int32_t nDistFromMid;
    int32_t nHalfWidth;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
    {
        FOG_DisplayAssert("hCtrlUnit", szSourceFile, 762);
        exit(-1);
    }

    nSlotHandle = FOG_DATAARRAYS_AllocSlot(ghEnvBubbles);
    if (nSlotHandle == -1)
        return;

    pBubble = (D2ClientEnvSplashStrc *)((char *)ghEnvBubbles->pSlots + 24 * (nSlotHandle >> 16));

    if (!D2GFX_CheckPerspective())
    {
        nBandRoll = SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 0x50);

        nDistFromMid = (int32_t)nBandRoll - 40;
        if (nDistFromMid < 0)
            nDistFromMid = -nDistFromMid;
        nHalfWidth = 80 - 2 * nDistFromMid;

        pBubble->nX = nX + (int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 2 * nHalfWidth)
                      - nHalfWidth;
        pBubble->nY = (int32_t)nBandRoll + nY - 30;
    }
    else
    {
        pBubble->nX = nPerspX + (((int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 5) - 2) << 16);
        pBubble->nY = nPerspY + (((int32_t)SEED_RollLimitedRandomNumberInline(&pPlayer->pSeed, 5) - 2) << 16);
    }

    pBubble->nFrame = 0;
    pBubble->nWhichRain = 2;
    pBubble->nFrameDelay = 2;
}

//1.10f: D2Client.0x6FAA7D70
//  Rolls one weather particle into a free slot of the 40-byte pool, from the seed it is handed.
//      x = roll(gnScreenWidth);  groundY = roll(gnScreenHeight - 87) + 40;  y = roll(groundY + 20) - 20 (may start above the screen);
//      sway = roll(512);  fDepth = (groundY - 40) / (screenHeight - 87), 0 (far) .. 1 (near), used for size, speed and colour
//  DYNENV: the particle follows the current profile's style instead of the rain/snow switch:
//      flake    size = SizeBase + SizeDepth * depth, a snow shape 0..7; colour ramp entry 12 * size / 8 of the day ramp, halved at twilight and
//               quartered at night, as the original's snow
//      streak   size = SizeBase + SizeDepth * depth, the streak's length; colour a random entry of the period's ramp, as the original's rain
//      mote     size as a streak, at least 1; the near motes take the first (brightest) ramp entries
//  speed = SpeedBase + SpeedDepth * depth, linger and alpha come from the profile. A profile of style none spawns nothing.
void __fastcall ENV_SpawnParticle(D2SeedStrc *pSeed)
{
    const D2EnvProfileStrc *pProfile;
    int32_t nSlotHandle;
    D2ClientEnvParticleStrc *pParticle;
    int32_t nGroundY;
    int32_t nDepthPixels;
    int32_t nSize;
    int32_t nPeriod;
    int32_t nColourIdx;
    float fDepth;

    pProfile = gpEnvProfile;
    if (!pProfile || pProfile->nStyle == ENVSTYLE_NONE)
        return;

    nSlotHandle = FOG_DATAARRAYS_AllocSlot(ghEnvParticles);
    if (nSlotHandle == -1)
        return;

    pParticle = (D2ClientEnvParticleStrc *)((char *)ghEnvParticles->pSlots + 40 * (nSlotHandle >> 16));

    pParticle->bLanded = 0;
    pParticle->nX = (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, gnScreenWidth);

    nGroundY = (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, gnScreenHeight - 87) + 40;
    pParticle->nGroundY = nGroundY;
    pParticle->nY = (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, nGroundY + 20) - 20;
    pParticle->nSwayPhase = (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, 512);

    nDepthPixels = pParticle->nGroundY - 40;
    fDepth = (float)((double)nDepthPixels / (double)(gnScreenHeight - 87));

    nPeriod = ENV_GetPeriodIndex();
    pParticle->nTransIndex = pProfile->nAlpha[nPeriod];
    pParticle->nLingerFrames = pProfile->nLinger;
    pParticle->nSpeed = pProfile->nSpeedBase + (int32_t)(fDepth * (float)pProfile->nSpeedDepth);

    switch (pProfile->nStyle)
    {
    case ENVSTYLE_FLAKE:
        nSize = pProfile->nSizeBase + pProfile->nSizeDepth * nDepthPixels / (gnScreenHeight - 87);
        if (nSize < 0)
            nSize = 0;
        if (nSize >= NUM_ENV_SNOW_SHAPES)
            nSize = NUM_ENV_SNOW_SHAPES - 1;
        pParticle->nSize = nSize;

        nColourIdx = 12 * nSize / 8;
        if (nPeriod == ENV_PERIOD_TWILIGHT)
            nColourIdx /= 2;
        else if (nPeriod == ENV_PERIOD_NIGHT)
            nColourIdx /= 4;
        pParticle->nColour = gEnvRamp[ENV_PERIOD_DAY][nColourIdx];
        break;

    case ENVSTYLE_STREAK:
        pParticle->nSize = pProfile->nSizeBase + (int32_t)(fDepth * (float)pProfile->nSizeDepth);
        pParticle->nColour = gEnvRamp[nPeriod][SEED_RollLimitedRandomNumber(pSeed, ENV_RAMP_SIZE)];
        break;

    case ENVSTYLE_MOTE:
    default:
        nSize = pProfile->nSizeBase + (int32_t)(fDepth * (float)pProfile->nSizeDepth);
        pParticle->nSize = nSize < 1 ? 1 : nSize;
        nColourIdx = (int32_t)((1.0f - fDepth) * (float)(ENV_RAMP_SIZE - 1));
        pParticle->nColour = gEnvRamp[nPeriod][nColourIdx];
        break;
    }
}

static_assert(offsetof(D2ClientEnvParticleStrc, bLanded) == 0x1C,
              "the weather tick and the lightning both branch on it");
static_assert(offsetof(D2ClientEnvParticleStrc, nLingerFrames) == 0x20,
              "a landed particle counts down here before its slot is freed");
static_assert(offsetof(D2ClientEnvSplashStrc, nFrame) == 0x10,
              "the splash and bubble loops advance this");
static_assert(offsetof(D2ClientEnvSplashStrc, nFrameDelay) == 0x14,
              "and reset it to 2 each time they do");

//1.10f: D2Client.0x6FAA7440
//  Releases the eight sprites ENV_LoadImages loaded. The original ends both loops by comparing the cursor with the address of the global that
//  follows the array (`< gEnvSnowColoursFallback` for the rain images, `< &gnEnvTargetParticleCount` for the bubbles), which is a loop of four.
//  The code here writes the counted loops, since the address form depends on the linker placing those two globals adjacent.
void __cdecl ENV_UnloadImages()
{
    int32_t i;

    for (i = 0; i < 4; ++i)
    {
        if (gpEnvRainImages[i])
        {
            ARCHIVE_CellFileFree(gpEnvRainImages[i]);
            gpEnvRainImages[i] = 0;
        }
    }

    for (i = 0; i < 4; ++i)
    {
        if (gpEnvBubbleImages[i])
        {
            ARCHIVE_CellFileFree(gpEnvBubbleImages[i]);
            gpEnvBubbleImages[i] = 0;
        }
    }
}

//1.10f: D2Client.0x6FAA7490
//  Drops the weather in flight when the player moves: empties the splash and bubble pools. The parameter, the caller's level-change flag,
//  feeds ENV_ResetWeather's bForce.
//  DYNENV: entering a different level whose LevelEnv.txt row has a FadeIn starts a fade from black over that many frames
//  (ENV_DrawLevelFade). The light tint and the fog follow the new level's weather over the profile's TintBlend frames instead of jumping.
void __fastcall ENV_OnLevelChange(int32_t bIsLevelChange)
{
    int32_t nPreviousLevelId;

    FOG_DATAARRAYS_Reset(ghEnvSplashes);
    FOG_DATAARRAYS_Reset(ghEnvBubbles);

    if (!bIsLevelChange)
        return;

    nPreviousLevelId = gnEnvLevelId;
    ENV_ResetWeather(bIsLevelChange);

    if (gnEnvLevelId != nPreviousLevelId && gpEnvLevel && gpEnvLevel->nFadeIn > 0)
    {
        gnEnvFadeFramesTotal = gpEnvLevel->nFadeIn;
        gnEnvFadeFramesLeft = gpEnvLevel->nFadeIn;
    }
}


//1.10f: D2Client.0x6FAA74C0
//  Arms one lightning flash, and refuses if one is already in flight. The one caller, SKILLS_CltDoFunc84 (slot 84 of gpSkillCltDoFuncs, skills.txt
//  cltprgfunc1 of Thunder Storm), passes 0: it is the sorceress's Thunder Storm making the sky flash, and the thunderclap behind it is sound 202,
//  event_thunder_1. bPlayThunder is stored into gbEnvPlayThunder, the flag deciding whether the next flash gets a thunderclap, so the first flash
//  of every Thunder Storm is silent and the ones after it thunder (ENV_UpdateLightningAndThunder sets the flag to 1).
//  void: eax holds the flag read for the test or the 1 just stored, and its one caller does not read it.
void __fastcall ENV_TriggerLightningFlash(int32_t bPlayThunder)
{
    if (!gbEnvLightningActive)
    {
        gbEnvThunderScheduled = 0;
        gbEnvLightningActive = 1;
        gnEnvLightningDelay = 1;
        gbEnvPlayThunder = bPlayThunder;
    }

}

//1.10f: D2Client.0x6FAA74F0
//  Advances every mud bubble one frame and frees the ones that have run out. The pool is walked by slot index up to nHighWater, and the free
//  takes iBubble << 16, the packed handle with the index in the high word. Without perspective every bubble is scrolled by the view delta;
//  with it the stored position is already in the moving frame and is left alone.
void __cdecl ENV_UpdateBubbles()
{
    int32_t bPerspective;
    int32_t iBubble;
    D2ClientEnvSplashStrc *pBubble;
    int32_t nDelayLeft;
    int32_t nNextFrame;

    bPerspective = D2GFX_CheckPerspective();

    iBubble = 0;
    for (pBubble = (D2ClientEnvSplashStrc *)ghEnvBubbles->pSlots; iBubble <= ghEnvBubbles->nHighWater; ++pBubble, ++iBubble)
    {
        if (!pBubble->wInUse)
            continue;

        if (!bPerspective)
        {
            pBubble->nX -= gnViewScrollDeltaX;
            pBubble->nY -= gnViewScrollDeltaY;
        }

        nDelayLeft = pBubble->nFrameDelay - 1;
        pBubble->nFrameDelay = nDelayLeft;
        if (nDelayLeft <= 0)
        {
            nNextFrame = pBubble->nFrame + 1;
            pBubble->nFrameDelay = 2;
            pBubble->nFrame = nNextFrame;
            if (nNextFrame >= gnEnvBubbleFrameCounts[pBubble->nWhichRain])
                FOG_DATAARRAYS_FreeSlot(ghEnvBubbles, iBubble << 16);
        }
    }
}

//1.10f: D2Client.0x6FAA7900
//  Does the player's level have Levels.txt Mud set; DFLOOR_DrawRoomFloors uses it to choose between ENV_SpawnSplash and ENV_SpawnBubble.
//  It fetches the Rain column too and throws the answer away: the original makes the call. ENV_UpdateLightningAndThunder and
//  ENV_ShouldDrawRain do the same with the Mud column.
int32_t __cdecl ENV_IsPlayerLevelMuddy()
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    int32_t nLevelId;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
        return 0;

    pRoom = D2COMMON_UNITS_GetRoom(pPlayer);
    nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);

    //  Fetched and discarded.
    D2COMMON_DATATBLS_GetRainFromLevelsTxt(nLevelId);

    return D2COMMON_DATATBLS_GetMudFromLevelsTxt(nLevelId) != 0;
}

//1.10f: D2Client.0x6FAA80C0
//  Keeps the weather at its target, one step per frame: tops the pool up toward gnEnvTargetParticleCount, eases the wind toward its target
//  and re-aims it when gnEnvWindChangeTimer runs out, and counts the thunder timer down while a storm is in progress.
//  DYNENV: the wind's step, its range and the interval between targets come from the profile (the original's rain and snow values are the
//  Rain and Snow rows). A profile with a LightningRate starts a storm by itself at full strength, about once per that many frames; the
//  original had lightning only from the sorceress's Thunder Storm. The top-up stops when the pool refuses a slot.
void __fastcall ENV_UpdateWeatherIntensity(D2SeedStrc *pSeed)
{
    const D2EnvProfileStrc *pProfile;
    int32_t nWindStep;
    int32_t nWindPlusStep;
    int32_t nUsedBefore;

    pProfile = gpEnvProfile;

    if (pProfile && pProfile->nStyle != ENVSTYLE_NONE)
    {
        while (ghEnvParticles->nUsedCount < gnEnvTargetParticleCount)
        {
            nUsedBefore = ghEnvParticles->nUsedCount;
            ENV_SpawnParticle(pSeed);
            if (ghEnvParticles->nUsedCount == nUsedBefore)
                break;
        }
    }

    nWindStep = pProfile ? pProfile->nWindStep : 2 - (gbEnvWeatherIsSnow != 0);

    if (gnEnvWindTarget >= gnEnvWind)
    {
        if (gnEnvWindTarget > gnEnvWind)
        {
            nWindPlusStep = gnEnvWind + nWindStep;
            gnEnvWind = gnEnvWindTarget;
            if (gnEnvWindTarget >= nWindPlusStep)
                gnEnvWind = nWindPlusStep;
        }
    }
    else if (gnEnvWindTarget <= gnEnvWind - nWindStep)
    {
        gnEnvWind -= nWindStep;
    }
    else
    {
        gnEnvWind = gnEnvWindTarget;
    }

    if (--gnEnvWindChangeTimer <= 0)
    {
        if (pProfile)
        {
            gnEnvWindChangeTimer = pProfile->nWindChangeMin + SEED_RollLimitedRandomNumber(pSeed, pProfile->nWindChangeRange);
            gnEnvWindTarget = pProfile->nWindMin + SEED_RollLimitedRandomNumber(pSeed, pProfile->nWindRange + 1);
        }
        else
        {
            gnEnvWindChangeTimer = SEED_RollLimitedRandomNumberInline(pSeed, 0x177) + 125;
            gnEnvWindTarget = SEED_RollLimitedRandomNumberInline(pSeed, 0x47) + 92;
        }
    }

    if (pProfile && pProfile->nLightningRate > 0 && gnEnvRainState == 2 && !gbEnvLightningActive
        && !SEED_RollLimitedRandomNumber(pSeed, pProfile->nLightningRate))
    {
        ENV_TriggerLightningFlash(1);
    }

    if (gbEnvLightningActive)
    {
        if (!--gnEnvThunderTimer)
            gnEnvLightningDelay = 1;
    }
}

//1.10f: D2Client.0x6FAA7940
//  The per-frame weather tick. It asks every frame whether the player's level has weather and remembers it in gbEnvWasRaining (and Mud in
//  gbEnvWasMuddy), so that on the frame the player leaves such a level it empties the pools that level was using.
//  The phase machine: gnEnvPhaseFramesLeft counts down; at zero the state advances 0->1->2->3->0 and a new duration is drawn as
//  gnEnvPhaseDurationMin[state] + SEED_RollLimitedRandomNumber(seed, gnEnvPhaseDurationRange[state]). States 1 and 3 ramp the target particle
//  count across the phase, 1 up and 3 down, while 0 and 2 leave it where ENV_SetRainState put it. A landed particle zeroes its speed and
//  lingers nLingerFrames before its slot is freed and refilled.
//  DYNENV: "has weather" is a LevelEnv.txt row (ENVPROFILE_GetLevel) instead of levels.txt Rain, and the motion follows the profile's style:
//      flake    the original snow: the fall scaled by |cos(wind)|, floored at a quarter, and a sway of Sway * sin(phase)
//      streak   the original rain: the fall scaled by 0.85 + 0.15 * intensity
//      mote     unscaled, with the flake's sway; a mote that rises above the screen is replaced
//  The weather's strength (0 clear, ramping across the fades, 1 at full strength or on a forced level) drives the fog and the light tint,
//  which ease toward it every frame (ENV_UpdateAtmosphere), and the level fade counts down here.
void __cdecl ENV_UpdateWeather()
{
    //  DYNENV (Plan 5): the map edits follow the rooms as they load.
    WORLDFX_Update();

    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    const D2EnvProfileStrc *pProfile;
    int32_t nLevelId;
    BOOL bWeatherOn;
    int32_t bMuddy;
    int32_t bViewPerspective;
    uint32_t dwFrameCount;
    D2SeedStrc *pSeed;
    float fIntensityScale;
    float fStep;
    D2ClientEnvParticleStrc *pParticle;
    int32_t nSlot;
    int32_t nDriftX;
    int32_t nDriftY;
    int32_t nGroundY;
    int32_t nLingerFrames;
    double fSway;
    int32_t nParticleX;
    int32_t nScreenWidth;
    D2ClientEnvSplashStrc *pSplash;
    int32_t nSplashSlot;
    int32_t nDelayLeft;
    int32_t nNextFrame;
    uint32_t eRainState;
    uint32_t nPhaseLeft;
    uint32_t nNextTargetCount;
    int32_t nStyle;

    pPlayer = CUNIT_GetPlayer();
    nSlot = 0;
    bWeatherOn = 0;
    bMuddy = 0;

    if (pPlayer)
    {
        pRoom = D2COMMON_UNITS_GetRoom(pPlayer);
        nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);
        bWeatherOn = ENVPROFILE_GetLevel(nLevelId) != nullptr;
        bMuddy = D2COMMON_DATATBLS_GetMudFromLevelsTxt(nLevelId) != 0;
    }

    //  The edge: the pools are emptied on the frame the level stops having weather, not while it has none.
    if (!pPlayer || !bWeatherOn)
    {
        if (gbEnvWasRaining)
        {
            if (ghEnvParticles->nUsedCount)
                FOG_DATAARRAYS_Reset(ghEnvParticles);
            if (ghEnvSplashes->nUsedCount)
                FOG_DATAARRAYS_Reset(ghEnvSplashes);
        }
    }

    if (!bMuddy && gbEnvWasMuddy && ghEnvBubbles->nUsedCount)
        FOG_DATAARRAYS_Reset(ghEnvBubbles);

    gbEnvWasRaining = bWeatherOn;
    gbEnvWasMuddy = bMuddy;

    dwFrameCount = GAME_GetFrameCount();

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
    {
        FOG_DisplayAssert("hCtrlUnit", szSourceFile, 1349);
        exit(-1);
    }

    pSeed = &pPlayer->pSeed;

    //  Everything below runs at most once per frame.
    if (dwFrameCount <= gnEnvLastWeatherFrame)
        return;

    gnEnvLastWeatherFrame = dwFrameCount;

    ENV_UpdateAtmosphere(bWeatherOn);

    if (!bWeatherOn)
    {
        gflWeatherParticleIntensity = 0.0f;
        if (bMuddy)
            ENV_UpdateBubbles();
        return;
    }

    pProfile = gpEnvProfile;
    nStyle = pProfile ? pProfile->nStyle : ENVSTYLE_NONE;

    if (ghEnvParticles->nUsedCount)
    {
        if (nStyle == ENVSTYLE_FLAKE)
        {
            //  Wind-driven: the scale follows the wind's own cosine, floored at a quarter so a crosswind never stops the fall entirely.
            fIntensityScale = (float)fabs(FOG_10083_Cos_LUT(gnEnvWind));
            if (fIntensityScale < gfQuarter)
                fIntensityScale = 0.25f;
        }
        else if (nStyle == ENVSTYLE_STREAK)
        {
            fIntensityScale = (float)(gflWeatherParticleIntensity * (double)gfWeatherSmoothNew + (double)gfWeatherSmoothOld);
        }
        else
        {
            fIntensityScale = 1.0f;
        }

        pParticle = (D2ClientEnvParticleStrc *)ghEnvParticles->pSlots;

        if (ghEnvParticles->nHighWater >= 0)
        {
            do
            {
                if (pParticle->wInUse)
                {
                    fStep = (float)(int32_t)(int64_t)((double)pParticle->nSpeed * fIntensityScale);
                    nDriftX = (int32_t)(int64_t)(FOG_10083_Cos_LUT(gnEnvWind) * fStep);
                    nDriftY = (int32_t)(int64_t)(FOG_10084_Sin_LUT(gnEnvWind) * fStep);

                    nGroundY = pParticle->nGroundY;
                    nDriftY = nDriftY - gnViewScrollDeltaY + pParticle->nY;
                    pParticle->nY = nDriftY;
                    if (nDriftY > nGroundY)
                        pParticle->bLanded = 1;

                    if (pParticle->bLanded)
                    {
                        nLingerFrames = pParticle->nLingerFrames;
                        if (nLingerFrames)
                        {
                            nDriftX = 0;
                            pParticle->nSpeed = 0;
                            pParticle->nLingerFrames = nLingerFrames - 1;
                        }
                        else
                        {
                            FOG_DATAARRAYS_FreeSlot(ghEnvParticles, nSlot << 16);
                            if (ghEnvParticles->nUsedCount < gnEnvTargetParticleCount)
                                ENV_SpawnParticle(pSeed);
                        }
                    }
                    else if (pParticle->nY < -24)
                    {
                        //  Risen off the top of the screen: an ember or a mote blown upward.
                        FOG_DATAARRAYS_FreeSlot(ghEnvParticles, nSlot << 16);
                        if (ghEnvParticles->nUsedCount < gnEnvTargetParticleCount)
                            ENV_SpawnParticle(pSeed);
                    }

                    //  The slot may have been freed just above, so this is a re-test and not a redundant one.
                    if (pParticle->wInUse)
                    {
                        if (pProfile && nStyle != ENVSTYLE_STREAK && pProfile->nSway && !pParticle->bLanded)
                        {
                            //  The sway: the phase advances once per frame for the whole field, scaled into the 512-entry sine table.
                            fSway = FOG_10084_Sin_LUT(((uint16_t)pParticle->nSwayPhase + (uint16_t)((gnEnvParticleSwayPhase << 9) / 0x19u)) & 0x1FF);
                            nDriftX += (int32_t)(int64_t)(fSway * (double)pProfile->nSway);
                        }

                        nParticleX = pParticle->nX - gnViewScrollDeltaX + nDriftX;
                        pParticle->nX = nParticleX;

                        //  Wrap rather than clamp: the field is a torus, so a particle blown off one edge reappears on the other.
                        nScreenWidth = gnScreenWidth;
                        if (nParticleX >= nScreenWidth)
                            pParticle->nX = nParticleX - nScreenWidth;
                        if (pParticle->nX < 0)
                            pParticle->nX = nScreenWidth + pParticle->nX;
                    }
                }

                ++nSlot;
                ++pParticle;
            }
            while (nSlot <= ghEnvParticles->nHighWater);
        }

        ++gnEnvParticleSwayPhase;
    }

    bViewPerspective = D2GFX_CheckPerspective();

    nSplashSlot = 0;
    for (pSplash = (D2ClientEnvSplashStrc *)ghEnvSplashes->pSlots; nSplashSlot <= ghEnvSplashes->nHighWater; ++pSplash, ++nSplashSlot)
    {
        if (!pSplash->wInUse)
            continue;

        if (!bViewPerspective)
        {
            pSplash->nX -= gnViewScrollDeltaX;
            pSplash->nY -= gnViewScrollDeltaY;
        }

        nDelayLeft = pSplash->nFrameDelay - 1;
        pSplash->nFrameDelay = nDelayLeft;
        if (nDelayLeft <= 0)
        {
            nNextFrame = pSplash->nFrame + 1;
            pSplash->nFrameDelay = 2;
            pSplash->nFrame = nNextFrame;
            if (nNextFrame >= gnEnvRainFrameCounts[pSplash->nWhichRain])
                FOG_DATAARRAYS_FreeSlot(ghEnvSplashes, nSplashSlot << 16);
        }
    }

    eRainState = gnEnvRainState;

    //  A forced level is dragged back to state 2 every frame it drifts off it.
    if (gbEnvWeatherForced && gnEnvRainState != 2)
    {
        ENV_SetRainState(2u);
        ENV_UpdateWeatherIntensity(pSeed);
        if (bMuddy)
            ENV_UpdateBubbles();
        return;
    }

    if (!gnEnvPhaseFramesLeft && gbEnvServerWeather)
    {
        //  DYNENV: the server moves the phase on (packet 0x2D); until then the phase holds at its end.
        gnEnvPhaseFramesLeft = 1;
    }
    else if (!gnEnvPhaseFramesLeft)
    {
        eRainState = gnEnvRainState + 1;
        if (gnEnvRainState == 3)
            eRainState = 0;

        gnEnvPhaseFramesTotal = gnEnvPhaseDurationMin[eRainState] + SEED_RollLimitedRandomNumber(pSeed, gnEnvPhaseDurationRange[eRainState]);
        gnEnvPhaseFramesLeft = gnEnvPhaseFramesTotal;

        ENV_SetRainState(eRainState);
    }

    nPhaseLeft = gnEnvPhaseFramesLeft - 1;
    gnEnvPhaseFramesLeft = nPhaseLeft;

    if (eRainState == 1)
    {
        //  Fading in: elapsed over total.
        nNextTargetCount = gnEnvPeakParticleCount * (gnEnvPhaseFramesTotal - nPhaseLeft) / gnEnvPhaseFramesTotal;
        gnEnvTargetParticleCount = nNextTargetCount;
    }
    else if (eRainState == 3)
    {
        //  Fading out: remaining over total.
        nNextTargetCount = nPhaseLeft * gnEnvPeakParticleCount / gnEnvPhaseFramesTotal;
        gnEnvTargetParticleCount = nNextTargetCount;
    }

    //  The intensity the sound and the splashes read, 0..1; the pool may now hold more than the original's 256.
    gflWeatherParticleIntensity = (float)((double)gnEnvTargetParticleCount * gfOneOver256);
    if (gflWeatherParticleIntensity > 1.0f)
        gflWeatherParticleIntensity = 1.0f;
    ENV_UpdateWeatherIntensity(pSeed);

    if (bMuddy)
        ENV_UpdateBubbles();
}

//1.10f: D2Client.0x6FAA8240
//  Draws the lightning flash and fires the thunderclap. gbEnvPlayThunder is set by ENV_TriggerLightningFlash to its parameter and the only
//  caller passes 0: the first time a flash's countdown expires the branch sets it to 1 and plays nothing, and every flash after that plays
//  sound 202 (event_thunder_1) at a rolled volume of 25..74, positioned at a rolled offset of -200..199 on both axes.
//  The flash is a white box over the play area at draw mode 5, but only while gnFramesPerSecond >= 10; below ten frames a second it falls
//  through to the per-particle path instead. SCROLL_GetUiShiftScreen() - 1 selects which half of the screen the lightning is allowed into:
//  0 shrinks the right edge, 1 pushes the left edge in, anything else leaves the full width.
//  DYNENV: "raining" is a LevelEnv.txt row for the player's level; the fog (ENV_DrawFog) is drawn first; a flake profile draws the snow shapes,
//  streak and mote profiles the streak (a mote's size of 1 or 2 makes it a dot).
//  Particles are drawn only when it is raining, the pool is non-empty and D2GFX_CheckLowQuality is false, three ways:
//      snow (gbEnvWeatherIsSnow)   two segments out of gnSnowShapeSegmentOffsets, indexed 4 * nSize .. 4 * nSize + 7 (the table is int[36]:
//                                  eight shapes of four ints plus one pair over)
//      a landed particle           a single-pixel line, start and end the same
//      falling rain                a streak along the wind vector, its length clipped so it never draws past nGroundY, and drawn if either
//                                  end is on screen
void __cdecl ENV_UpdateLightningAndThunder()
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    int32_t nLevelId;
    BOOL bRaining;
    D2SeedStrc *pSeed;
    int32_t hSoundInstance;
    int32_t nThunderX;
    int32_t nXStart;
    int32_t nXEnd;
    int32_t nYEnd;
    int32_t nUiShiftMinus1;
    int32_t nClipLeft;
    int32_t nClipRight;
    int32_t nGroundY;
    D2ClientEnvParticleStrc *pParticle;
    int32_t iSlot;
    int32_t nX;
    int32_t nY;
    uint32_t nShapeIdx;
    int32_t nWindDx;
    int32_t nWindDy;
    int32_t nDeltaToGround;

    pPlayer = CUNIT_GetPlayer();
    bRaining = 0;
    if (pPlayer)
    {
        pRoom = D2COMMON_UNITS_GetRoom(pPlayer);
        nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);
        bRaining = ENVPROFILE_GetLevel(nLevelId) != nullptr;
    }

    //  DYNENV: the fog lies under the particles and the lightning.
    ENV_DrawFog();

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
    {
        FOG_DisplayAssert("hCtrlUnit", szSourceFile, 1393);
        exit(-1);
    }

    pSeed = &pPlayer->pSeed;

    if (gbEnvLightningActive && gnEnvLightningDelay)
    {
        if (!--gnEnvLightningDelay)
        {
            if (gbEnvThunderScheduled)
            {
                gbEnvThunderScheduled = 0;
                gnEnvThunderTimer = SEED_RollLimitedRandomNumberInline(pSeed, 0x5DC) + 500;

                if (gbEnvPlayThunder)
                {
                    hSoundInstance = SOUNDINST_PlaySound(SOUND_EVENT_THUNDER_1, nullptr, (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, 0x32) + 25, 0, 0);

                    if (hSoundInstance)
                    {
                        nThunderX = (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, 0x190);
                        SOUNDINST_SetPosition(hSoundInstance, (int32_t)SEED_RollLimitedRandomNumberInline(pSeed, 0x190) - 200, nThunderX - 200, 0);
                    }
                }
                else
                {
                    //  The first flash after a trigger is silent and arms the next one.
                    gbEnvPlayThunder = 1;
                }
            }
            else
            {
                gnEnvThunderTimer = 3;
                gbEnvThunderScheduled = 1;
                //  DYNENV: the flash lights the land around the player, not only the screen.
                LIGHTFX_FlashAroundPlayer();
            }
        }

        if ((uint32_t)gnFramesPerSecond >= 10)
        {
            nXEnd = gnScreenWidth;
            nXStart = 0;
            nYEnd = gnScreenHeight - 47;

            nUiShiftMinus1 = SCROLL_GetUiShiftScreen() - 1;
            if (!nUiShiftMinus1)
                nXEnd += 2 * (gnScreenWidth / -4);
            else if (nUiShiftMinus1 == 1)
                nXStart = 2 * (gnScreenWidth / 4);

            D2GFX_DrawBox(nXStart, 0, nXEnd, nYEnd, 0xFFu, 5);
            return;
        }
    }

    if (!bRaining || !ghEnvParticles->nUsedCount || D2GFX_CheckLowQuality())
        return;

    nClipRight = gnScreenWidth;
    nGroundY = gnScreenHeight - 47;
    nClipLeft = 0;

    nUiShiftMinus1 = SCROLL_GetUiShiftScreen() - 1;
    if (!nUiShiftMinus1)
        nClipRight = gnScreenWidth + 2 * (gnScreenWidth / -4);
    else if (nUiShiftMinus1 == 1)
        nClipLeft = 2 * (gnScreenWidth / 4);

    iSlot = 0;
    pParticle = (D2ClientEnvParticleStrc *)ghEnvParticles->pSlots;

    if (ghEnvParticles->nHighWater < 0)
        return;

    do
    {
        if (pParticle->wInUse)
        {
            if (gpEnvProfile && gpEnvProfile->nStyle == ENVSTYLE_FLAKE)
            {
                //  Snow: two segments from the shape table.
                nX = pParticle->nX;
                nY = pParticle->nY;
                nShapeIdx = pParticle->nSize;

                if (nX >= nClipLeft && nX < nClipRight && nY >= 0 && nY < nGroundY && nShapeIdx < 8)
                {
                    D2GFX_DrawLine(nX + gnSnowShapeSegmentOffsets[4 * nShapeIdx], nY + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 1], nX + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 2], nY + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 3],
                        pParticle->nColour, pParticle->nTransIndex);
                    D2GFX_DrawLine(nX + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 4], nY + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 5], nX + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 6], nY + gnSnowShapeSegmentOffsets[4 * nShapeIdx + 7],
                        pParticle->nColour, pParticle->nTransIndex);
                }
            }
            else if (pParticle->bLanded)
            {
                //  A landed drop is one pixel: start and end are the same.
                nX = pParticle->nX;
                nY = pParticle->nY;
                if (nX >= nClipLeft && nX < nClipRight && nY >= 0 && nY < nGroundY)
                    D2GFX_DrawLine(nX, nY, nX, nY, pParticle->nColour, pParticle->nTransIndex);
            }
            else
            {
                //  Falling: a streak along the wind, shortened so it stops at the ground rather than crossing it.
                nWindDx = (int32_t)(int64_t)(FOG_10083_Cos_LUT(gnEnvWind) * (double)pParticle->nSize);
                nWindDy = (int32_t)(int64_t)(FOG_10084_Sin_LUT(gnEnvWind) * (double)pParticle->nSize);

                nY = pParticle->nY;
                nDeltaToGround = pParticle->nGroundY - nY;
                if (nWindDy > nDeltaToGround)
                {
                    nWindDx = nWindDx * nDeltaToGround / nWindDy;
                    nWindDy = nDeltaToGround;
                }

                nX = pParticle->nX;

                //  Drawn if either end is inside the play area.
                if ((nX >= nClipLeft && nX < nClipRight && nY >= 0 && nY < nGroundY) || (nX + nWindDx >= nClipLeft && nX + nWindDx < nClipRight && nY + nWindDy >= 0 && nY + nWindDy < nGroundY))
                {
                    D2GFX_DrawLine(nX, pParticle->nY, nX + nWindDx, nY + nWindDy, pParticle->nColour, pParticle->nTransIndex);
                }
            }
        }

        ++iSlot;
        ++pParticle;
    }
    while (iSlot <= ghEnvParticles->nHighWater);
}

//1.10f: D2Client.0x6FAA8690
//  Draws one pool of splashes or bubbles; ENV_DrawSplashesAndBubbles hands over the pool and the matching four-image array.
//  Under perspective a particle is dropped (DATAARRAYS_FreeSlot) when any of four things is true: the position does not project, the projected
//  X falls outside the play area, the projected Y does, or the draw itself returns zero. The flat arm simply skips an off-screen particle and
//  keeps its slot, so an off-screen splash is transient under perspective and persistent without it.
//  pXAdjust starts as a copy of pArray and is then handed to SCALE_AdjustPerspectivePosition as an out-parameter; the array pointer is read back
//  out of it once, as *(pXAdjust + 272) (D2DataArrayStrc::nHighWater, 0x110), before the first call overwrites it. The code here keeps the two apart.
//  SCROLL_GetUiShiftScreen() - 1 narrows the play area and also slides it: nShiftX is added to every X.
void __fastcall ENV_DrawParticleArray(D2DataArrayStrc *pArray, D2CellFileStrc **pImageArray)
{
    int32_t bPerspective;
    int32_t nShiftX;
    int32_t nUiShiftMinus1;
    int32_t nMinX;
    int32_t nMaxX;
    int32_t nMaxY;
    D2ClientEnvSplashStrc *pSlot;
    int32_t nSlot;
    int32_t nXPos;
    int32_t nYPos;
    int32_t pXAdjust;
    int32_t pYAdjust;
    D2GfxDataStrc pData;

    bPerspective = D2GFX_CheckPerspective();

    nShiftX = 0;
    nMinX = 0;
    nMaxX = gnScreenWidth;
    nMaxY = gnScreenHeight - 47;

    nUiShiftMinus1 = SCROLL_GetUiShiftScreen() - 1;
    if (!nUiShiftMinus1)
    {
        nShiftX = gnScreenWidth / -4;
        nMaxX = gnScreenWidth + 2 * (gnScreenWidth / -4);
    }
    else if (nUiShiftMinus1 == 1)
    {
        nShiftX = gnScreenWidth / 4;
        nMinX = 2 * (gnScreenWidth / 4);
    }

    pSlot = (D2ClientEnvSplashStrc *)pArray->pSlots;
    memset(&pData, 0, sizeof(pData));

    if (pArray->nHighWater < 0)
        return;

    nSlot = 0;
    do
    {
        if (pSlot->wInUse)
        {
            if (bPerspective)
            {
                if (!D2GFX_SCALE_CheckPerspectivePosition(pSlot->nX, pSlot->nY))
                {
                    FOG_DATAARRAYS_FreeSlot(pArray, nSlot << 16);
                }
                else
                {
                    D2GFX_SCALE_AdjustPerspectivePosition(pSlot->nX, pSlot->nY, 0, &pXAdjust, &pYAdjust);
                    nXPos = nShiftX + pXAdjust;
                    pXAdjust += nShiftX;

                    if (pXAdjust < nMinX || nXPos >= nMaxX || pYAdjust < 0 || pYAdjust >= nMaxY)
                    {
                        FOG_DATAARRAYS_FreeSlot(pArray, nSlot << 16);
                    }
                    else
                    {
                        pData.pCellFile = pImageArray[pSlot->nWhichRain];
                        pData.nFrame = pSlot->nFrame;
                        //  A draw that reports nothing drawn frees the slot.
                        if (!D2GFX_TEXTURE_CelDraw(&pData, nXPos, pYAdjust, 0xFFFFFFFF, 3, nullptr))
                            FOG_DATAARRAYS_FreeSlot(pArray, nSlot << 16);
                    }
                }
            }
            else
            {
                nYPos = pSlot->nY;
                nXPos = nShiftX + pSlot->nX;
                if (nXPos >= nMinX && nXPos < nMaxX && nYPos >= 0 && nYPos < nMaxY)
                {
                    pData.pCellFile = pImageArray[pSlot->nWhichRain];
                    pData.nFrame = pSlot->nFrame;
                    D2GFX_TEXTURE_CelDraw(&pData, nXPos, nYPos, 0xFFFFFFFF, 3, nullptr);
                }
            }
        }

        ++pSlot;
        ++nSlot;
    }
    while (nSlot <= pArray->nHighWater);
}

//1.10f: D2Client.0x6FAA8830
//  Draws both small pools; each is skipped entirely when empty.
void __cdecl ENV_DrawSplashesAndBubbles()
{
    if (ghEnvSplashes->nUsedCount)
        ENV_DrawParticleArray(ghEnvSplashes, gpEnvRainImages);

    if (ghEnvBubbles->nUsedCount)
        ENV_DrawParticleArray(ghEnvBubbles, gpEnvBubbleImages);
}

//1.10f: D2Client.0x6FAA8870
//  Should the weather's sound loop play. The caller is SOUNDENV_UpdateEnvironment, which plays ENV_GetWeatherSound at a volume that follows
//  ENV_GetWeatherParticleIntensity.
//  DYNENV: the original answered levels.txt Rain, and 0 while it snowed. Here: the player's level has weather and the current profile has a
//  Sound (the Rain rows play the original's rain loop; the snow rows have none, as the original).
BOOL __cdecl ENV_ShouldDrawRain()
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    int32_t nLevelId;

    if (!gpEnvProfile || !gpEnvProfile->nSound)
        return 0;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
        return 0;

    pRoom = D2COMMON_UNITS_GetRoom(pPlayer);
    nLevelId = D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom);
    return ENVPROFILE_GetLevel(nLevelId) != nullptr;
}

//1.10f: D2Client.0x6FAA88B0
//  Returns the weather intensity (one fld and a retn). Called by DFLOOR_DrawRoomFloors and SOUNDENV_UpdateEnvironment.
double __cdecl ENV_GetWeatherParticleIntensity()
{
    return gflWeatherParticleIntensity;
}


//1.10f: D2Client.0x6FAA88C0
//  Stores its argument in gbPlayerRoomLosDraw (mov gbPlayerRoomLosDraw, ecx / retn). The one caller, PLAYER_AdvanceAnimMode, hands it D2Common's
//  DUNGEON_CheckLOSDraw of the local player's room; nothing reads the global.
void __fastcall ENV_SetPlayerRoomLosDraw(int32_t bLosDraw)
{
    gbPlayerRoomLosDraw = bLosDraw;
}

//  ---- DYNENV: the dynamic-environment extensions (not in the original) ------------------------------------------------------------------

//  The original's phase durations, for a level with no profile: {7500, 250, 3000, 125} plus a roll over {7500, 250, 3000, 50}.
static const int32_t gnEnvDefaultPhaseMin[ENV_NUM_RAIN_STATES] = { 7500, 250, 3000, 125 };
static const int32_t gnEnvDefaultPhaseRange[ENV_NUM_RAIN_STATES] = { 7500, 250, 3000, 50 };

static uint8_t ENV_ClampByte(int32_t nValue)
{
    if (nValue < 0)
        return 0;
    if (nValue > 255)
        return 255;
    return (uint8_t)nValue;
}

//  Makes nProfile the current profile. A change of profile, or bForceReset, empties the particle pool, as the original does on a switch
//  between rain and snow. The ramps are built with D2WIN_10034_MixRGB, the palette match the original's ramps use; entry i of a period is
//  its first colour plus Ramp * i / 11 on each channel.
static void ENV_SelectProfile(int32_t nProfile, int32_t bForceReset)
{
    const D2EnvProfileStrc *pProfile;
    int32_t nPeriod;
    int32_t i;
    int32_t nStep;

    pProfile = ENVPROFILE_Get(nProfile);
    if (!pProfile)
        nProfile = -1;

    if (nProfile != gnEnvProfileIndex || bForceReset)
        ENV_ResetParticlePool();

    gnEnvProfileIndex = nProfile;
    gpEnvProfile = pProfile;
    gbEnvWeatherIsSnow = pProfile && pProfile->nStyle == ENVSTYLE_FLAKE;

    for (i = 0; i < ENV_NUM_RAIN_STATES; ++i)
    {
        gnEnvPhaseDurationMin[i] = pProfile ? pProfile->nPhaseMin[i] : gnEnvDefaultPhaseMin[i];
        gnEnvPhaseDurationRange[i] = pProfile ? pProfile->nPhaseRange[i] : gnEnvDefaultPhaseRange[i];
    }

    if (!pProfile)
        return;

    for (nPeriod = 0; nPeriod < ENV_NUM_PERIODS; ++nPeriod)
    {
        for (i = 0; i < ENV_RAMP_SIZE; ++i)
        {
            nStep = pProfile->nRamp[nPeriod] * i / (ENV_RAMP_SIZE - 1);
            gEnvRamp[nPeriod][i] = D2WIN_10034_MixRGB(ENV_ClampByte(pProfile->nRampRGB[nPeriod][0] + nStep),
                                                      ENV_ClampByte(pProfile->nRampRGB[nPeriod][1] + nStep),
                                                      ENV_ClampByte(pProfile->nRampRGB[nPeriod][2] + nStep));
        }
    }
}

//  The peak particle count of a shower: CountMin + roll(CountRange + 1), at most the pool.
static uint32_t ENV_RollPeakParticleCount(D2SeedStrc *pSeed)
{
    int32_t nCount;

    if (!gpEnvProfile || gpEnvProfile->nStyle == ENVSTYLE_NONE)
        return 0;

    nCount = gpEnvProfile->nCountMin + SEED_RollLimitedRandomNumber(pSeed, gpEnvProfile->nCountRange + 1);
    if (nCount < 0)
        nCount = 0;
    if (nCount > ENV_MAX_PARTICLES)
        nCount = ENV_MAX_PARTICLES;
    return (uint32_t)nCount;
}

//  The act's period of day as a ramp index: 0 day, 1 and 3 (dawn and dusk) twilight, 2 night.
static int32_t ENV_GetPeriodIndex()
{
    switch (D2COMMON_ENVIRONMENT_GetPeriodOfDayFromAct(gpAct, nullptr))
    {
    case 1:
    case 3:
        return ENV_PERIOD_TWILIGHT;
    case 2:
        return ENV_PERIOD_NIGHT;
    default:
        return ENV_PERIOD_DAY;
    }
}

//  Moves fCurrent toward fTarget by at most fStep.
static float ENV_Approach(float fCurrent, float fTarget, float fStep)
{
    if (fCurrent < fTarget)
        return (fCurrent + fStep > fTarget) ? fTarget : fCurrent + fStep;
    return (fCurrent - fStep < fTarget) ? fTarget : fCurrent - fStep;
}

//  Once per frame: the weather's strength from the phase machine, then the tint and the fog eased toward that strength of the profile's,
//  over its TintBlend frames (150 with no profile). The fog's colour follows within a few frames; its top share switches with the profile.
//  Also counts the level fade down.
static void ENV_UpdateAtmosphere(BOOL bWeatherOn)
{
    const D2EnvProfileStrc *pProfile;
    float fStrength;
    float fTarget[4];
    float fFogTarget;
    float fRate;
    int32_t i;

    pProfile = bWeatherOn ? gpEnvProfile : nullptr;

    fStrength = 0.0f;
    if (pProfile)
    {
        if (gbEnvWeatherForced)
        {
            fStrength = 1.0f;
        }
        else if (gnEnvPhaseFramesTotal)
        {
            switch (gnEnvRainState)
            {
            case 1:
                fStrength = (float)(gnEnvPhaseFramesTotal - gnEnvPhaseFramesLeft) / (float)gnEnvPhaseFramesTotal;
                break;
            case 2:
                fStrength = 1.0f;
                break;
            case 3:
                fStrength = (float)gnEnvPhaseFramesLeft / (float)gnEnvPhaseFramesTotal;
                break;
            default:
                break;
            }
        }
    }
    gflEnvPhaseStrength = fStrength;

    if (pProfile)
    {
        for (i = 0; i < 3; ++i)
            fTarget[i] = 1.0f + ((float)pProfile->nTintRGB[i] / 255.0f - 1.0f) * fStrength;
        fTarget[3] = 1.0f + ((float)pProfile->nTintIntensity / 100.0f - 1.0f) * fStrength;
        fFogTarget = (float)pProfile->nFogAlpha * fStrength;
        fRate = 1.0f / (float)pProfile->nTintBlend;

        if (pProfile->nFogAlpha)
        {
            for (i = 0; i < 3; ++i)
                gflEnvFogRGB[i] += ((float)pProfile->nFogRGB[i] - gflEnvFogRGB[i]) * 0.05f;
            gnEnvFogTop = pProfile->nFogTop;
        }
    }
    else
    {
        fTarget[0] = fTarget[1] = fTarget[2] = fTarget[3] = 1.0f;
        fFogTarget = 0.0f;
        fRate = 1.0f / 150.0f;
    }

    for (i = 0; i < 4; ++i)
        gflEnvTint[i] = ENV_Approach(gflEnvTint[i], fTarget[i], fRate);
    gflEnvFogAlpha = ENV_Approach(gflEnvFogAlpha, fFogTarget, fRate * 255.0f);

    if (gnEnvFadeFramesLeft > 0)
        --gnEnvFadeFramesLeft;
}

//  The colour argument of D2GFX_DrawBoxAlpha. The renderers take a 0x00RRGGBB colour here (the one caller in the original passes 0, black);
//  if a renderer shows the fog in the wrong hue, this is the one place to change.
static uint32_t ENV_PackBoxColour(int32_t nRed, int32_t nGreen, int32_t nBlue)
{
    return ((uint32_t)ENV_ClampByte(nRed) << 16) | ((uint32_t)ENV_ClampByte(nGreen) << 8) | (uint32_t)ENV_ClampByte(nBlue);
}

//  Is the renderer one that blends D2GFX_DrawBoxAlpha (Glide, OpenGL, Direct3D)? The fog is drawn only there.
static int32_t ENV_CanBlendBoxes()
{
    int32_t eDisplayType;

    eDisplayType = D2GFX_GetDisplayType();
    return eDisplayType == DISPLAYTYPE_GLIDE || eDisplayType == DISPLAYTYPE_OPENGL || eDisplayType == DISPLAYTYPE_DIRECT3D;
}

//  The play area's horizontal extent, narrowed when a panel covers half the screen, as the original's weather drawing narrows it.
static void ENV_GetPlayArea(int32_t *pnLeft, int32_t *pnRight, int32_t *pnBottom)
{
    int32_t nUiShiftMinus1;

    *pnLeft = 0;
    *pnRight = gnScreenWidth;
    *pnBottom = gnScreenHeight - 47;

    nUiShiftMinus1 = SCROLL_GetUiShiftScreen() - 1;
    if (!nUiShiftMinus1)
        *pnRight = gnScreenWidth + 2 * (gnScreenWidth / -4);
    else if (nUiShiftMinus1 == 1)
        *pnLeft = 2 * (gnScreenWidth / 4);
}

//  The fog: ENV_FOG_BANDS horizontal bands over the play area, the alpha running from FogTop percent of the fog's at the top to all of it at
//  the bottom, so a haze can thicken toward the horizon (FogTop above 100) or settle on the ground (below).
static void ENV_DrawFog()
{
    enum { ENV_FOG_BANDS = 8 };
    int32_t nLeft;
    int32_t nRight;
    int32_t nBottom;
    int32_t nBand;
    int32_t nTop;
    int32_t nY0;
    int32_t nY1;
    int32_t nAlpha;
    uint32_t dwColour;

    if (gflEnvFogAlpha < 1.0f || !ENV_CanBlendBoxes())
        return;

    ENV_GetPlayArea(&nLeft, &nRight, &nBottom);
    dwColour = ENV_PackBoxColour((int32_t)gflEnvFogRGB[0], (int32_t)gflEnvFogRGB[1], (int32_t)gflEnvFogRGB[2]);
    nTop = gnEnvFogTop;

    for (nBand = 0; nBand < ENV_FOG_BANDS; ++nBand)
    {
        nY0 = nBottom * nBand / ENV_FOG_BANDS;
        nY1 = nBottom * (nBand + 1) / ENV_FOG_BANDS;
        nAlpha = (int32_t)(gflEnvFogAlpha * (float)(nTop + (100 - nTop) * nBand / (ENV_FOG_BANDS - 1)) / 100.0f);
        if (nAlpha <= 0)
            continue;
        D2GFX_DrawBoxAlpha(nLeft, nY0, nRight, nY1, dwColour, ENV_ClampByte(nAlpha));
    }
}

void __cdecl ENV_DrawLevelFade()
{
    int32_t nLeft;
    int32_t nRight;
    int32_t nBottom;

    if (gnEnvFadeFramesLeft <= 0 || gnEnvFadeFramesTotal <= 0)
        return;

    ENV_GetPlayArea(&nLeft, &nRight, &nBottom);
    D2GFX_DrawBoxAlpha(nLeft, 0, nRight, nBottom, 0, ENV_ClampByte(255 * gnEnvFadeFramesLeft / gnEnvFadeFramesTotal));
}

D2C_Sounds __cdecl ENV_GetWeatherSound()
{
    if (!ENV_ShouldDrawRain())
        return SOUND_NONE;
    return (D2C_Sounds)gpEnvProfile->nSound;
}

double __cdecl ENV_GetSplashIntensity()
{
    if (!gpEnvProfile || !gpEnvProfile->bSplashes)
        return 0.0;
    return gflWeatherParticleIntensity;
}

void __fastcall ENV_ModulateLight(int32_t *pnIntensity, uint8_t *pnRed, uint8_t *pnGreen, uint8_t *pnBlue)
{
    //  DYNENV (Plan 3): outdoors at night the ambient light also falls to the level's NightScale (LIGHTFX_GetNightScale).
    const float flNight = LIGHTFX_GetNightScale();

    if (gflEnvTint[0] == 1.0f && gflEnvTint[1] == 1.0f && gflEnvTint[2] == 1.0f && gflEnvTint[3] == 1.0f && flNight == 1.0f)
        return;

    *pnRed = ENV_ClampByte((int32_t)((float)*pnRed * gflEnvTint[0]));
    *pnGreen = ENV_ClampByte((int32_t)((float)*pnGreen * gflEnvTint[1]));
    *pnBlue = ENV_ClampByte((int32_t)((float)*pnBlue * gflEnvTint[2]));
    if (pnIntensity)
        *pnIntensity = ENV_ClampByte((int32_t)((float)*pnIntensity * gflEnvTint[3] * flNight));
}

void __fastcall ENV_GetActLight(int32_t *pnIntensity, uint8_t *pnRed, uint8_t *pnGreen, uint8_t *pnBlue)
{
    D2COMMON_ENVIRONMENT_GetLightColorFromAct(gpAct, pnRed, pnGreen, pnBlue);
    *pnIntensity = D2COMMON_ENVIRONMENT_GetIntensityFromAct(gpAct);
    ENV_ModulateLight(pnIntensity, pnRed, pnGreen, pnBlue);
}

//  ---- DYNENV: the server's weather (packets 0x2D and 0x2E) -------------------------------------------------------------------------------

//  Puts the server's state into the phase machine for the player's level nLevelId: the profile was chosen by ENV_ResetWeather. Entering a
//  state goes through ENV_SetRainState (which, with gbEnvServerWeather set, does not re-roll the profile); the frames come from the server.
static void ENV_ApplyServerWeather(int32_t nLevelId)
{
    D2UnitStrc *pPlayer;
    uint32_t eState;

    pPlayer = CUNIT_GetPlayer();
    if (!pPlayer)
        return;

    if (gnEnvServerLevelId != nLevelId || !gpEnvProfile)
    {
        gbEnvWeatherForced = 0;
        if (gnEnvRainState)
            ENV_SetRainState(0);
        gnEnvTargetParticleCount = 0;
        gnEnvPhaseFramesTotal = 1;
        gnEnvPhaseFramesLeft = 1;
        return;
    }

    eState = gnEnvServerState & 3;
    gbEnvWeatherForced = gbEnvServerForced ? 1 : 0;

    if (eState != gnEnvRainState || gbEnvWeatherForced)
    {
        //  Skipping into state 2 or 3 needs a peak to hold or fade from: state 1 is where ENV_SetRainState draws it.
        if (eState >= 2 && gnEnvRainState != 1 && gnEnvRainState != 2)
            gnEnvPeakParticleCount = ENV_RollPeakParticleCount(&pPlayer->pSeed);
        ENV_SetRainState(eState);
    }

    gnEnvPhaseFramesTotal = gnEnvServerFramesTotal > 0 ? (uint32_t)gnEnvServerFramesTotal : 1;
    gnEnvPhaseFramesLeft = gnEnvServerFramesLeft > 0 ? (uint32_t)gnEnvServerFramesLeft : 1;
    if (gnEnvPhaseFramesLeft > gnEnvPhaseFramesTotal)
        gnEnvPhaseFramesLeft = gnEnvPhaseFramesTotal;
}

//  Packet 0x2D: the weather of a level, sent when the player's level or its weather changes. Applied at once when it is the level the
//  client already shows; otherwise kept for ENV_ResetWeather on the level change that is still to come.
void __fastcall SCMD_HandleSrv2D_Weather(D2EnvPacketSrv2DStrc *pPacket)
{
    char szProfile[sizeof(pPacket->szProfile) + 1];
    D2ActiveRoomStrc *pRoom;
    int32_t nProfile;

    memcpy(szProfile, pPacket->szProfile, sizeof(pPacket->szProfile));
    szProfile[sizeof(pPacket->szProfile)] = '\0';
    nProfile = ENVPROFILE_FindByName(szProfile);

    gbEnvServerWeather = 1;
    gnEnvServerLevelId = pPacket->nLevelId;
    gnEnvServerProfile = nProfile;
    gnEnvServerState = nProfile >= 0 ? pPacket->nState : 0;
    gnEnvServerFramesLeft = pPacket->nFramesLeft;
    gnEnvServerFramesTotal = pPacket->nFramesTotal;
    gbEnvServerForced = nProfile >= 0 && pPacket->bForced;

    pRoom = CUNIT_GetPlayerRoom();
    if (!pRoom || D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom) != gnEnvServerLevelId || gnEnvLevelId != gnEnvServerLevelId)
        return;

    if (nProfile != gnEnvProfileIndex)
        ENV_SelectProfile(nProfile, 0);
    ENV_ApplyServerWeather(gnEnvServerLevelId);
}

//  Packet 0x2E: a strike in the player's level. A flash with its thunder, and the strike's missile, a visual only: the server dealt the damage.
void __fastcall SCMD_HandleSrv2E_WeatherStrike(D2EnvPacketSrv2EStrc *pPacket)
{
    D2UnitStrc *pPlayer;
    D2ActiveRoomStrc *pRoom;
    D2MissileStrc tParams;

    pPlayer = CUNIT_GetPlayer();
    pRoom = CUNIT_GetPlayerRoom();
    if (!pPlayer || !pRoom || D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom) != pPacket->nLevelId)
        return;

    if (pPacket->nFlags & 1)
        ENV_TriggerLightningFlash(1);

    //  DYNENV (Plan 3): the strike lights the ground where it lands.
    LIGHTFX_AddFlash(pPacket->nX, pPacket->nY, 10, 255, 200, 215, 255);

    if (pPacket->nMissileId == 0xFFFF)
        return;

    memset(&tParams, 0, sizeof(tParams));
    tParams.dwFlags = MISSILESPAWN_STARTPOS | MISSILESPAWN_TARGETOFFSET;
    tParams.pOwner = pPlayer;
    tParams.nSkill = 0;
    tParams.nSkillLevel = 1;
    tParams.nMissile = pPacket->nMissileId;
    tParams.nX = pPacket->nX;
    tParams.nY = pPacket->nY;
    tParams.nTargetX = 0;
    tParams.nTargetY = 1;
    MISSILE_ClientSpawn(&tParams);
}
