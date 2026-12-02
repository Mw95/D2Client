#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "CoreArchive.h"
#include "CmdTbl.h"
#include "ui.h"
#include "panel.h"
#include "inv.h"
#include "armory.h"

//  armory.cpp -- the client half of the armory (see armory.h and D2MOO's doc/ArmoryStorage.md): the 0x65 sender, the 0x12 handler and the
//  client's copy of the slots, the display units of the dolls' items, and the armory panel (toggled with K, opened by the armory object):
//  one paper doll per loadout in the left half of the screen, with the inventory open beside it, a row of tabs for the five loadouts, the
//  mercenary's four locations, four buttons (Save, Load, Rename, Clear) and a report line with the result of the last command.
//  Not part of the original game; compiled only with D2_ARMORY.

#ifdef D2_ARMORY

#include <cstring>

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  The display units of the dolls' items.
//
//  The server sends the item of every doll location as the bytes the .d2s keeps for it (ITEM_DATA). The client builds an item unit of its own
//  from them, with ids no server unit has, so the panel can draw it with the game's own graphics and tooltip. The units live in the client's
//  unit table but in no room and in no inventory of the player: nothing else of the game sees them.
//  The parent items sit in the inventory of one more item unit, the holder: INV_DrawItemDescription shows the tooltip of an item that is in the
//  inventory of the unit it is given. Socketed items sit in their parent's inventory, as the game's own item message 0x13 puts them.

constexpr uint32_t ARMORY_UNIT_ID_BASE = 0xF0000000;        // + (slot * 16 + location) * 16, + 1 + n for the n-th socketed item
constexpr uint32_t ARMORY_HOLDER_UNIT_ID = 0xF2000000;
constexpr int32_t ARMORY_HOLDER_CLASS_ID = 0;               // any item class; the holder is never drawn
constexpr int32_t ARMORY_MAX_SOCKETED = 15;

struct D2ArmoryLocItemStrc
{
    uint8_t aBytes[ARMORY_ITEM_MAX_BYTES];
    uint16_t nTotal;                                        // the length the server announced, 0: none
    uint16_t nReceived;
    int32_t bHasUnit;
    int32_t nSocketed;
};

static D2ArmoryLocItemStrc gaArmoryLocItems[ARMORY_SLOT_COUNT][ARMORY_LOC_COUNT];
static int32_t gbArmoryHolderCreated = 0;

static uint32_t ARMORY_GetItemUnitId(int32_t nSlot, int32_t nLoc)
{
    return ARMORY_UNIT_ID_BASE + (uint32_t)(nSlot * ARMORY_LOC_COUNT + nLoc) * 16;
}

static D2UnitStrc *ARMORY_GetHolder()
{
    if (!gbArmoryHolderCreated)
        return NULL;
    return CUNIT_FindUnitByGuidAndType(ARMORY_HOLDER_UNIT_ID, UNIT_ITEM);
}

static D2UnitStrc *ARMORY_GetOrCreateHolder()
{
    D2UnitStrc *pHolder = ARMORY_GetHolder();
    if (!pHolder)
    {
        pHolder = CUNIT_CreateUnit(ARMORY_HOLDER_UNIT_ID, ARMORY_HOLDER_CLASS_ID, 0, 0, UNIT_ITEM, IMODE_STORED);
        if (!pHolder)
            return NULL;
        gbArmoryHolderCreated = 1;
    }
    if (!pHolder->pInventory)
        D2COMMON_INVENTORY_AllocInventory(NULL, pHolder);
    return pHolder->pInventory ? pHolder : NULL;
}

//  The display unit of a location's item, or NULL.
static D2UnitStrc *ARMORY_GetLocItem(int32_t nSlot, int32_t nLoc)
{
    if (nSlot < 0 || nSlot >= ARMORY_SLOT_COUNT || nLoc < 0 || nLoc >= ARMORY_LOC_COUNT || !gaArmoryLocItems[nSlot][nLoc].bHasUnit)
        return NULL;
    return CUNIT_FindUnitByGuidAndType(ARMORY_GetItemUnitId(nSlot, nLoc), UNIT_ITEM);
}

static void ARMORY_DestroyLocItem(int32_t nSlot, int32_t nLoc)
{
    D2ArmoryLocItemStrc *pLoc = &gaArmoryLocItems[nSlot][nLoc];
    if (!pLoc->bHasUnit)
        return;

    const uint32_t dwId = ARMORY_GetItemUnitId(nSlot, nLoc);
    D2UnitStrc *pItem = CUNIT_FindUnitByGuidAndType(dwId, UNIT_ITEM);
    D2UnitStrc *pHolder = ARMORY_GetHolder();
    if (pItem && pHolder && pHolder->pInventory)
        D2COMMON_INVENTORY_RemoveItemFromInventory(pHolder->pInventory, pItem);

    //  A socketable parent frees its socketed items with itself (ITEM_FreeUnitData); whatever is left is removed one by one.
    if (pItem)
        CUNIT_RemoveUnitById(dwId, UNIT_ITEM);
    for (int32_t i = 0; i < pLoc->nSocketed; ++i)
    {
        if (CUNIT_FindUnitByGuidAndType(dwId + 1 + i, UNIT_ITEM))
            CUNIT_RemoveUnitById(dwId + 1 + i, UNIT_ITEM);
    }

    pLoc->bHasUnit = 0;
    pLoc->nSocketed = 0;
}

static void ARMORY_DestroyAllItems()
{
    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
    {
        for (int32_t nLoc = 0; nLoc < ARMORY_LOC_COUNT; ++nLoc)
        {
            ARMORY_DestroyLocItem(nSlot, nLoc);
            gaArmoryLocItems[nSlot][nLoc].nTotal = 0;
            gaArmoryLocItems[nSlot][nLoc].nReceived = 0;
        }
    }

    if (D2UnitStrc *pHolder = ARMORY_GetHolder())
    {
        if (pHolder->pInventory)
        {
            D2COMMON_INVENTORY_FreeInventory(pHolder->pInventory);
            pHolder->pInventory = NULL;
        }
        CUNIT_RemoveUnitById(ARMORY_HOLDER_UNIT_ID, UNIT_ITEM);
    }
    gbArmoryHolderCreated = 0;
}

//  Build one item unit from the bitstream at pBytes, as ITEM_CreateItemFromItemExMsg does for packet 0x9C, but from the save format (the
//  "JM" header, bCheckForHeader = 1). Returns the unit and the bytes it took, or NULL.
static D2UnitStrc *ARMORY_DecodeItem(uint32_t dwId, uint8_t *pBytes, size_t nSize, int32_t nMode, int32_t *pSocketed, size_t *pUsed)
{
    D2ItemSaveStrc tSave = {};
    if (!D2COMMON_ITEMS_GetCompactItemDataFromBitstream(pBytes, nSize, 1, &tSave) || !D2COMMON_DATATBLS_GetItemsTxtRecord(tSave.nClassId))
        return NULL;

    D2UnitStrc *pItem = CUNIT_CreateUnit(dwId, tSave.nClassId, 0, 0, UNIT_ITEM, nMode);
    if (!pItem)
        return NULL;

    int32_t nSocketed = 0;
    BOOL bFail = FALSE;
    const size_t nUsed = D2COMMON_ITEMS_DecodeItemFromBitstream(pItem, pBytes, nSize, 1, &nSocketed, ARMORY_D2S_BASE_VERSION, &bFail);
    if (bFail || !nUsed || nUsed > nSize)
    {
        CUNIT_RemoveUnitById(dwId, UNIT_ITEM);
        return NULL;
    }

    if (pSocketed)
        *pSocketed = nSocketed;
    *pUsed = nUsed;
    return pItem;
}

//  All the bytes of a location's item have arrived: build its units.
static void ARMORY_BuildLocItem(int32_t nSlot, int32_t nLoc)
{
    D2ArmoryLocItemStrc *pLoc = &gaArmoryLocItems[nSlot][nLoc];
    ARMORY_DestroyLocItem(nSlot, nLoc);

    D2UnitStrc *pHolder = ARMORY_GetOrCreateHolder();
    if (!pHolder)
        return;

    const uint32_t dwId = ARMORY_GetItemUnitId(nSlot, nLoc);
    int32_t nSocketed = 0;
    size_t nUsed = 0;
    D2UnitStrc *pItem = ARMORY_DecodeItem(dwId, pLoc->aBytes, pLoc->nTotal, IMODE_STORED, &nSocketed, &nUsed);
    if (!pItem)
        return;

    pLoc->bHasUnit = 1;
    if (nSocketed > ARMORY_MAX_SOCKETED)
        nSocketed = ARMORY_MAX_SOCKETED;

    //  The socketed items follow their parent, each from the next whole byte (ITEMS_SerializeItem).
    size_t nOffset = nUsed;
    for (int32_t i = 0; i < nSocketed && nOffset < pLoc->nTotal; ++i)
    {
        size_t nChildUsed = 0;
        D2UnitStrc *pChild = ARMORY_DecodeItem(dwId + 1 + i, pLoc->aBytes + nOffset, pLoc->nTotal - nOffset, IMODE_SOCKETED, NULL, &nChildUsed);
        if (!pChild)
            break;

        pLoc->nSocketed = i + 1;
        nOffset += nChildUsed;

        if (!pItem->pInventory)
            D2COMMON_INVENTORY_AllocInventory(NULL, pItem);
        if (pItem->pInventory && D2COMMON_INVENTORY_PlaceItemInSocket(pItem->pInventory, pChild, NODEPAGE_STORAGE))
            ITEM_ApplyGemMods(pChild, pItem, 1, 0);
    }

    D2COMMON_INVENTORY_PlaceItemInSocket(pHolder->pInventory, pItem, NODEPAGE_STORAGE);
}

