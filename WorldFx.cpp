//  DYNENV (Plan 5): the client's side of D2MOO's map edits. See WorldFx.h.
#include "DLLmain.h"
#include "D2Client.h"
#include "Game.h"
#include "WorldFx.h"

namespace
{

enum
{
    kMaxEdits = 64,
    kMaxEditSize = 16,
    kUpdateInterval = 4,                        //  frames between passes over the loaded rooms
};

struct D2WorldFxEditStrc
{
    BOOL bUsed;
    uint8_t nAction;
    int32_t nLevelId;
    int32_t nX;
    int32_t nY;
    int32_t nSizeX;
    int32_t nSizeY;
    uint16_t nMask;
    uint8_t pTaken[kMaxEditSize * kMaxEditSize];
    uint16_t pChanged[kMaxEditSize * kMaxEditSize];
};

D2WorldFxEditStrc gWorldFxEdits[kMaxEdits];
uint32_t gnWorldFxFrame;

//  D2Client imports no D2Common function that sets or clears the bits of a single subtile, so these two are looked up by ordinal.
typedef void(__stdcall *COLLISIONMASKFN)(D2ActiveRoomStrc *pRoom, int nX, int nY, unsigned int nSizeX, unsigned int nSizeY, uint16_t nMask);
COLLISIONMASKFN gpfnSetMaskWithSizeXY;          //  #10129
COLLISIONMASKFN gpfnResetMaskWithSizeXY;        //  #10125
BOOL gbWorldFxLookedUp;

BOOL WORLDFX_LookUpFunctions()
{
    if (!gbWorldFxLookedUp)
    {
        gbWorldFxLookedUp = TRUE;
        HMODULE hD2Common = GetModuleHandleA("D2Common.dll");
        if (hD2Common)
        {
            gpfnSetMaskWithSizeXY = (COLLISIONMASKFN)GetProcAddress(hD2Common, MAKEINTRESOURCEA(10129));
            gpfnResetMaskWithSizeXY = (COLLISIONMASKFN)GetProcAddress(hD2Common, MAKEINTRESOURCEA(10125));
        }
    }
    return gpfnSetMaskWithSizeXY && gpfnResetMaskWithSizeXY;
}

void WORLDFX_SetBits(D2WorldFxEditStrc *pEdit, D2ActiveRoomStrc *pRoom, int nX, int nY, uint16_t nBits, BOOL bApply)
{
    //  Applying a block sets the bits and applying an opening clears them; undoing does the opposite.
    const BOOL bSet = (pEdit->nAction == 1) == (bApply != FALSE);
    if (bSet)
        gpfnSetMaskWithSizeXY(pRoom, nX, nY, 1, 1, nBits);
    else
        gpfnResetMaskWithSizeXY(pRoom, nX, nY, 1, 1, nBits);
}

void WORLDFX_Apply(D2WorldFxEditStrc *pEdit, BOOL bApply)
{
    if (!gpAct || !WORLDFX_LookUpFunctions())
        return;

    for (int32_t y = 0; y < pEdit->nSizeY; ++y)
    {
        for (int32_t x = 0; x < pEdit->nSizeX; ++x)
        {
            const int32_t nCell = y * kMaxEditSize + x;
            const int32_t nX = pEdit->nX + x;
            const int32_t nY = pEdit->nY + y;
            D2ActiveRoomStrc *pRoom = D2COMMON_DUNGEON_FindRoomBySubtileCoordinates(gpAct, nX, nY);
            if (!pRoom || D2COMMON_DUNGEON_GetLevelIdFromRoom(pRoom) != pEdit->nLevelId)
                continue;

            if (!bApply)
            {
                if (pEdit->pTaken[nCell] && pEdit->pChanged[nCell])
                    WORLDFX_SetBits(pEdit, pRoom, nX, nY, pEdit->pChanged[nCell], FALSE);
                continue;
            }

            if (!pEdit->pTaken[nCell])
            {
                const uint16_t nCurrent = D2COMMON_COLLISION_CheckMaskWithSizeXY(pRoom, nX, nY, 1, 1, 0xFFFF);
                pEdit->pChanged[nCell] = pEdit->nAction == 1 ? (uint16_t)(pEdit->nMask & ~nCurrent) : (uint16_t)(pEdit->nMask & nCurrent);
                pEdit->pTaken[nCell] = 1;
            }
            if (pEdit->pChanged[nCell])
                WORLDFX_SetBits(pEdit, pRoom, nX, nY, pEdit->pChanged[nCell], TRUE);
        }
    }
}

}

void __cdecl WORLDFX_Update()
{
    if (++gnWorldFxFrame % kUpdateInterval)
        return;

    //  Every pass, so that rooms that load later get the edit too; subtiles that already hold it change nothing.
    for (D2WorldFxEditStrc &edit : gWorldFxEdits)
    {
        if (edit.bUsed)
            WORLDFX_Apply(&edit, TRUE);
    }
}

void __cdecl WORLDFX_Reset()
{
    memset(gWorldFxEdits, 0, sizeof(gWorldFxEdits));
}

//  Packet 0x2F: a map edit of the player's level begins (block, open) or ends (undo).
void __fastcall SCMD_HandleSrv2F_MapEdit(D2WorldPacketSrv2FStrc *pPacket)
{
    if (pPacket->nEditId >= kMaxEdits)
        return;

    D2WorldFxEditStrc *pEdit = &gWorldFxEdits[pPacket->nEditId];
    const int32_t nSizeX = pPacket->nSizeX < kMaxEditSize ? pPacket->nSizeX : kMaxEditSize;
    const int32_t nSizeY = pPacket->nSizeY < kMaxEditSize ? pPacket->nSizeY : kMaxEditSize;

    //  The same edit again changes nothing; anything else first undoes what the slot holds.
    if (pEdit->bUsed && pEdit->nAction == pPacket->nAction && pEdit->nLevelId == pPacket->nLevelId && pEdit->nX == pPacket->nX
        && pEdit->nY == pPacket->nY && pEdit->nSizeX == nSizeX && pEdit->nSizeY == nSizeY && pEdit->nMask == pPacket->nMask)
        return;
    if (pEdit->bUsed)
        WORLDFX_Apply(pEdit, FALSE);
    memset(pEdit, 0, sizeof(*pEdit));

    if (pPacket->nAction != 1 && pPacket->nAction != 2)
        return;

    pEdit->bUsed = TRUE;
    pEdit->nAction = pPacket->nAction;
    pEdit->nLevelId = pPacket->nLevelId;
    pEdit->nX = pPacket->nX;
    pEdit->nY = pPacket->nY;
    pEdit->nSizeX = nSizeX;
    pEdit->nSizeY = nSizeY;
    pEdit->nMask = pPacket->nMask;
    WORLDFX_Apply(pEdit, TRUE);
}
