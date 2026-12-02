#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "CoreArchive.h"
#include "CmdTbl.h"
#include "armory.h"

//  armory.cpp -- the client half of the armory (see armory.h): the 0x65 sender, the 0x12 handler and the client's copy of the slots, and the
//  armory panel (toggled with K): five rows with the slot's name, its stat points, a few of its items and four buttons (Save, Load, Rename,
//  Clear), and a report line with the result of the last command.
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
static void ARMORY_ReportResult();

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
        if (!ARMORY_IsPanelOpen())
            ARMORY_TogglePanel();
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

//  Build the report line of gArmoryLastResult and print it in the chat as well: a load changes the character, the player should see what it
//  did even with the panel closed.
static void ARMORY_ReportResult()
{
    char szSlotName[ARMORY_NAME_LENGTH + 16];
    const char *szName = ARMORY_GetSlotName(gArmoryLastResult.nSlot, szSlotName, sizeof(szSlotName));
    char szText[256] = {};
    int32_t nColor = UI_COLOR_RED;

    switch (gArmoryLastResult.nResult)
    {
    case ARMORY_RESULT_OK:
        nColor = UI_COLOR_GOLD;
        switch (gArmoryLastResult.nCommand)
        {
        case ARMORY_CMD_SAVE:   snprintf(szText, sizeof(szText), "Armory: saved '%s'.", szName); break;
        case ARMORY_CMD_LOAD:   snprintf(szText, sizeof(szText), "Armory: loaded '%s'.", szName); break;
        case ARMORY_CMD_RENAME: snprintf(szText, sizeof(szText), "Armory: renamed to '%s'.", szName); break;
        case ARMORY_CMD_CLEAR:  snprintf(szText, sizeof(szText), "Armory: cleared loadout %d.", gArmoryLastResult.nSlot + 1); break;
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
        auto Append = [&](int32_t nCount, const char *szWhat)
        {
            if (nCount > 0 && nLength >= 0 && nLength < (int32_t)sizeof(szText))
            {
                nLength += snprintf(szText + nLength, sizeof(szText) - nLength, "%s %d %s", szSeparator, nCount, szWhat);
                szSeparator = ",";
            }
        };
        Append(nMissing, nMissing == 1 ? "item is gone" : "items are gone");
        Append(nRequirements, nRequirements == 1 ? "item cannot be used" : "items cannot be used");
        Append(nNoRoom, nNoRoom == 1 ? "item found no room in the stash or inventory" : "items found no room in the stash or inventory");
        Append(nNoMerc, "mercenary items wait for a mercenary");
        Append(gArmoryLastResult.nUnspentStatPoints, "stat points are left to spend");
        Append(gArmoryLastResult.nUnspentSkillPoints, "skill points are left to spend");
        if (nLength >= 0 && nLength < (int32_t)sizeof(szText) - 1)
            strncat(szText, ".", sizeof(szText) - nLength - 1);
        break;
    }

    case ARMORY_RESULT_BAD_SLOT:     snprintf(szText, sizeof(szText), "Armory: there is no such loadout."); break;
    case ARMORY_RESULT_EMPTY_SLOT:   snprintf(szText, sizeof(szText), "Armory: loadout %d is empty.", gArmoryLastResult.nSlot + 1); break;
    case ARMORY_RESULT_NOT_IN_TOWN:  snprintf(szText, sizeof(szText), "Armory: loadouts can only be loaded in town."); break;
    case ARMORY_RESULT_BUSY:         snprintf(szText, sizeof(szText), "Armory: not now (dead, busy, trading, or holding an item)."); break;
    case ARMORY_RESULT_COOLDOWN:     snprintf(szText, sizeof(szText), "Armory: wait a moment before loading again."); break;
    case ARMORY_RESULT_NO_EXPANSION: snprintf(szText, sizeof(szText), "Armory: needs an expansion character."); break;
    default:                         snprintf(szText, sizeof(szText), "Armory: the server refused (%d).", gArmoryLastResult.nResult); break;
    }

    Unicode::toUnicode(gwszArmoryReport, szText, ARRAY_SIZE(gwszArmoryReport) - 1);
    gnArmoryReportColor = nColor;

    //  TEXT_PrintChatMessage splits and keeps its own copy.
    Unicode wszChat[256];
    Unicode::strcpy(wszChat, gwszArmoryReport);
    TEXT_PrintChatMessage(wszChat, (uint8_t)nColor);
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  The panel.
//
//  A plain overlay drawn after the in-game panels (GAME_DrawGameScene), with its own Storm handlers registered while it is open. Storm runs
//  the newest handler first, so a click inside the panel is ours and breaks the chain before the game turns it into a move or an attack.
//  It is not one of the UI_ windows: their tables (gUiWindowStates, the toggle rules, the closeable flags) are the original's fixed-size
//  data and the panel needs none of it.

enum D2ArmoryButton : int32_t
{
    ARMORY_BUTTON_SAVE = 0,
    ARMORY_BUTTON_LOAD,
    ARMORY_BUTTON_RENAME,
    ARMORY_BUTTON_CLEAR,
    ARMORY_BUTTON_COUNT,
};

static const char *const gaszArmoryButtonText[ARMORY_BUTTON_COUNT] = { "Save", "Load", "Rename", "Clear" };

constexpr int32_t ARMORY_PANEL_WIDTH = 480;
constexpr int32_t ARMORY_PANEL_HEADER = 28;
constexpr int32_t ARMORY_PANEL_ROW = 52;
constexpr int32_t ARMORY_PANEL_FOOTER = 40;
constexpr int32_t ARMORY_PANEL_HEIGHT = ARMORY_PANEL_HEADER + ARMORY_SLOT_COUNT * ARMORY_PANEL_ROW + ARMORY_PANEL_FOOTER;
constexpr int32_t ARMORY_BUTTON_WIDTH = 56;
constexpr int32_t ARMORY_BUTTON_HEIGHT = 18;
constexpr int32_t ARMORY_BUTTON_GAP = 4;
constexpr int32_t ARMORY_TEXT_MARGIN = 10;
constexpr uint32_t ARMORY_CLEAR_CONFIRM_MS = 3000;

static int32_t gbArmoryPanelOpen = 0;
static int32_t gbArmoryKeyRegistered = 0;
static int32_t gnArmoryEditSlot = -1;                       // the slot whose name is being typed, -1: none
static char gszArmoryEditName[ARMORY_NAME_LENGTH] = {};
static int32_t gnArmoryClearArmedSlot = -1;                 // Clear asks for a second click within ARMORY_CLEAR_CONFIRM_MS
static uint32_t gdwArmoryClearArmedTick = 0;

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

static void ARMORY_GetPanelRect(int32_t *pLeft, int32_t *pTop)
{
    *pLeft = (gnScreenWidth - ARMORY_PANEL_WIDTH) / 2;
    //  Above the control bar.
    *pTop = (gnScreenHeight - 48 - ARMORY_PANEL_HEIGHT) / 2;
    if (*pTop < 0)
        *pTop = 0;
}

static void ARMORY_GetButtonRect(int32_t nSlot, int32_t nButton, int32_t *pLeft, int32_t *pTop, int32_t *pRight, int32_t *pBottom)
{
    int32_t nPanelLeft, nPanelTop;
    ARMORY_GetPanelRect(&nPanelLeft, &nPanelTop);

    //  Two columns, two rows, at the right of the slot's row.
    const int32_t nColumn = nButton % 2;
    const int32_t nRow = nButton / 2;
    *pLeft = nPanelLeft + ARMORY_PANEL_WIDTH - ARMORY_TEXT_MARGIN - 2 * ARMORY_BUTTON_WIDTH - ARMORY_BUTTON_GAP + nColumn * (ARMORY_BUTTON_WIDTH + ARMORY_BUTTON_GAP);
    *pTop = nPanelTop + ARMORY_PANEL_HEADER + nSlot * ARMORY_PANEL_ROW + 6 + nRow * (ARMORY_BUTTON_HEIGHT + ARMORY_BUTTON_GAP);
    *pRight = *pLeft + ARMORY_BUTTON_WIDTH;
    *pBottom = *pTop + ARMORY_BUTTON_HEIGHT;
}

static int32_t ARMORY_IsPointInPanel(int32_t nX, int32_t nY)
{
    int32_t nLeft, nTop;
    ARMORY_GetPanelRect(&nLeft, &nTop);
    return nX >= nLeft && nX < nLeft + ARMORY_PANEL_WIDTH && nY >= nTop && nY < nTop + ARMORY_PANEL_HEIGHT;
}

//  The button under (nX, nY): returns 1 and fills the slot and the button, or 0.
static int32_t ARMORY_HitTestButton(int32_t nX, int32_t nY, int32_t *pSlot, int32_t *pButton)
{
    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
    {
        for (int32_t nButton = 0; nButton < ARMORY_BUTTON_COUNT; ++nButton)
        {
            int32_t nLeft, nTop, nRight, nBottom;
            ARMORY_GetButtonRect(nSlot, nButton, &nLeft, &nTop, &nRight, &nBottom);
            if (nX >= nLeft && nX < nRight && nY >= nTop && nY < nBottom)
            {
                *pSlot = nSlot;
                *pButton = nButton;
                return 1;
            }
        }
    }
    return 0;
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

static void ARMORY_OnButton(int32_t nSlot, int32_t nButton)
{
    char szDefault[ARMORY_NAME_LENGTH + 16];

    if (nButton != ARMORY_BUTTON_CLEAR)
        gnArmoryClearArmedSlot = -1;

    switch (nButton)
    {
    case ARMORY_BUTTON_SAVE:
        //  Saving over a slot keeps its name; an empty slot gets "Loadout N", which Rename changes.
        ARMORY_SendCommand(ARMORY_CMD_SAVE, nSlot, ARMORY_GetSlotName(nSlot, szDefault, sizeof(szDefault)));
        break;

    case ARMORY_BUTTON_LOAD:
        if (gaArmorySlots[nSlot].bUsed)
            ARMORY_SendCommand(ARMORY_CMD_LOAD, nSlot, NULL);
        break;

    case ARMORY_BUTTON_RENAME:
        ARMORY_BeginEdit(nSlot);
        break;

    case ARMORY_BUTTON_CLEAR:
        if (!gaArmorySlots[nSlot].bUsed)
            break;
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

static void __stdcall ARMORY_OnLButtonDown(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    //  An item on the cursor stays there: a click in the panel would otherwise drop it behind the panel.
    D2UnitStrc *pPlayer = CUNIT_GetPlayer();
    if (pPlayer && pPlayer->pInventory && D2COMMON_INVENTORY_GetCursorItem(pPlayer->pInventory))
    {
        pMsg->bReturn = 1;
        pMsg->lResult = 0;
        STORM_SMsgBreakHandlerChain(pMsg);
        return;
    }

    int32_t nSlot, nButton;
    if (ARMORY_HitTestButton(pMsg->nXpos, pMsg->nYpos, &nSlot, &nButton))
    {
        //  A click elsewhere ends the edit and keeps the name typed so far, as a click outside an edit box would.
        if (gnArmoryEditSlot >= 0 && !(nSlot == gnArmoryEditSlot && nButton == ARMORY_BUTTON_RENAME))
            ARMORY_EndEdit(1);
        if (gnArmoryEditSlot < 0)
            ARMORY_OnButton(nSlot, nButton);
    }

    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
}

static void __stdcall ARMORY_OnLButtonUp(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
}

static void __stdcall ARMORY_OnRButtonDown(SMSGHANDLER_PARAMS *pMsg)
{
    if (!gbArmoryPanelOpen || !ARMORY_IsPointInPanel(pMsg->nXpos, pMsg->nYpos))
        return;

    //  No skill is cast into the panel.
    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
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

    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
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

    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
}

static void __stdcall ARMORY_OnToggleKey(SMSGHANDLER_PARAMS *pMsg)
{
    //  A held key toggles once.
    if ((pMsg->lParam & 0x40000000) != 0)
        return;

    if (ARMORY_IsTextInputActive() || ARMORY_IsToggleKeyBound())
        return;

    ARMORY_TogglePanel();
    pMsg->bReturn = 1;
    pMsg->lResult = 0;
    STORM_SMsgBreakHandlerChain(pMsg);
}

int32_t __fastcall ARMORY_IsPanelOpen()
{
    return gbArmoryPanelOpen;
}

void __fastcall ARMORY_TogglePanel()
{
    if (gbArmoryPanelOpen)
    {
        ARMORY_ClosePanel();
        return;
    }

    //  The game's panels close first: the armory sits in the middle of the screen, over both halves.
    UI_CloseAllPanels(0, 0);

    gbArmoryPanelOpen = 1;
    gnArmoryClearArmedSlot = -1;
    WNDPROC_RegisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryPanelHandlers, ARRAY_SIZE(gArmoryPanelHandlers));

    //  The server's copy is the truth: ask for it every time the panel opens.
    ARMORY_SendCommand(ARMORY_CMD_REQUEST_STATE, 0, NULL);
}

void __fastcall ARMORY_ClosePanel()
{
    if (!gbArmoryPanelOpen)
        return;

    ARMORY_EndEdit(0);
    gbArmoryPanelOpen = 0;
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

    if (!gbArmoryKeyRegistered)
    {
        WNDPROC_RegisterMessageHandlers(D2GFX_WINDOW_GetWindow(), gArmoryToggleHandler, ARRAY_SIZE(gArmoryToggleHandler));
        gbArmoryKeyRegistered = 1;
    }
}

void __fastcall ARMORY_GameEnded()
{
    ARMORY_ClosePanel();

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
static void ARMORY_DrawClippedText(const Unicode *wszText, int32_t nX, int32_t nY, int32_t nColor, int32_t nMaxWidth)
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
    D2WIN_10117_DrawText(wszClipped, nX, nY, nColor, 0);
}

//  The name of an item class, or NULL.
static const Unicode *ARMORY_GetItemClassName(uint16_t nClassId)
{
    if (nClassId == ARMORY_NO_ITEM || nClassId == ARMORY_MERC_ITEM_NOT_SAVED)
        return NULL;

    D2ItemsTxt *pItemsTxt = D2COMMON_DATATBLS_GetItemsTxtRecord(nClassId);
    if (!pItemsTxt)
        return NULL;

    return D2LANG_GetStringFromTblIndex((D2C_StringIndices)pItemsTxt->wNameStr);
}

static void ARMORY_DrawButton(int32_t nSlot, int32_t nButton, int32_t bEnabled, int32_t nMouseX, int32_t nMouseY)
{
    int32_t nLeft, nTop, nRight, nBottom;
    ARMORY_GetButtonRect(nSlot, nButton, &nLeft, &nTop, &nRight, &nBottom);

    const int32_t bHover = bEnabled && nMouseX >= nLeft && nMouseX < nRight && nMouseY >= nTop && nMouseY < nBottom;
    D2GFX_DrawBox(nLeft, nTop, nRight, nBottom, bHover ? 0x1F : 0x00, DRAWMODE_TRANS50);
    D2GFX_DrawLine(nLeft, nTop, nRight, nTop, 0x20, 0xFF);
    D2GFX_DrawLine(nLeft, nBottom, nRight, nBottom, 0x20, 0xFF);
    D2GFX_DrawLine(nLeft, nTop, nLeft, nBottom, 0x20, 0xFF);
    D2GFX_DrawLine(nRight, nTop, nRight, nBottom, 0x20, 0xFF);

    const char *szText = gaszArmoryButtonText[nButton];
    int32_t nColor = bEnabled ? (bHover ? UI_COLOR_WHITE : UI_COLOR_GOLD) : UI_COLOR_GREY;
    if (nButton == ARMORY_BUTTON_CLEAR && gnArmoryClearArmedSlot == nSlot)
    {
        szText = "Sure?";
        nColor = UI_COLOR_RED;
    }
    ARMORY_DrawText(szText, (nLeft + nRight) / 2, nBottom - 4, nColor, 1);
}

static void ARMORY_DrawSlot(int32_t nSlot, int32_t nLeft, int32_t nTop, int32_t nMouseX, int32_t nMouseY)
{
    const D2ArmoryClientSlotStrc *pSlot = &gaArmorySlots[nSlot];
    const int32_t nTextLeft = nLeft + ARMORY_TEXT_MARGIN;
    const int32_t nTextWidth = ARMORY_PANEL_WIDTH - 3 * ARMORY_TEXT_MARGIN - 2 * ARMORY_BUTTON_WIDTH - ARMORY_BUTTON_GAP;
    char szLine[128];

    D2GFX_DrawLine(nLeft + 4, nTop, nLeft + ARMORY_PANEL_WIDTH - 4, nTop, 0x20, 0x80);

    //  Line 1: the name, or the name being typed.
    if (gnArmoryEditSlot == nSlot)
    {
        const int32_t bCaret = (GetTickCount() / 500) & 1;
        snprintf(szLine, sizeof(szLine), "%d. %s%s", nSlot + 1, gszArmoryEditName, bCaret ? "_" : "");
        ARMORY_DrawText(szLine, nTextLeft, nTop + 15, UI_COLOR_WHITE);
    }
    else if (pSlot->bUsed)
    {
        snprintf(szLine, sizeof(szLine), "%d. %s", nSlot + 1, pSlot->szName);
        ARMORY_DrawText(szLine, nTextLeft, nTop + 15, UI_COLOR_GOLD);
    }
    else
    {
        snprintf(szLine, sizeof(szLine), "%d. (empty)", nSlot + 1);
        ARMORY_DrawText(szLine, nTextLeft, nTop + 15, UI_COLOR_GREY);
    }

    if (pSlot->bUsed)
    {
        //  Line 2: the stat points and the hard skill points.
        int32_t nSkillPoints = 0;
        for (uint8_t nPoints : pSlot->nSkillPoints)
            nSkillPoints += nPoints;
        snprintf(szLine, sizeof(szLine), "Str +%u  Dex +%u  Vit +%u  Ene +%u   Skill points %d",
                 pSlot->nStatPoints[0], pSlot->nStatPoints[1], pSlot->nStatPoints[2], pSlot->nStatPoints[3], nSkillPoints);
        ARMORY_DrawText(szLine, nTextLeft, nTop + 30, UI_COLOR_WHITE);

        //  Line 3: the weapons and the armor, then the mercenary's item count.
        static const int32_t anShownLocations[] = { 3, 4, 2 };    // right hand, left hand, torso (body location - 1)
        constexpr int32_t nColumnWidth = 104;
        int32_t nX = nTextLeft;
        for (int32_t nIndex : anShownLocations)
        {
            const Unicode *wszName = ARMORY_GetItemClassName(pSlot->nItemClassIds[nIndex]);
            if (wszName)
            {
                ARMORY_DrawClippedText(wszName, nX, nTop + 45, UI_COLOR_LIGHT_GREY, nColumnWidth - 6);
                nX += nColumnWidth;
            }
        }

        int32_t nMercItems = 0;
        int32_t bMercSaved = 0;
        for (int32_t i = 0; i < ARMORY_MERC_LOCS; ++i)
        {
            const uint16_t nClassId = pSlot->nItemClassIds[ARMORY_PLAYER_LOCS + i];
            if (nClassId != ARMORY_MERC_ITEM_NOT_SAVED)
                bMercSaved = 1;
            if (nClassId != ARMORY_NO_ITEM && nClassId != ARMORY_MERC_ITEM_NOT_SAVED)
                ++nMercItems;
        }
        if (bMercSaved && nX < nTextLeft + nTextWidth - 40)
        {
            snprintf(szLine, sizeof(szLine), "Merc %d", nMercItems);
            ARMORY_DrawText(szLine, nX, nTop + 45, UI_COLOR_LIGHT_GREY);
        }
    }

    ARMORY_DrawButton(nSlot, ARMORY_BUTTON_SAVE, 1, nMouseX, nMouseY);
    ARMORY_DrawButton(nSlot, ARMORY_BUTTON_LOAD, pSlot->bUsed, nMouseX, nMouseY);
    ARMORY_DrawButton(nSlot, ARMORY_BUTTON_RENAME, 1, nMouseX, nMouseY);
    ARMORY_DrawButton(nSlot, ARMORY_BUTTON_CLEAR, pSlot->bUsed, nMouseX, nMouseY);
}

void __fastcall ARMORY_Draw()
{
    if (!gbArmoryPanelOpen)
        return;

    if (gnArmoryClearArmedSlot >= 0 && GetTickCount() - gdwArmoryClearArmedTick >= ARMORY_CLEAR_CONFIRM_MS)
        gnArmoryClearArmedSlot = -1;

    int32_t nLeft, nTop;
    ARMORY_GetPanelRect(&nLeft, &nTop);
    const int32_t nRight = nLeft + ARMORY_PANEL_WIDTH;
    const int32_t nBottom = nTop + ARMORY_PANEL_HEIGHT;
    const int32_t nMouseX = CURSOR_GetMouseX();
    const int32_t nMouseY = CURSOR_GetMouseY();

    const Font nPreviousFont = D2WIN_10127_SetFont(D2FONT_FONT16);

    D2GFX_DrawBox(nLeft, nTop, nRight, nBottom, 0x00, DRAWMODE_TRANS25);
    D2GFX_DrawLine(nLeft, nTop, nRight, nTop, 0x20, 0xFF);
    D2GFX_DrawLine(nLeft, nBottom, nRight, nBottom, 0x20, 0xFF);
    D2GFX_DrawLine(nLeft, nTop, nLeft, nBottom, 0x20, 0xFF);
    D2GFX_DrawLine(nRight, nTop, nRight, nBottom, 0x20, 0xFF);

    ARMORY_DrawText("Armory", (nLeft + nRight) / 2, nTop + 21, UI_COLOR_GOLD, 1);

    D2WIN_10127_SetFont(D2FONT_FONT8);
    if (!gbArmoryStateReceived)
        ARMORY_DrawText("Waiting for the server...", nLeft + ARMORY_TEXT_MARGIN, nTop + 21, UI_COLOR_GREY);

    for (int32_t nSlot = 0; nSlot < ARMORY_SLOT_COUNT; ++nSlot)
        ARMORY_DrawSlot(nSlot, nLeft, nTop + ARMORY_PANEL_HEADER + nSlot * ARMORY_PANEL_ROW, nMouseX, nMouseY);

    const int32_t nFooterTop = nTop + ARMORY_PANEL_HEADER + ARMORY_SLOT_COUNT * ARMORY_PANEL_ROW;
    D2GFX_DrawLine(nLeft + 4, nFooterTop, nRight - 4, nFooterTop, 0x20, 0x80);
    if (gwszArmoryReport[0].ch)
        ARMORY_DrawClippedText(gwszArmoryReport, nLeft + ARMORY_TEXT_MARGIN, nFooterTop + 15, gnArmoryReportColor, ARMORY_PANEL_WIDTH - 2 * ARMORY_TEXT_MARGIN);

    const char *szHint = gnArmoryEditSlot >= 0 ? "Type a name, Enter to keep it, Esc to cancel." : "Loads in town only. K or Esc closes.";
    ARMORY_DrawText(szHint, nLeft + ARMORY_TEXT_MARGIN, nFooterTop + 32, UI_COLOR_GREY);

    D2WIN_10127_SetFont(nPreviousFont);
}

#endif