static void ARMORY_HandleItemData(int32_t nSlot, const D2ArmoryPacketSrv12 *pPacket)
{
    const int32_t nLoc = pPacket->tItemData.nLoc;
    if (nLoc >= ARMORY_LOC_COUNT)
        return;

    D2ArmoryLocItemStrc *pLoc = &gaArmoryLocItems[nSlot][nLoc];
    const uint16_t nTotal = pPacket->tItemData.nTotal;
    const uint16_t nOffset = pPacket->tItemData.nOffset;

    if (nTotal == 0 || nTotal > ARMORY_ITEM_MAX_BYTES)
    {
        ARMORY_DestroyLocItem(nSlot, nLoc);
        pLoc->nTotal = 0;
        pLoc->nReceived = 0;
        return;
    }

    //  The parts come in order; a new item starts at offset 0. A part out of order drops what has come so far.
    if (nOffset == 0)
    {
        pLoc->nTotal = nTotal;
        pLoc->nReceived = 0;
    }
    if (nTotal != pLoc->nTotal || nOffset != pLoc->nReceived)
    {
        pLoc->nTotal = 0;
        pLoc->nReceived = 0;
        return;
    }

    int32_t nCount = nTotal - nOffset;
    if (nCount > ARMORY_ITEM_BYTES_PER_PACKET)
        nCount = ARMORY_ITEM_BYTES_PER_PACKET;
    memcpy(pLoc->aBytes + nOffset, pPacket->tItemData.nBytes, nCount);
    pLoc->nReceived = (uint16_t)(nOffset + nCount);

    if (pLoc->nReceived == pLoc->nTotal)
        ARMORY_BuildLocItem(nSlot, nLoc);
}


//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  The client's copy of the slots.

//  Forget everything the server told us. Called when a game starts and ends: the slots belong to the character in the game.
void __fastcall ARMORY_ResetClientState()
{
    ARMORY_DestroyAllItems();
    memset(gaArmorySlots, 0, sizeof(gaArmorySlots));
    memset(&gArmoryLastResult, 0, sizeof(gArmoryLastResult));
    gbArmoryStateReceived = 0;
    gbArmoryAtObject = 0;
}

//  Send packet 0x65. szName is read for ARMORY_CMD_SAVE and ARMORY_CMD_RENAME and may be NULL otherwise; the doll commands go through
//  ARMORY_SendDollCommand.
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

//  ARMORY_CMD_DOLL_PUT and ARMORY_CMD_DOLL_TAKE: the location travels in szName[0].
static void ARMORY_SendDollCommand(D2ArmoryCommand nCommand, int32_t nSlot, int32_t nLoc)
{
    D2ArmoryPacketClt65 tPacket = {};
    tPacket.nHeader = ARMORY_CLIENT_PACKET;
    tPacket.nCommand = nCommand;
    tPacket.nSlot = (uint8_t)nSlot;
    tPacket.szName[0] = (char)nLoc;
    //  MSG_SendPacketToServer drops a packet equal to the last one within 200 ms; a second Put or Take of the same location (an
    //  item swapped in, then the next one) must still go.
    static uint8_t nCounter = 0;
    if (++nCounter == 0)
        nCounter = 1;
    tPacket.szName[1] = (char)nCounter;
    MSG_SendPacketToServer((uint8_t *)&tPacket, sizeof(tPacket));
}

static void ARMORY_HandleResult(const D2ArmoryPacketSrv12 *pPacket);
static void ARMORY_ReportResult();
static void ARMORY_OpenPanel(int32_t bAtObject);

