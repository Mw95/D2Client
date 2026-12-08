#pragma once

//  DYNENV (Plan 5): the client's side of D2MOO's map edits (MapEdits.txt).
//
//  The server sends each edit of the player's level in packet 0x2F: a rectangle of subtiles whose collision bits Mask are set (block) or
//  cleared (open), or the undoing of an edit. The client keeps up to 64 edits and applies them to its rooms as they load, the same way
//  as the server: for each subtile it records once which bits the edit really changes (those the map does not have, or has), and undoing
//  restores exactly those. With the server's collision the client's paths, and its prediction of where the player can walk, stay right.

#include "D2Structs.h"

#pragma pack(push, 1)
struct D2WorldPacketSrv2FStrc                   //  size 0x0E; D2MOO's D2GSPacketSrv2F
{
    uint8_t nHeader;                            //  0x00  0x2F
    uint8_t nAction;                            //  0x01  0: undo, 1: block, 2: open
    uint8_t nEditId;                            //  0x02  0-63
    uint8_t nSizeX;                             //  0x03
    uint16_t nLevelId;                          //  0x04
    uint16_t nX;                                //  0x06  top-left subtile
    uint16_t nY;                                //  0x08
    uint16_t nMask;                             //  0x0A
    uint8_t nSizeY;                             //  0x0C
    uint8_t nPad;                               //  0x0D
};
#pragma pack(pop)

static_assert(sizeof(D2WorldPacketSrv2FStrc) == 0x0E, "gSCmdTable's size for 0x2F");

//  Once per frame, from ENV_UpdateWeather.
void __cdecl WORLDFX_Update();
//  Forgets every edit: the act's rooms are gone.
void __cdecl WORLDFX_Reset();
