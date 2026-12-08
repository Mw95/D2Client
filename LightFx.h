//  LightFx.h -- DYNENV (Plan 3): richer lighting, not in the original game.
//      LightSources.txt   per-owner overrides of a light's radius, colour and intensity, and its flicker and pulse
//      lightning          a short world light at a strike and around the player on a weather flash
//      night              outdoor ambient light scaled down at night (EnvLevelLight.txt NightScale)
//      smoothing          a 3x3 blur of the 48x48 light grid on the Glide, OpenGL and Direct3D renderers
//  Include it after D2Client.h.
#pragma once

//  Loads LightSources.txt and EnvLevelLight.txt (or the compiled-in copies); called by DLIGHTMAP_Init.
void LIGHTFX_Load();

//  Replaces the radius (subtiles), intensity and colour of a new light by its owner's LightSources.txt row, if it has one. nUnitType is
//  UNIT_MISSILE, UNIT_OBJECT or UNIT_MONSTER and nClassId the row of missiles.txt, objects.txt or monstats.txt.
void LIGHTFX_OverrideLight(int32_t nUnitType, int32_t nClassId, int32_t *pnRadius, uint8_t *pnIntensity, uint8_t *pnRed, uint8_t *pnGreen, uint8_t *pnBlue);
//  Animates a light created for that owner when its row has a flicker or a pulse. A NULL light is ignored.
void LIGHTFX_AttachLight(D2ClientLightStrc *pLight, int32_t nUnitType, int32_t nClassId);
//  DLIGHTMAP_AddLight, with LIGHTFX_OverrideLight before and LIGHTFX_AttachLight after.
D2ClientLightStrc *LIGHTFX_AddLight(D2UnitStrc *pUnit, int32_t nType, int32_t nRadiusSubtiles, uint8_t nIntensity, uint8_t nRed, uint8_t nGreen, uint8_t nBlue, int32_t nUnitType, int32_t nClassId);
//  Forgets a light that is being freed (DLIGHTMAP_RemoveLight, DLIGHTMAP_FreeAll with NULL for all).
void LIGHTFX_DetachLight(D2ClientLightStrc *pLight);

//  A light at a world subtile that does not follow a unit and shrinks away one subtile per frame from nRadius (at most 18).
void LIGHTFX_AddFlash(int32_t nSubtileX, int32_t nSubtileY, int32_t nRadius, uint8_t nIntensity, uint8_t nRed, uint8_t nGreen, uint8_t nBlue);
//  The weather's lightning flash lights the land around the player.
void LIGHTFX_FlashAroundPlayer();

//  Once per frame, before the lights are applied: the flicker and pulse, and the night factor.
void LIGHTFX_UpdateFrame();
//  After the lights are applied: smooths the light grid where the renderer can show it.
void LIGHTFX_SmoothGrid();

//  The share of ambient light left by the night for the player's level, 1 by day or indoors; eased over about four seconds.
float LIGHTFX_GetNightScale();