//  Server packet 0x12, row 0x12 of gSCmdTable. The router has checked the size (26) already.
void __fastcall ARMORY_HandleSrv12(uint8_t *pPacket)
{
    const D2ArmoryPacketSrv12 *pArmory = (const D2ArmoryPacketSrv12 *)pPacket;
    if (pArmory->nType == ARMORY_SRV_RESULT)
    {
        ARMORY_HandleResult(pArmory);
        return;
    }

    if (pArmory->nType == ARMORY_SRV_OPEN_PANEL)
    {
        //  As the stash opens when its object is operated. Opening asks the server for the slots.
        ARMORY_OpenPanel(pArmory->data[0] != 0);
        return;
    }

    if (pArmory->nSlot >= ARMORY_SLOT_COUNT)
        return;

    D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[pArmory->nSlot];
    switch (pArmory->nType)
    {
    case ARMORY_SRV_SLOT_HEADER:
        pSlot->bUsed = (pArmory->tHeader.bUsed & ARMORY_SLOT_USED) != 0;
        pSlot->bActive = (pArmory->tHeader.bUsed & ARMORY_SLOT_ACTIVE) != 0;
        memcpy(pSlot->szName, pArmory->tHeader.szName, ARMORY_NAME_LENGTH);
        pSlot->szName[ARMORY_NAME_LENGTH - 1] = '\0';
        memcpy(pSlot->nStatPoints, pArmory->tHeader.nStatPoints, sizeof(pSlot->nStatPoints));
        gbArmoryStateReceived = 1;
        break;

    case ARMORY_SRV_SLOT_LOCS:
        memcpy(pSlot->nPlaces, pArmory->tLocs.nPlaces, sizeof(pSlot->nPlaces));
        break;

    case ARMORY_SRV_SLOT_SKILLS:
    {
        const int32_t nFirst = pArmory->tSkills.nPart * ARMORY_SKILLS_PER_PACKET;
        for (int32_t i = 0; i < ARMORY_SKILLS_PER_PACKET && nFirst + i < ARMORY_SKILL_COUNT; ++i)
            pSlot->nSkillPoints[nFirst + i] = pArmory->tSkills.nSkillPoints[i];
        break;
    }

    case ARMORY_SRV_ITEM_DATA:
        ARMORY_HandleItemData(pArmory->nSlot, pArmory);
        break;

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

    ARMORY_ReportResult();
}


//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  The result report.

//  The text of the last command's result, in gwszArmoryReport, and the color it is drawn in.
static Unicode gwszArmoryReport[256];
static int32_t gnArmoryReportColor = UI_COLOR_WHITE;

static const char *ARMORY_GetSlotName(int32_t nSlot, char *szBuffer, size_t nSize)
{
    if (nSlot >= 0 && nSlot < ARMORY_SLOT_COUNT && gaArmorySlots[nSlot].bUsed && gaArmorySlots[nSlot].szName[0])
        return gaArmorySlots[nSlot].szName;

    snprintf(szBuffer, nSize, "Loadout %d", nSlot + 1);
    return szBuffer;
}

//  Count the locations of the last load report that ended with nStatus.
static int32_t ARMORY_CountLocations(uint8_t nStatus)
{
    int32_t nCount = 0;
    for (uint8_t nLoc : gArmoryLastResult.nPlayerLocs)
        nCount += nLoc == nStatus;
    for (uint8_t nLoc : gArmoryLastResult.nMercLocs)
        nCount += nLoc == nStatus;
    return nCount;
}

static void ARMORY_SetReport(const char *szText, int32_t nColor)
{
    Unicode::toUnicode(gwszArmoryReport, szText, ARRAY_SIZE(gwszArmoryReport) - 1);
    gnArmoryReportColor = nColor;
}

//  Build the report line of gArmoryLastResult. A load, save, rename or clear is printed in the chat as well: it changes the character, the
//  player should see what it did even with the panel closed. Doll edits only show in the panel.
static void ARMORY_ReportResult()
{
    char szSlotName[ARMORY_NAME_LENGTH + 16];
    const char *szName = ARMORY_GetSlotName(gArmoryLastResult.nSlot, szSlotName, sizeof(szSlotName));
    char szText[256] = {};
    int32_t nColor = UI_COLOR_RED;
    const int32_t bDollEdit = gArmoryLastResult.nCommand == ARMORY_CMD_DOLL_PUT || gArmoryLastResult.nCommand == ARMORY_CMD_DOLL_TAKE;

    switch (gArmoryLastResult.nResult)
    {
    case ARMORY_RESULT_OK:
        nColor = UI_COLOR_GOLD;
        switch (gArmoryLastResult.nCommand)
        {
        case ARMORY_CMD_SAVE:      snprintf(szText, sizeof(szText), "Armory: saved '%s'.", szName); break;
        case ARMORY_CMD_LOAD:      snprintf(szText, sizeof(szText), "Armory: loaded '%s'.", szName); break;
        case ARMORY_CMD_RENAME:    snprintf(szText, sizeof(szText), "Armory: renamed to '%s'.", szName); break;
        case ARMORY_CMD_CLEAR:     snprintf(szText, sizeof(szText), "Armory: cleared loadout %d.", gArmoryLastResult.nSlot + 1); break;
        case ARMORY_CMD_DOLL_PUT:  snprintf(szText, sizeof(szText), "Armory: '%s' keeps the item.", szName); break;
        case ARMORY_CMD_DOLL_TAKE: snprintf(szText, sizeof(szText), "Armory: taken from '%s'.", szName); break;
        default: return;
        }
        break;

    case ARMORY_RESULT_PARTIAL:
    {
        nColor = UI_COLOR_YELLOW;
        int32_t nLength = snprintf(szText, sizeof(szText), "Armory: loaded '%s', but", szName);
        const char *szSeparator = "";
        const int32_t nMissing = ARMORY_CountLocations(ARMORY_LOC_MISSING);
        const int32_t nRequirements = ARMORY_CountLocations(ARMORY_LOC_REQUIREMENTS);
        const int32_t nNoRoom = ARMORY_CountLocations(ARMORY_LOC_NO_ROOM);
        const int32_t nNoMerc = ARMORY_CountLocations(ARMORY_LOC_NO_MERC);
        const int32_t nKept = ARMORY_CountLocations(ARMORY_LOC_KEPT);
        auto Append = [&](int32_t nCount, const char *szWhat)
        {
            if (nCount > 0 && nLength >= 0 && nLength < (int32_t)sizeof(szText))
            {
                nLength += snprintf(szText + nLength, sizeof(szText) - nLength, "%s %d %s", szSeparator, nCount, szWhat);
                szSeparator = ",";
            }
        };
        Append(nMissing, nMissing == 1 ? "item is gone" : "items are gone");
        Append(nRequirements, nRequirements == 1 ? "item is worn but inactive (requirements)" : "items are worn but inactive (requirements)");
        Append(nNoRoom, nNoRoom == 1 ? "item found no room" : "items found no room");
        Append(nNoMerc, "mercenary items wait in the doll for a mercenary");
        Append(nKept, nKept == 1 ? "item stays in the doll" : "items stay in the doll");
        Append(gArmoryLastResult.nUnspentStatPoints, "stat points are left to spend");
        Append(gArmoryLastResult.nUnspentSkillPoints, "skill points are left to spend");
        if (nLength >= 0 && nLength < (int32_t)sizeof(szText) - 1)
            strncat(szText, ".", sizeof(szText) - nLength - 1);
        break;
    }

    case ARMORY_RESULT_BAD_SLOT:       snprintf(szText, sizeof(szText), "Armory: there is no such loadout."); break;
    case ARMORY_RESULT_EMPTY_SLOT:     snprintf(szText, sizeof(szText), "Armory: loadout %d is empty.", gArmoryLastResult.nSlot + 1); break;
    case ARMORY_RESULT_NOT_IN_TOWN:    snprintf(szText, sizeof(szText), "Armory: loadouts can only be loaded in town."); break;
    case ARMORY_RESULT_BUSY:           snprintf(szText, sizeof(szText), "Armory: not now (dead, busy, trading, or holding an item)."); break;
    case ARMORY_RESULT_COOLDOWN:       snprintf(szText, sizeof(szText), "Armory: wait a moment before loading again."); break;
    case ARMORY_RESULT_NO_EXPANSION:   snprintf(szText, sizeof(szText), "Armory: needs an expansion character."); break;
    case ARMORY_RESULT_NO_ROOM:        snprintf(szText, sizeof(szText), "Armory: not enough room in the stash or inventory. Nothing was moved."); break;
    case ARMORY_RESULT_SLOT_IN_USE:    snprintf(szText, sizeof(szText), "Armory: '%s' is in use. Clear it, or save into an empty or the active loadout.", szName); break;
    case ARMORY_RESULT_NOT_AT_OBJECT:  snprintf(szText, sizeof(szText), "Armory: dolls can only be changed at the armory."); break;
    case ARMORY_RESULT_ACTIVE_SLOT:    snprintf(szText, sizeof(szText), "Armory: the active loadout follows what you wear."); break;
    case ARMORY_RESULT_WRONG_LOCATION: snprintf(szText, sizeof(szText), "Armory: that item does not go there."); break;
    case ARMORY_RESULT_NO_ACTIVE_SLOT: snprintf(szText, sizeof(szText), "Armory: no loadout is active to keep what you wear. Save it first."); break;
    case ARMORY_RESULT_UNAVAILABLE:    snprintf(szText, sizeof(szText), "Armory: unavailable for this character."); break;
    case ARMORY_RESULT_DAMAGED_ITEM:   snprintf(szText, sizeof(szText), "Armory: the item held there is damaged. Clear the loadout to set it aside."); break;
    case ARMORY_RESULT_CLEARED_DAMAGED:
        snprintf(szText, sizeof(szText), "Armory: loadout %d cleared. Damaged items were set aside in the save.", gArmoryLastResult.nSlot + 1);
        nColor = UI_COLOR_ORANGE;
        break;
    default:                           snprintf(szText, sizeof(szText), "Armory: the server refused (%d).", gArmoryLastResult.nResult); break;
    }

    ARMORY_SetReport(szText, nColor);

    if (!bDollEdit)
    {
        //  TEXT_PrintChatMessage splits and keeps its own copy.
        Unicode wszChat[256];
        Unicode::strcpy(wszChat, gwszArmoryReport);
        TEXT_PrintChatMessage(wszChat, (uint8_t)nColor);
    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  The panel.
//
//  A plain overlay in the left half of the screen, where the stash sits, drawn after the in-game panels (GAME_DrawGameScene), with its own Storm
//  handlers registered while it is open. Storm runs the newest handler first, so a click inside the panel is ours and breaks the chain before
//  the game turns it into a move, an attack or a drop. The inventory opens beside it, so items can be carried between the two.
//  It is not one of the UI_ windows: their tables (gUiWindowStates, the toggle rules, the closeable flags) are the original's fixed-size
//  data and the panel needs none of it.
//
//  Layout, 320 x 432 like the stash, from the top:
//      0..256    the doll: the inventory panel's own upper art (frames 4 and 5 of gpImgInvCharPanel) and its equipment rects
//                (gInvBodyLocRects), moved from the right half to the left; the band above the hands switches the weapon set shown
//      258..274  the five loadout tabs
//      278..396  the mercenary's four locations
//      400..416  Save, Load, Rename, Clear
//      418..432  the report line

enum D2ArmoryButton : int32_t
{
    ARMORY_BUTTON_SAVE = 0,
    ARMORY_BUTTON_LOAD,
    ARMORY_BUTTON_RENAME,
    ARMORY_BUTTON_CLEAR,
    ARMORY_BUTTON_COUNT,
};

static const char *const gaszArmoryButtonText[ARMORY_BUTTON_COUNT] = { "Save", "Load", "Rename", "Clear" };

constexpr int32_t ARMORY_PANEL_WIDTH = 320;
constexpr int32_t ARMORY_PANEL_HEIGHT = 432;
constexpr int32_t ARMORY_DOLL_HEIGHT = 256;
constexpr int32_t ARMORY_TABS_TOP = 258;
constexpr int32_t ARMORY_TAB_WIDTH = 58;
constexpr int32_t ARMORY_TAB_HEIGHT = 16;
constexpr int32_t ARMORY_TAB_GAP = 4;
constexpr int32_t ARMORY_MERC_TOP = 278;
constexpr int32_t ARMORY_MERC_BOTTOM = 396;
constexpr int32_t ARMORY_MERC_LEFT = 52;
constexpr int32_t ARMORY_MERC_GAP = 6;
constexpr int32_t ARMORY_BUTTONS_TOP = 400;
constexpr int32_t ARMORY_BUTTON_WIDTH = 70;
constexpr int32_t ARMORY_BUTTON_HEIGHT = 16;
constexpr int32_t ARMORY_BUTTON_GAP = 6;
constexpr int32_t ARMORY_REPORT_BASELINE = 429;
constexpr int32_t ARMORY_TEXT_MARGIN = 8;
constexpr int32_t ARMORY_SWAP_TAB_BAND = 24;            // the band above a hand's rect that switches the weapon set, as the inventory's
constexpr uint32_t ARMORY_CLEAR_CONFIRM_MS = 3000;

static int32_t gbArmoryPanelOpen = 0;
static int32_t gbArmoryKeyRegistered = 0;
static int32_t gnArmorySelectedSlot = 0;                    // the loadout whose doll is shown
static int32_t gbArmoryShowSwap = 0;                        // the hands show the switch weapons
static int32_t gnArmoryEditSlot = -1;                       // the slot whose name is being typed, -1: none
static char gszArmoryEditName[ARMORY_NAME_LENGTH] = {};
static int32_t gnArmoryClearArmedSlot = -1;                 // Clear asks for a second click within ARMORY_CLEAR_CONFIRM_MS
static uint32_t gdwArmoryClearArmedTick = 0;
static uint32_t gdwArmoryWornSignature = 0;                 // the worn item ids, to see the equipment change with the panel open
static int32_t gbArmoryWornSignatureSet = 0;
static uint32_t gdwArmoryRefreshTick = 0;

constexpr uint32_t ARMORY_REFRESH_MIN_MS = 250;

static void __stdcall ARMORY_OnToggleKey(SMSGHANDLER_PARAMS *pMsg);
static void __stdcall ARMORY_OnLButtonDown(SMSGHANDLER_PARAMS *pMsg);
static void __stdcall ARMORY_OnLButtonUp(SMSGHANDLER_PARAMS *pMsg);
static void __stdcall ARMORY_OnRButtonDown(SMSGHANDLER_PARAMS *pMsg);
static void __stdcall ARMORY_OnKeyDown(SMSGHANDLER_PARAMS *pMsg);
static void __stdcall ARMORY_OnChar(SMSGHANDLER_PARAMS *pMsg);

//  Registered while the panel is open.
static const D2WinCommandRegisterStrc gArmoryPanelHandlers[] =
{
    { D2_WINPROC_MESSAGE, WM_LBUTTONDOWN, &ARMORY_OnLButtonDown },
    { D2_WINPROC_MESSAGE, WM_LBUTTONUP, &ARMORY_OnLButtonUp },
    { D2_WINPROC_MESSAGE, WM_RBUTTONDOWN, &ARMORY_OnRButtonDown },
    { D2_WINPROC_KEYDOWN, VK_ESCAPE, &ARMORY_OnKeyDown },
    { D2_WINPROC_KEYDOWN, VK_RETURN, &ARMORY_OnKeyDown },
    { D2_WINPROC_KEYDOWN, VK_BACK, &ARMORY_OnKeyDown },
};

//  Registered while a name is typed. The key commands are off meanwhile (CMDTBL_SetKeyHookMode 0), as for the chat box.
static const D2WinCommandRegisterStrc gArmoryEditHandlers[] =
{
    { D2_WINPROC_MESSAGE, WM_CHAR, &ARMORY_OnChar },
};

//  Registered for the whole game.
static const D2WinCommandRegisterStrc gArmoryToggleHandler[] =
{
    { D2_WINPROC_KEYDOWN, 'K', &ARMORY_OnToggleKey },
};

struct D2ArmoryRectStrc
{
    int32_t nLeft;
    int32_t nTop;
    int32_t nRight;                 // exclusive
    int32_t nBottom;                // exclusive
};

static int32_t ARMORY_IsPointInRect(const D2ArmoryRectStrc &tRect, int32_t nX, int32_t nY)
{
    return nX >= tRect.nLeft && nX < tRect.nRight && nY >= tRect.nTop && nY < tRect.nBottom;
}

static void ARMORY_GetPanelOrigin(int32_t *pLeft, int32_t *pTop)
{
    //  The left panels' place. The inventory's art (frames 4 to 7 of gpImgInvCharPanel) is 480 high and its upper half ends 224 pixels above
    //  the screen's bottom, letterbox offsets included.
    *pLeft = gnBorderXDifference;
    *pTop = gnBorderYDifference + gnScreenHeight - 480;
}

static int32_t ARMORY_IsPointInPanel(int32_t nX, int32_t nY)
{
    int32_t nLeft, nTop;
    ARMORY_GetPanelOrigin(&nLeft, &nTop);
    return nX >= nLeft && nX < nLeft + ARMORY_PANEL_WIDTH && nY >= nTop && nY < nTop + ARMORY_PANEL_HEIGHT;
}

//  How far the inventory's equipment layout moves to the panel: from the right half to the left.
static void ARMORY_GetDollShift(int32_t *pDX, int32_t *pDY)
{
    int32_t nLeft, nTop;
    ARMORY_GetPanelOrigin(&nLeft, &nTop);
    *pDX = nLeft - (gnScreenWidth - gnBorderXDifference - 320);
    *pDY = nTop - (gnBorderYDifference + gnScreenHeight - 224 - ARMORY_DOLL_HEIGHT);
}

//  The body location (D2C_PlayerBodyLocs) a doll location is drawn at, 1..10.
static int32_t ARMORY_GetLocBodyLoc(int32_t nLoc)
{
    if (nLoc < ARMORY_PLAYER_LOCS)
    {
        const int32_t nBodyLoc = nLoc + 1;
        if (nBodyLoc == BODYLOC_SWRARM)
            return BODYLOC_RARM;
        if (nBodyLoc == BODYLOC_SWLARM)
            return BODYLOC_LARM;
        return nBodyLoc;
    }

    static const int32_t anMercBodyLocs[ARMORY_MERC_LOCS] = { BODYLOC_HEAD, BODYLOC_TORSO, BODYLOC_RARM, BODYLOC_LARM };
    return anMercBodyLocs[nLoc - ARMORY_PLAYER_LOCS];
}

static int32_t ARMORY_IsHandLoc(int32_t nLoc)
{
    return nLoc == BODYLOC_RARM - 1 || nLoc == BODYLOC_LARM - 1 || nLoc == BODYLOC_SWRARM - 1 || nLoc == BODYLOC_SWLARM - 1;
}

//  Whether a doll location is shown now: the hands show one weapon set.
static int32_t ARMORY_IsLocShown(int32_t nLoc)
{
    if (nLoc == BODYLOC_RARM - 1 || nLoc == BODYLOC_LARM - 1)
        return !gbArmoryShowSwap;
    if (nLoc == BODYLOC_SWRARM - 1 || nLoc == BODYLOC_SWLARM - 1)
        return gbArmoryShowSwap;
    return 1;
}

//  The screen rect of a doll location. The inventory's layout must be filled (INV_EnsurePanelLayout).
static D2ArmoryRectStrc ARMORY_GetLocRect(int32_t nLoc)
{
    D2ArmoryRectStrc tRect = {};
    const D2InvCompGridStrc &tGrid = gInvBodyLocRects[ARMORY_GetLocBodyLoc(nLoc)];

    if (nLoc < ARMORY_PLAYER_LOCS)
    {
        int32_t nDX, nDY;
        ARMORY_GetDollShift(&nDX, &nDY);
        tRect.nLeft = tGrid.rect.nLeft + nDX;
        tRect.nTop = tGrid.rect.nTop + nDY;
    }
    else
    {
        //  The mercenary's row: the same sizes as the player's locations, side by side, standing on the row's bottom.
        int32_t nLeft, nTop;
        ARMORY_GetPanelOrigin(&nLeft, &nTop);
        int32_t nX = nLeft + ARMORY_MERC_LEFT;
        for (int32_t i = ARMORY_PLAYER_LOCS; i < nLoc; ++i)
            nX += gInvBodyLocRects[ARMORY_GetLocBodyLoc(i)].nWidth + ARMORY_MERC_GAP;
        tRect.nLeft = nX;
        tRect.nTop = nTop + ARMORY_MERC_BOTTOM - tGrid.nHeight;
    }

    tRect.nRight = tRect.nLeft + tGrid.nWidth;
    tRect.nBottom = tRect.nTop + tGrid.nHeight;
    return tRect;
}

//  The doll location under (nX, nY), or -1.
static int32_t ARMORY_HitTestLoc(int32_t nX, int32_t nY)
{
    INV_EnsurePanelLayout();
    for (int32_t nLoc = 0; nLoc < ARMORY_LOC_COUNT; ++nLoc)
    {
        if (ARMORY_IsLocShown(nLoc) && ARMORY_IsPointInRect(ARMORY_GetLocRect(nLoc), nX, nY))
            return nLoc;
    }
    return -1;
}

//  The band above the hands that switches the weapon set.
static int32_t ARMORY_IsPointOnSwapTabs(int32_t nX, int32_t nY)
{
    INV_EnsurePanelLayout();
    for (int32_t nLoc : { BODYLOC_RARM - 1, BODYLOC_LARM - 1 })
    {
        D2ArmoryRectStrc tBand = ARMORY_GetLocRect(nLoc);
        tBand.nBottom = tBand.nTop;
        tBand.nTop -= ARMORY_SWAP_TAB_BAND;
        if (ARMORY_IsPointInRect(tBand, nX, nY))
            return 1;
    }
    return 0;
}

static D2ArmoryRectStrc ARMORY_GetTabRect(int32_t nSlot)
{
    int32_t nLeft, nTop;
    ARMORY_GetPanelOrigin(&nLeft, &nTop);
    const int32_t nRowWidth = ARMORY_SLOT_COUNT * ARMORY_TAB_WIDTH + (ARMORY_SLOT_COUNT - 1) * ARMORY_TAB_GAP;
    D2ArmoryRectStrc tRect;
    tRect.nLeft = nLeft + (ARMORY_PANEL_WIDTH - nRowWidth) / 2 + nSlot * (ARMORY_TAB_WIDTH + ARMORY_TAB_GAP);
    tRect.nTop = nTop + ARMORY_TABS_TOP;
    tRect.nRight = tRect.nLeft + ARMORY_TAB_WIDTH;
    tRect.nBottom = tRect.nTop + ARMORY_TAB_HEIGHT;
    return tRect;
}

static D2ArmoryRectStrc ARMORY_GetButtonRect(int32_t nButton)
{
    int32_t nLeft, nTop;
    ARMORY_GetPanelOrigin(&nLeft, &nTop);
    const int32_t nRowWidth = ARMORY_BUTTON_COUNT * ARMORY_BUTTON_WIDTH + (ARMORY_BUTTON_COUNT - 1) * ARMORY_BUTTON_GAP;
    D2ArmoryRectStrc tRect;
    tRect.nLeft = nLeft + (ARMORY_PANEL_WIDTH - nRowWidth) / 2 + nButton * (ARMORY_BUTTON_WIDTH + ARMORY_BUTTON_GAP);
    tRect.nTop = nTop + ARMORY_BUTTONS_TOP;
    tRect.nRight = tRect.nLeft + ARMORY_BUTTON_WIDTH;
    tRect.nBottom = tRect.nTop + ARMORY_BUTTON_HEIGHT;
    return tRect;
}

//  Whether a button does something for the shown loadout.
static int32_t ARMORY_IsButtonEnabled(int32_t nButton)
{
    const D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[gnArmorySelectedSlot];
    switch (nButton)
    {
    case ARMORY_BUTTON_SAVE:   return !pSlot->bUsed || pSlot->bActive;     // the server refuses a loadout in use
    case ARMORY_BUTTON_LOAD:   return pSlot->bUsed;
    case ARMORY_BUTTON_RENAME: return 1;
    case ARMORY_BUTTON_CLEAR:  return pSlot->bUsed;
    default:                   return 0;
    }
}

//  Whether the shown doll can be changed by hand: at the object, and not the active loadout, which follows what is worn.
static int32_t ARMORY_CanEditDoll()
{
    return gbArmoryAtObject && !gaArmorySlots[gnArmorySelectedSlot].bActive;
}

static uint8_t ARMORY_GetPlace(int32_t nLoc)
{
    return gaArmorySlots[gnArmorySelectedSlot].nPlaces[nLoc] & 0x0F;
}

//  Whether the game has a text field open that a 'K' belongs to.
static int32_t ARMORY_IsTextInputActive()
{
    return UI_GetUiWindowState(UI_CHATBOX) || gnArmoryEditSlot >= 0;
}

//  Whether the player has bound 'K' to one of the game's commands: then the key is theirs and does not open the panel.
static int32_t ARMORY_IsToggleKeyBound()
{
    for (const HotkeyMappingEntry &tBinding : gKeyBindings)
    {
        if ((uint16_t)tBinding.VKCode == 'K' && (uint32_t)tBinding.eCmd != 0xFFFF)
            return 1;
    }
    return 0;
}

static void ARMORY_BeginEdit(int32_t nSlot)
{
    if (gnArmoryEditSlot >= 0 || UI_GetUiWindowState(UI_CHATBOX))
        return;

    char szDefault[ARMORY_NAME_LENGTH + 16];
    const char *szName = ARMORY_GetSlotName(nSlot, szDefault, sizeof(szDefault));
    strncpy(gszArmoryEditName, szName, ARMORY_NAME_LENGTH - 1);
    gszArmoryEditName[ARMORY_NAME_LENGTH - 1] = '\0';
    gnArmoryEditSlot = nSlot;

    CMDTBL_SetKeyHookMode(0, 1);
    WNDPROC_RegisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryEditHandlers, ARRAY_SIZE(gArmoryEditHandlers));
}

static void ARMORY_EndEdit(int32_t bCommit)
{
    if (gnArmoryEditSlot < 0)
        return;

    const int32_t nSlot = gnArmoryEditSlot;
    gnArmoryEditSlot = -1;
    WNDPROC_UnregisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryEditHandlers, ARRAY_SIZE(gArmoryEditHandlers));
    CMDTBL_SetKeyHookMode(1, 1);

    if (bCommit && gszArmoryEditName[0])
    {
        //  A name typed for an empty slot saves the current loadout under it; otherwise it renames.
        ARMORY_SendCommand(gaArmorySlots[nSlot].bUsed ? ARMORY_CMD_RENAME : ARMORY_CMD_SAVE, nSlot, gszArmoryEditName);
    }
}

static void ARMORY_OnButton(int32_t nButton)
{
    const int32_t nSlot = gnArmorySelectedSlot;
    char szDefault[ARMORY_NAME_LENGTH + 16];

    if (nButton != ARMORY_BUTTON_CLEAR)
        gnArmoryClearArmedSlot = -1;

    if (!ARMORY_IsButtonEnabled(nButton))
    {
        if (nButton == ARMORY_BUTTON_SAVE)
            ARMORY_SetReport("Armory: this loadout is in use. Clear it, or save into an empty or the active loadout.", UI_COLOR_RED);
        return;
    }

    switch (nButton)
    {
    case ARMORY_BUTTON_SAVE:
        //  Saving over the active slot keeps its name; an empty slot gets "Loadout N", which Rename changes.
        ARMORY_SendCommand(ARMORY_CMD_SAVE, nSlot, ARMORY_GetSlotName(nSlot, szDefault, sizeof(szDefault)));
        break;

    case ARMORY_BUTTON_LOAD:
        ARMORY_SendCommand(ARMORY_CMD_LOAD, nSlot, NULL);
        break;

    case ARMORY_BUTTON_RENAME:
        ARMORY_BeginEdit(nSlot);
        break;

    case ARMORY_BUTTON_CLEAR:
        if (gnArmoryClearArmedSlot == nSlot && GetTickCount() - gdwArmoryClearArmedTick < ARMORY_CLEAR_CONFIRM_MS)
        {
            gnArmoryClearArmedSlot = -1;
            ARMORY_SendCommand(ARMORY_CMD_CLEAR, nSlot, NULL);
        }
        else
        {
            gnArmoryClearArmedSlot = nSlot;
            gdwArmoryClearArmedTick = GetTickCount();
        }
        break;

    default:
        break;
    }
}

static void ARMORY_SelectSlot(int32_t nSlot)
{
    if (nSlot == gnArmorySelectedSlot)
        return;
    gnArmorySelectedSlot = nSlot;
    gnArmoryClearArmedSlot = -1;
}

//  A click on a doll location. With an item on the cursor it goes in; with none, the item the doll holds there comes out. Items held
//  elsewhere (ghosts) do nothing. The server checks everything again.
static void ARMORY_OnDollClick(int32_t nLoc, D2UnitStrc *pCursorItem)
{
    const int32_t bHeld = ARMORY_GetPlace(nLoc) == ARMORY_PLACE_HELD;

    if (!ARMORY_CanEditDoll())
    {
        if (pCursorItem || bHeld)
        {
            ARMORY_SetReport(gbArmoryAtObject ? "Armory: the active loadout follows what you wear." : "Armory: dolls can only be changed at the armory.",
                             UI_COLOR_RED);
        }
        return;
    }

    if (pCursorItem)
        ARMORY_SendDollCommand(ARMORY_CMD_DOLL_PUT, gnArmorySelectedSlot, nLoc);
    else if (bHeld)
        ARMORY_SendDollCommand(ARMORY_CMD_DOLL_TAKE, gnArmorySelectedSlot, nLoc);
}

static void ARMORY_BreakChain(SMSGHANDLER_PARAMS *pMsg)
{
    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
}

static void __stdcall ARMORY_OnLButtonDown(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    D2UnitStrc *pPlayer = CUNIT_GetPlayer();
    D2UnitStrc *pCursorItem = pPlayer && pPlayer->pInventory ? D2COMMON_INVENTORY_GetCursorItem(pPlayer->pInventory) : NULL;

    //  A click elsewhere ends the edit and keeps the name typed so far, as a click outside an edit box would.
    if (gnArmoryEditSlot >= 0 && !ARMORY_IsPointInRect(ARMORY_GetButtonRect(ARMORY_BUTTON_RENAME), pMsg->nXpos, pMsg->nYpos))
        ARMORY_EndEdit(1);

    const int32_t nLoc = gbArmoryStateReceived ? ARMORY_HitTestLoc(pMsg->nXpos, pMsg->nYpos) : -1;
    if (nLoc >= 0)
    {
        ARMORY_OnDollClick(nLoc, pCursorItem);
        ARMORY_BreakChain(pMsg);
        return;
    }

    //  Outside the doll an item on the cursor stays there: a click in the panel would otherwise drop it behind the panel.
    if (!pCursorItem && gnArmoryEditSlot < 0)
    {
        if (ARMORY_IsPointOnSwapTabs(pMsg->nXpos, pMsg->nYpos))
            gbArmoryShowSwap = !gbArmoryShowSwap;

        for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
        {
            if (ARMORY_IsPointInRect(ARMORY_GetTabRect(nSlot), pMsg->nXpos, pMsg->nYpos))
                ARMORY_SelectSlot(nSlot);
        }
        for (int32_t nButton = 0; nButton < ARMORY_BUTTON_COUNT; ++nButton)
        {
            if (ARMORY_IsPointInRect(ARMORY_GetButtonRect(nButton), pMsg->nXpos, pMsg->nYpos))
                ARMORY_OnButton(nButton);
        }
    }

    ARMORY_BreakChain(pMsg);
}

static void __stdcall ARMORY_OnLButtonUp(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    ARMORY_BreakChain(pMsg);
}

static void __stdcall ARMORY_OnRButtonDown(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    //  No skill is cast into the panel.
    ARMORY_BreakChain(pMsg);
}

static void __stdcall ARMORY_OnKeyDown(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen)
        return;

    switch (pMsg->wParam)
    {
    case VK_ESCAPE:
        if (gnArmoryEditSlot >= 0)
            ARMORY_EndEdit(0);
        else
            ARMORY_ClosePanel();
        break;

    case VK_RETURN:
        if (gnArmoryEditSlot < 0)
            return;                     // the chat box's
        ARMORY_EndEdit(1);
        break;

    case VK_BACK:
    {
        if (gnArmoryEditSlot < 0)
            return;
        const size_t nLength = strlen(gszArmoryEditName);
        if (nLength > 0)
            gszArmoryEditName[nLength - 1] = '\0';
        break;
    }

    default:
        return;
    }

    ARMORY_BreakChain(pMsg);
}

