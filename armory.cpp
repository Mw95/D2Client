#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "armory.h"

//  armory.cpp -- the client half of the armory (see armory.h): the 0x65 sender, the 0x12 handler and the client's copy of the slots.
//  Not part of the original game; compiled only with D2_ARMORY.

#ifdef D2_ARMORY

#include <cstring>

//  Forget everything the server told us. Called when a game starts: the slots belong to the character in the game.
void __fastcall ARMORY_ResetClientState()
{
    memset(gaArmorySlots, 0, sizeof(gaArmorySlots));
    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
    {
        for (uint16_t &nClassId : gaArmorySlots[nSlot].nItemClassIds)
            nClassId = ARMORY_NO_ITEM;
    }
    memset(&gArmoryLastResult, 0, sizeof(gArmoryLastResult));
    gbArmoryStateReceived = 0;
}

//  Send packet 0x65. szName is read for ARMORY_CMD_SAVE and ARMORY_CMD_RENAME and may be NULL otherwise.
//  MSG_SendPacketToServer drops a packet identical to the last one sent within 200 ms: a double click on a button sends one command.
void __fastcall ARMORY_SendCommand(D2ArmoryCommand nCommand, int32_t nSlot, const char *szName)
{
    D2ArmoryPacketClt65 tPacket = {};
    tPacket.nHeader = ARMORY_CLIENT_PACKET;
    tPacket.nCommand = nCommand;
    tPacket.nSlot = (uint8_t)nSlot;
    if (szName)
    {
        strncpy(tPacket.szName, szName, ARMORY_NAME_LENGTH - 1);
        tPacket.szName[ARMORY_NAME_LENGTH - 1] = '\0';
    }
    MSG_SendPacketToServer((uint8_t *)&tPacket, sizeof(tPacket));
}

static void ARMORY_HandleResult(const D2ArmoryPacketSrv12 *pPacket);

//  Server packet 0x12, row 0x12 of gSCmdTable. The router has checked the size (26) already.
void __fastcall ARMORY_HandleSrv12(uint8_t *pPacket)
{
    const D2ArmoryPacketSrv12 *pArmory = (const D2ArmoryPacketSrv12 *)pPacket;
    if (pArmory->nType == ARMORY_SRV_RESULT)
    {
        ARMORY_HandleResult(pArmory);
        return;
    }

    if (pArmory->nSlot >= ARMORY_SLOT_COUNT)
        return;

    D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[pArmory->nSlot];
    switch (pArmory->nType)
    {
    case ARMORY_SRV_SLOT_HEADER:
        pSlot->bUsed = pArmory->tHeader.bUsed;
        memcpy(pSlot->szName, pArmory->tHeader.szName, ARMORY_NAME_LENGTH);
        pSlot->szName[ARMORY_NAME_LENGTH - 1] = '\0';
        memcpy(pSlot->nStatPoints, pArmory->tHeader.nStatPoints, sizeof(pSlot->nStatPoints));
        gbArmoryStateReceived = 1;
        break;

    case ARMORY_SRV_SLOT_ITEMS:
    {
        constexpr int32_t nTotal = ARMORY_PLAYER_LOCS + ARMORY_MERC_LOCS;
        const int32_t nFirst = pArmory->tItems.nPart * ARMORY_ITEMS_PER_PACKET;
        for (int32_t i = 0; i < ARMORY_ITEMS_PER_PACKET && nFirst + i < nTotal; ++i)
            pSlot->nItemClassIds[nFirst + i] = pArmory->tItems.nItemClassIds[i];
        break;
    }

    case ARMORY_SRV_SLOT_SKILLS:
    {
        const int32_t nFirst = pArmory->tSkills.nPart * ARMORY_SKILLS_PER_PACKET;
        for (int32_t i = 0; i < ARMORY_SKILLS_PER_PACKET && nFirst + i < ARMORY_SKILL_COUNT; ++i)
            pSlot->nSkillPoints[nFirst + i] = pArmory->tSkills.nSkillPoints[i];
        break;
    }

    default:
        break;
    }
}

static void ARMORY_HandleResult(const D2ArmoryPacketSrv12 *pPacket)
{
    gArmoryLastResult.bValid = 1;
    gArmoryLastResult.nCommand = pPacket->tResult.nCommand;
    gArmoryLastResult.nSlot = pPacket->nSlot;
    gArmoryLastResult.nResult = pPacket->tResult.nResult;
    memcpy(gArmoryLastResult.nPlayerLocs, pPacket->tResult.nPlayerLocs, sizeof(gArmoryLastResult.nPlayerLocs));
    memcpy(gArmoryLastResult.nMercLocs, pPacket->tResult.nMercLocs, sizeof(gArmoryLastResult.nMercLocs));
    gArmoryLastResult.nUnspentStatPoints = pPacket->tResult.nUnspentStatPoints;
    gArmoryLastResult.nUnspentSkillPoints = pPacket->tResult.nUnspentSkillPoints;
}

#endif