static void __stdcall ARMORY_OnChar(SMSGHANDLER_PARAMS *pMsg)
{
    if (gnArmoryEditSlot < 0)
        return;

    //  Printable ASCII only: the name travels as char in packet 0x65 and is saved as such. Enter, Escape and Backspace arrive as key downs.
    const uint32_t nChar = (uint32_t)pMsg->wParam;
    if (nChar >= 0x20 && nChar < 0x7F)
    {
        const size_t nLength = strlen(gszArmoryEditName);
        if (nLength < ARMORY_NAME_LENGTH - 1)
        {
            gszArmoryEditName[nLength] = (char)nChar;
            gszArmoryEditName[nLength + 1] = '\0';
        }
    }

    ARMORY_BreakChain(pMsg);
}

static void __stdcall ARMORY_OnToggleKey(SMSGHANDLER_PARAMS *pMsg)
{
    //  A held key toggles once.
    if ((pMsg->lParam & 0x40000000) != 0)
        return;

    if (ARMORY_IsTextInputActive() || ARMORY_IsToggleKeyBound())
        return;

    ARMORY_TogglePanel();
    ARMORY_BreakChain(pMsg);
}

int32_t __fastcall ARMORY_IsPanelOpen()
{
    return gbArmoryPanelOpen;
}

//  Open the panel; open already, take the server's word for whether it is at the object.
static void ARMORY_OpenPanel(int32_t bAtObject)
{
    gbArmoryAtObject = bAtObject;
    if (gbArmoryPanelOpen)
        return;

    //  The game's panels close first; the inventory opens beside the armory, so items can be carried between the two.
    UI_CloseAllPanels(0, 0);
    UI_SetUIToggle(UI_INVENTORY, UI_TURNON, 0);

    gbArmoryPanelOpen = 1;
    gnArmoryClearArmedSlot = -1;
    gbArmoryWornSignatureSet = 0;
    gwszArmoryReport[0] = Unicode(0);
    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
    {
        if (gaArmorySlots[nSlot].bActive)
            gnArmorySelectedSlot = nSlot;
    }
    WNDPROC_RegisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryPanelHandlers, ARRAY_SIZE(gArmoryPanelHandlers));

    //  The server's copy is the truth: ask for it every time the panel opens.
    ARMORY_SendCommand(ARMORY_CMD_REQUEST_STATE, 0, NULL);
}

void __fastcall ARMORY_TogglePanel()
{
    if (gbArmoryPanelOpen)
    {
        ARMORY_ClosePanel();
        return;
    }

    //  K opens the panel to look and to load: the dolls are changed at the armory object only.
    ARMORY_OpenPanel(0);
}

void __fastcall ARMORY_ClosePanel()
{
    if (!gbArmoryPanelOpen)
        return;

    ARMORY_EndEdit(0);
    gbArmoryPanelOpen = 0;
    gbArmoryAtObject = 0;
    gnArmoryClearArmedSlot = -1;
    WNDPROC_UnregisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryPanelHandlers, ARRAY_SIZE(gArmoryPanelHandlers));
}

void __fastcall ARMORY_GameStarted()
{
    ARMORY_ResetClientState();
    gwszArmoryReport[0] = Unicode(0);
    gbArmoryPanelOpen = 0;
    gnArmoryEditSlot = -1;
    gnArmoryClearArmedSlot = -1;
    gnArmorySelectedSlot = 0;
    gbArmoryShowSwap = 0;

    if (!gbArmoryKeyRegistered)
    {
        WNDPROC_RegisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryToggleHandler, ARRAY_SIZE(gArmoryToggleHandler));
        gbArmoryKeyRegistered = 1;
    }
}

void __fastcall ARMORY_FreeItemUnits()
{
    ARMORY_DestroyAllItems();
}

void __fastcall ARMORY_GameEnded()
{
    ARMORY_ClosePanel();
    ARMORY_ResetClientState();

    if (gbArmoryKeyRegistered)
    {
        WNDPROC_UnregisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryToggleHandler, ARRAY_SIZE(gArmoryToggleHandler));
        gbArmoryKeyRegistered = 0;
    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Drawing.

//  Draw szText (ASCII) at (nX, nY), the text's baseline.
static void ARMORY_DrawText(const char *szText, int32_t nX, int32_t nY, int32_t nColor, int32_t bCentered = 0)
{
    Unicode wszText[128];
    Unicode::toUnicode(wszText, szText, ARRAY_SIZE(wszText) - 1);
    D2WIN_10117_DrawText(wszText, nX, nY, nColor, bCentered);
}

//  Draw a Unicode text cut to nMaxWidth pixels.
static void ARMORY_DrawClippedText(const Unicode *wszText, int32_t nX, int32_t nY, int32_t nColor, int32_t nMaxWidth, int32_t bCentered = 0)
{
    Unicode wszClipped[256];
    Unicode::strncpy(wszClipped, wszText, ARRAY_SIZE(wszClipped) - 1);
    wszClipped[ARRAY_SIZE(wszClipped) - 1] = Unicode(0);

    int32_t nLength = Unicode::strlen(wszClipped);
    while (nLength > 0 && D2WIN_10121_GetTextWidth(wszClipped) > nMaxWidth)
    {
        --nLength;
        wszClipped[nLength] = Unicode(0);
    }
    D2WIN_10117_DrawText(wszClipped, nX, nY, nColor, bCentered);
}

static void ARMORY_DrawFrame(const D2ArmoryRectStrc &tRect, uint8_t nAlpha)
{
    D2GFX_DrawLine(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nTop, 0x20, nAlpha);
    D2GFX_DrawLine(tRect.nLeft, tRect.nBottom, tRect.nRight, tRect.nBottom, 0x20, nAlpha);
    D2GFX_DrawLine(tRect.nLeft, tRect.nTop, tRect.nLeft, tRect.nBottom, 0x20, nAlpha);
    D2GFX_DrawLine(tRect.nRight, tRect.nTop, tRect.nRight, tRect.nBottom, 0x20, nAlpha);
}

static void ARMORY_DrawCel(D2CellFileStrc *pCellFile, int32_t nFrame, int32_t nX, int32_t nY)
{
    if (!pCellFile)
        return;

    D2GfxDataStrc tData;
    memset(&tData, 0, sizeof(tData));
    tData.pCellFile = pCellFile;
    tData.nFrame = nFrame;
    D2GFX_TEXTURE_CelDraw(&tData, nX, nY, 0xFFFFFFFF, DRAWMODE_NORMAL, NULL);
}

//  The empty-slot art of a location, as the inventory draws it (the cel and the nudges of INV_UpdateAndDrawPanels).
static void ARMORY_DrawEmptySlot(int32_t nLoc, const D2ArmoryRectStrc &tRect)
{
    switch (ARMORY_GetLocBodyLoc(nLoc))
    {
    case BODYLOC_HEAD:   ARMORY_DrawCel(gpImgInvHelmGlove, 1, tRect.nLeft + gnInvHeadEmptyOffsetX, tRect.nBottom + gnInvHeadEmptyOffsetY); break;
    case BODYLOC_NECK:   ARMORY_DrawCel(gpImgInvRingAmulet, 0, tRect.nLeft + gnInvNeckEmptyOffsetX, tRect.nBottom + gnInvNeckEmptyOffsetY); break;
    case BODYLOC_TORSO:  ARMORY_DrawCel(gpImgInvArmor, 0, tRect.nLeft + gnInvTorsoEmptyOffsetX, tRect.nBottom + gnInvTorsoEmptyOffsetY); break;
    case BODYLOC_RARM:   ARMORY_DrawCel(gpImgInvWeapons, 0, tRect.nLeft + gnInvRArmEmptyOffsetX, tRect.nBottom + gnInvRArmEmptyOffsetY); break;
    case BODYLOC_LARM:   ARMORY_DrawCel(gpImgInvWeapons, 0, tRect.nLeft + gnInvLArmEmptyOffsetX, tRect.nBottom + gnInvLArmEmptyOffsetY); break;
    case BODYLOC_RRIN:   ARMORY_DrawCel(gpImgInvRingAmulet, 1, tRect.nLeft + gnInvRRingEmptyOffsetX, tRect.nBottom + gnInvRRingEmptyOffsetY); break;
    case BODYLOC_LRIN:   ARMORY_DrawCel(gpImgInvRingAmulet, 1, tRect.nLeft + gnInvLRingEmptyOffsetX, tRect.nBottom + gnInvLRingEmptyOffsetY); break;
    case BODYLOC_BELT:   ARMORY_DrawCel(gpImgInvBelt, 0, tRect.nLeft + gnInvBeltEmptyOffsetX, tRect.nBottom + gnInvBeltEmptyOffsetY); break;
    case BODYLOC_FEET:   ARMORY_DrawCel(gpImgInvBoots, 0, tRect.nLeft + gnInvFeetEmptyOffsetX, tRect.nBottom + gnInvFeetEmptyOffsetY); break;
    case BODYLOC_GLOVES: ARMORY_DrawCel(gpImgInvHelmGlove, 0, tRect.nLeft + gnInvGlovesEmptyOffsetX, tRect.nBottom + gnInvGlovesEmptyOffsetY); break;
    default: break;
    }
}

//  Where a location's item is, for its tooltip. Empty for an item this doll holds and for the active loadout's own worn items.
static void ARMORY_GetPlaceText(int32_t nLoc, char *szText, size_t nSize)
{
    const D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[gnArmorySelectedSlot];
    const uint8_t nPlace = pSlot->nPlaces[nLoc];
    const int32_t nHolder = nPlace >> 4;
    char szName[ARMORY_NAME_LENGTH + 16];

    szText[0] = '\0';
    switch (nPlace & 0x0F)
    {
    case ARMORY_PLACE_WORN:
        if (!pSlot->bActive)
            snprintf(szText, nSize, "Worn by you");
        break;
    case ARMORY_PLACE_MERC_WORN:
        if (!pSlot->bActive)
            snprintf(szText, nSize, "Worn by your mercenary");
        break;
    case ARMORY_PLACE_OTHER_DOLL:
        snprintf(szText, nSize, "Kept by loadout %d (%s)", nHolder + 1, ARMORY_GetSlotName(nHolder, szName, sizeof(szName)));
        break;
    case ARMORY_PLACE_STORED:         snprintf(szText, nSize, "In your stash, cube or inventory"); break;
    case ARMORY_PLACE_MISSING:        snprintf(szText, nSize, "Missing: the item is gone"); break;
    case ARMORY_PLACE_MERC_NOT_SAVED: snprintf(szText, nSize, "Not saved: there was no mercenary"); break;
    default: break;
    }
}

//  Whether a location's item is drawn ghosted: the doll does not hold it. The active loadout's worn items are its own and are not.
static int32_t ARMORY_IsGhost(int32_t nLoc)
{
    const uint8_t nPlace = ARMORY_GetPlace(nLoc);
    if (nPlace == ARMORY_PLACE_HELD || nPlace == ARMORY_PLACE_EMPTY)
        return 0;
    if (gaArmorySlots[gnArmorySelectedSlot].bActive && (nPlace == ARMORY_PLACE_WORN || nPlace == ARMORY_PLACE_MERC_WORN))
        return 0;
    return 1;
}

//  Draw one location: the empty-slot art, or the item centred in its rect as the inventory centres it, ghosted when held elsewhere.
//  Returns the location's item when the mouse is on it.
static D2UnitStrc *ARMORY_DrawLoc(int32_t nLoc, int32_t nMouseX, int32_t nMouseY)
{
    const D2ArmoryRectStrc tRect = ARMORY_GetLocRect(nLoc);
    const int32_t bHover = ARMORY_IsPointInRect(tRect, nMouseX, nMouseY);
    const uint8_t nPlace = ARMORY_GetPlace(nLoc);
    const int32_t nWidth = tRect.nRight - tRect.nLeft;
    const int32_t nHeight = tRect.nBottom - tRect.nTop;

    if (nLoc >= ARMORY_PLAYER_LOCS)
    {
        D2GFX_DrawBox(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nBottom, 0x00, DRAWMODE_TRANS50);
        ARMORY_DrawFrame(tRect, 0x80);
    }

    D2UnitStrc *pItem = ARMORY_GetLocItem(gnArmorySelectedSlot, nLoc);
    if (!pItem)
    {
        ARMORY_DrawEmptySlot(nLoc, tRect);
        if (nPlace == ARMORY_PLACE_MISSING)
            GFX_DrawFilledRect(tRect.nLeft, tRect.nTop, nWidth, nHeight, gInvHighlightColors[0], DRAWMODE_TRANS25);
        else if (bHover && ARMORY_CanEditDoll())
            GFX_DrawFilledRect(tRect.nLeft, tRect.nTop, nWidth, nHeight, gInvHighlightColors[1], DRAWMODE_TRANS25);
        return NULL;
    }

    const int32_t bGhost = ARMORY_IsGhost(nLoc);
    if (bHover)
        GFX_DrawFilledRect(tRect.nLeft, tRect.nTop, nWidth, nHeight, gInvHighlightColors[bGhost ? 2 : 1], DRAWMODE_TRANS25);

    uint8_t nItemWidth = 0;
    uint8_t nItemHeight = 0;
    D2COMMON_ITEMS_GetDimensions(pItem, &nItemWidth, &nItemHeight, __FILE__, __LINE__);
    int32_t nX = tRect.nLeft + ((nWidth - nItemWidth * gInvPanelGrid.nGridBoxWidth) >> 1);
    int32_t nY = tRect.nTop + ((nHeight - nItemHeight * gInvPanelGrid.nGridBoxHeight) >> 1);
    if (gbArmoryShowSwap && ARMORY_IsHandLoc(nLoc))
    {
        //  The inventory's nudge of the hands while the switch weapons are shown.
        nX += 4;
        nY -= 4;
    }
    GFX_DrawInventoryItem(pItem, nX, nY);
    if (D2COMMON_ITEMS_CheckIfSocketable(pItem) && D2COMMON_ITEMS_GetMaxSockets(pItem) > 0 && D2COMMON_ITEMS_CheckItemFlag(pItem, IFLAG_SOCKETED, __LINE__, __FILE__))
        INV_DrawSocketedItems(pItem, &gInvPanelGrid, nX, nY);

    if (bGhost)
    {
        //  Dimmed twice: plainly not in this doll.
        D2GFX_DrawBox(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nBottom, 0x00, DRAWMODE_TRANS50);
        D2GFX_DrawBox(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nBottom, 0x00, DRAWMODE_TRANS25);
    }

    return bHover ? pItem : NULL;
}

//  A framed line under a location that says where its item is, when this doll does not hold it.
static void ARMORY_DrawPlaceNote(int32_t nLoc)
{
    char szText[96];
    ARMORY_GetPlaceText(nLoc, szText, sizeof(szText));
    if (!szText[0])
        return;

    const D2ArmoryRectStrc tRect = ARMORY_GetLocRect(nLoc);
    Unicode wszText[96];
    Unicode::toUnicode(wszText, szText, ARRAY_SIZE(wszText) - 1);
    D2WIN_10129_DrawFramedText(wszText, (tRect.nLeft + tRect.nRight) / 2, tRect.nBottom + 16, 0, 1);
}

//  The game's own tooltip of a display item, through INV_DrawItemDescription: it shows gpHoverItem when the item sits in the inventory of the
//  unit it is given (the holder), at the place gnDescPopup* say. All of them are the inventory's, so they are set for the call and put back.
//  The player is the owner for the requirement colours (bVendorUnit). Under the location, for a ghost, where the item is.
static void ARMORY_DrawTooltip(D2UnitStrc *pItem, int32_t nLoc)
{
    D2UnitStrc *pHolder = ARMORY_GetHolder();
    const D2ArmoryRectStrc tRect = ARMORY_GetLocRect(nLoc);

    if (pHolder && pHolder->pInventory)
    {
        D2UnitStrc *const pSavedHover = gpHoverItem;
        D2UnitStrc *const pSavedHoverLast = gpHoverItemLast;
        const BOOL bSavedShowItem = gbShowItemDesc;
        const BOOL bSavedShowSet = gbShowSetItemDesc;
        const int32_t nSavedX = gnDescPopupX;
        const int32_t nSavedAltX = gnDescPopupAltX;
        const int32_t nSavedY = gnDescPopupY;
        const int32_t nSavedBottomY = gnDescPopupBottomY;

        gpHoverItem = pItem;
        gpHoverItemLast = pItem;
        gbShowItemDesc = 0;
        gbShowSetItemDesc = 1;
        gnDescPopupX = (tRect.nLeft + tRect.nRight) / 2;
        gnDescPopupAltX = gnDescPopupX;
        gnDescPopupY = tRect.nTop;
        gnDescPopupBottomY = tRect.nBottom;

        INV_DrawItemDescription(pHolder, TRUE);

        gpHoverItem = pSavedHover;
        gpHoverItemLast = pSavedHoverLast;
        gbShowItemDesc = bSavedShowItem;
        gbShowSetItemDesc = bSavedShowSet;
        gnDescPopupX = nSavedX;
        gnDescPopupAltX = nSavedAltX;
        gnDescPopupY = nSavedY;
        gnDescPopupBottomY = nSavedBottomY;
    }

    ARMORY_DrawPlaceNote(nLoc);
}

static void ARMORY_DrawButton(int32_t nButton, int32_t nMouseX, int32_t nMouseY)
{
    const D2ArmoryRectStrc tRect = ARMORY_GetButtonRect(nButton);
    const int32_t bEnabled = ARMORY_IsButtonEnabled(nButton);
    const int32_t bHover = bEnabled && ARMORY_IsPointInRect(tRect, nMouseX, nMouseY);

    D2GFX_DrawBox(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nBottom, bHover ? 0x1F : 0x00, DRAWMODE_TRANS50);
    ARMORY_DrawFrame(tRect, 0xFF);

    const char *szText = gaszArmoryButtonText[nButton];
    int32_t nColor = bEnabled ? (bHover ? UI_COLOR_WHITE : UI_COLOR_GOLD) : UI_COLOR_GREY;
    if (nButton == ARMORY_BUTTON_CLEAR && gnArmoryClearArmedSlot == gnArmorySelectedSlot)
    {
        szText = "Sure?";
        nColor = UI_COLOR_RED;
    }
    ARMORY_DrawText(szText, (tRect.nLeft + tRect.nRight) / 2, tRect.nBottom - 3, nColor, 1);
}

static void ARMORY_DrawTab(int32_t nSlot, int32_t nMouseX, int32_t nMouseY)
{
    const D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[nSlot];
    const D2ArmoryRectStrc tRect = ARMORY_GetTabRect(nSlot);
    const int32_t bSelected = nSlot == gnArmorySelectedSlot;
    const int32_t bHover = ARMORY_IsPointInRect(tRect, nMouseX, nMouseY);

    D2GFX_DrawBox(tRect.nLeft, tRect.nTop, tRect.nRight, tRect.nBottom, bSelected ? 0x1F : 0x00, bSelected ? DRAWMODE_TRANS75 : DRAWMODE_TRANS50);
    ARMORY_DrawFrame(tRect, bSelected ? 0xFF : 0x80);

    //  The name, or the name being typed; an asterisk marks the active loadout.
    char szLine[ARMORY_NAME_LENGTH + 16];
    int32_t nColor = pSlot->bUsed ? UI_COLOR_GOLD : UI_COLOR_GREY;
    if (gnArmoryEditSlot == nSlot)
    {
        const int32_t bCaret = (GetTickCount() / 500) & 1;
        snprintf(szLine, sizeof(szLine), "%s%s", gszArmoryEditName, bCaret ? "_" : "");
        nColor = UI_COLOR_WHITE;
    }
    else if (pSlot->bUsed)
    {
        snprintf(szLine, sizeof(szLine), "%s%s", pSlot->bActive ? "*" : "", pSlot->szName[0] ? pSlot->szName : "?");
    }
    else
    {
        snprintf(szLine, sizeof(szLine), "%d", nSlot + 1);
    }
    if (bHover && !bSelected && gnArmoryEditSlot != nSlot)
        nColor = UI_COLOR_WHITE;

    Unicode wszLine[ARMORY_NAME_LENGTH + 16];
    Unicode::toUnicode(wszLine, szLine, ARRAY_SIZE(wszLine) - 1);
    ARMORY_DrawClippedText(wszLine, (tRect.nLeft + tRect.nRight) / 2, tRect.nBottom - 3, nColor, ARMORY_TAB_WIDTH - 4, 1);
}

//  The ids of what the player and the mercenary wear, hashed. The active loadout's doll shows them, so when they change the server
//  is asked for what changed.
static uint32_t ARMORY_GetWornSignature()
{
    uint32_t dwHash = 2166136261u;
    auto Mix = [&dwHash](uint32_t dwValue) {
        for (int32_t i = 0; i < 4; ++i)
        {
            dwHash ^= (dwValue >> (i * 8)) & 0xFF;
            dwHash *= 16777619u;
        }
    };

    D2UnitStrc *pPlayer = CUNIT_GetPlayer();
    D2UnitStrc *pMerc = NULL;
    if (pPlayer)
    {
        const int32_t nMercGuid = ROSTERPETS_GetAssociatedUnitGUID(pPlayer, 7, 0);
        if (nMercGuid > 0)
            pMerc = CUNIT_FindUnitByGuidAndType((uint32_t)nMercGuid, UNIT_MONSTER);
        Mix((uint32_t)nMercGuid);
    }

    for (D2UnitStrc *pUnit : { pPlayer, pMerc })
    {
        for (int32_t nBodyLoc = BODYLOC_HEAD; nBodyLoc <= BODYLOC_SWLARM; ++nBodyLoc)
        {
            D2UnitStrc *pItem = pUnit && pUnit->pInventory ? D2COMMON_INVENTORY_GetItemFromBodyLoc(pUnit->pInventory, (D2C_PlayerBodyLocs)nBodyLoc) : NULL;
            Mix(pItem ? pItem->dwUnitId : 0);
        }
    }

    return dwHash;
}

static void ARMORY_RefreshOnWornChange()
{
    const uint32_t dwSignature = ARMORY_GetWornSignature();
    if (!gbArmoryWornSignatureSet)
    {
        //  The panel just opened and asked for everything already.
        gdwArmoryWornSignature = dwSignature;
        gbArmoryWornSignatureSet = 1;
        return;
    }

    if (dwSignature == gdwArmoryWornSignature || !gbArmoryStateReceived || GetTickCount() - gdwArmoryRefreshTick < ARMORY_REFRESH_MIN_MS)
        return;

    gdwArmoryWornSignature = dwSignature;
    gdwArmoryRefreshTick = GetTickCount();
    const char szRefresh[2] = { ARMORY_STATE_REFRESH, 0 };
    ARMORY_SendCommand(ARMORY_CMD_REQUEST_STATE, 0, szRefresh);
}

void __fastcall ARMORY_Draw()
{
    if (!gbArmoryPanelOpen)
        return;

    //  Another panel of the left half takes the place.
    static const D2C_UIvars anLeftPanels[] = { UI_STATSCREEN, UI_NPCMENU, UI_NPCSHOP, UI_ANVIL, UI_QUESTSCREEN, UI_WAYPOINT, UI_PARTYSCREEN,
                                               UI_MPTRADE, UI_STASH, UI_CUBE, UI_MERCINV, UI_ESCMENU };
    for (D2C_UIvars nPanel : anLeftPanels)
    {
        if (UI_GetUiWindowState(nPanel))
        {
            ARMORY_ClosePanel();
            return;
        }
    }

    if (gnArmoryClearArmedSlot >= 0 && GetTickCount() - gdwArmoryClearArmedTick >= ARMORY_CLEAR_CONFIRM_MS)
        gnArmoryClearArmedSlot = -1;

    ARMORY_RefreshOnWornChange();

    INV_EnsurePanelLayout();

    int32_t nLeft, nTop;
    ARMORY_GetPanelOrigin(&nLeft, &nTop);
    const int32_t nRight = nLeft + ARMORY_PANEL_WIDTH;
    const int32_t nBottom = nTop + ARMORY_PANEL_HEIGHT;
    const int32_t nMouseX = CURSOR_GetMouseX();
    const int32_t nMouseY = CURSOR_GetMouseY();

    //  The doll: the inventory's upper art, then the weapon-set tabs when the switch weapons are shown, as the inventory draws them.
    ARMORY_DrawCel(gpImgInvCharPanel, 4, nLeft, nTop + ARMORY_DOLL_HEIGHT);
    ARMORY_DrawCel(gpImgInvCharPanel, 5, nLeft + 256, nTop + ARMORY_DOLL_HEIGHT);
    if (gbArmoryShowSwap)
    {
        const D2ArmoryRectStrc tRight = ARMORY_GetLocRect(BODYLOC_RARM - 1);
        const D2ArmoryRectStrc tLeft = ARMORY_GetLocRect(BODYLOC_LARM - 1);
        ARMORY_DrawCel(gpImgInvChar6TabCube, 0, tLeft.nLeft + gnInvLArmSwapTabOffsetX, tLeft.nBottom + gnInvLArmSwapTabOffsetY);
        ARMORY_DrawCel(gpImgInvChar6TabCube, 1, tRight.nLeft + gnInvRArmSwapTabOffsetX, tRight.nBottom + gnInvRArmSwapTabOffsetY);
    }

    //  The lower part: a plain dark box.
    D2GFX_DrawBox(nLeft, nTop + ARMORY_DOLL_HEIGHT, nRight, nBottom, 0x00, DRAWMODE_TRANS25);
    ARMORY_DrawFrame({ nLeft, nTop + ARMORY_DOLL_HEIGHT, nRight - 1, nBottom - 1 }, 0xFF);

    const Font nPreviousFont = D2WIN_10127_SetFont(D2FONT_FONT8);

    D2UnitStrc *pHoverItem = NULL;
    int32_t nHoverLoc = -1;
    if (gbArmoryStateReceived)
    {
        for (int32_t nLoc = 0; nLoc < ARMORY_LOC_COUNT; ++nLoc)
        {
            if (!ARMORY_IsLocShown(nLoc))
                continue;
            if (D2UnitStrc *pItem = ARMORY_DrawLoc(nLoc, nMouseX, nMouseY))
                pHoverItem = pItem;
            if (ARMORY_IsPointInRect(ARMORY_GetLocRect(nLoc), nMouseX, nMouseY))
                nHoverLoc = nLoc;
        }
    }
    else
    {
        ARMORY_DrawText("Waiting for the server...", nLeft + ARMORY_PANEL_WIDTH / 2, nTop + ARMORY_DOLL_HEIGHT / 2, UI_COLOR_GREY, 1);
    }

    ARMORY_DrawText("Merc", nLeft + ARMORY_TEXT_MARGIN, nTop + ARMORY_MERC_TOP + 12, UI_COLOR_LIGHT_GREY);

    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
        ARMORY_DrawTab(nSlot, nMouseX, nMouseY);
    for (int32_t nButton = 0; nButton < ARMORY_BUTTON_COUNT; ++nButton)
        ARMORY_DrawButton(nButton, nMouseX, nMouseY);

    //  The report line, or what the panel can do here.
    if (gwszArmoryReport[0].ch)
    {
        ARMORY_DrawClippedText(gwszArmoryReport, nLeft + ARMORY_TEXT_MARGIN, nTop + ARMORY_REPORT_BASELINE, gnArmoryReportColor,
                               ARMORY_PANEL_WIDTH - 2 * ARMORY_TEXT_MARGIN);
    }
    else
    {
        const char *szHint = gnArmoryEditSlot >= 0 ? "Type a name, Enter to keep it, Esc to cancel."
                           : gbArmoryAtObject      ? "Drop items on the doll; click one to take it."
                                                   : "Dolls change at the armory. Loads in town.";
        ARMORY_DrawText(szHint, nLeft + ARMORY_TEXT_MARGIN, nTop + ARMORY_REPORT_BASELINE, UI_COLOR_GREY);
    }

    //  The tooltip last, over everything of the panel; not while an item is carried, as in the inventory.
    D2UnitStrc *pPlayer = CUNIT_GetPlayer();
    const int32_t bCarrying = pPlayer && pPlayer->pInventory && D2COMMON_INVENTORY_GetCursorItem(pPlayer->pInventory);
    if (!bCarrying && nHoverLoc >= 0)
    {
        if (pHoverItem)
            ARMORY_DrawTooltip(pHoverItem, nHoverLoc);
        else
            ARMORY_DrawPlaceNote(nHoverLoc);
    }

    D2WIN_10127_SetFont(nPreviousFont);
}

#endif
