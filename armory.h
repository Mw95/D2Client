//  armory.h -- the client half of the armory: five loadouts per character (equipment of the player and the mercenary, stat and skill
//  allocation, skill bindings), kept by the server (D2MOO's D2Game, PLAYER/PlrArmory.cpp) in the .d2s. Not part of the original game;
//  compiled only with D2_ARMORY.
//  The client asks with packet 0x65 and is answered with packets 0x12. The original D2Net.dll checks every packet's size, so both ids are
//  ones it already accepts and nothing else sends. The layouts here are the same as D2MOO's PlrArmory.h: change both together.
//  Include it after D2Client.h.
#pragma once

#ifdef D2_ARMORY

#include <cstdint>

constexpr int32_t ARMORY_SLOT_COUNT = 5;
constexpr int32_t ARMORY_PLAYER_LOCS = 12;      // BODYLOC_HEAD .. BODYLOC_SWLARM, index = body location - 1
constexpr int32_t ARMORY_MERC_LOCS = 4;         // BODYLOC_HEAD, BODYLOC_TORSO, BODYLOC_RARM, BODYLOC_LARM
constexpr int32_t ARMORY_STAT_COUNT = 4;        // Strength, Dexterity, Vitality, Energy
constexpr int32_t ARMORY_SKILL_COUNT = 30;
constexpr int32_t ARMORY_NAME_LENGTH = 14;      // terminator included

constexpr uint8_t ARMORY_CLIENT_PACKET = 0x65;
constexpr uint8_t ARMORY_SERVER_PACKET = 0x12;

enum D2ArmoryCommand : uint8_t
{
    ARMORY_CMD_REQUEST_STATE = 0,
    ARMORY_CMD_SAVE,
    ARMORY_CMD_LOAD,
    ARMORY_CMD_RENAME,
    ARMORY_CMD_CLEAR,
};

enum D2ArmoryServerPacketType : uint8_t
{
    ARMORY_SRV_SLOT_HEADER = 0,
    ARMORY_SRV_SLOT_ITEMS,
    ARMORY_SRV_SLOT_SKILLS,
    ARMORY_SRV_RESULT,
    ARMORY_SRV_OPEN_PANEL,              // the player operated an armory object (operate function 74): open the panel
};

enum D2ArmoryResult : uint8_t
{
    ARMORY_RESULT_OK = 0,
    ARMORY_RESULT_PARTIAL,
    ARMORY_RESULT_BAD_SLOT,
    ARMORY_RESULT_EMPTY_SLOT,
    ARMORY_RESULT_NOT_IN_TOWN,
    ARMORY_RESULT_BUSY,
    ARMORY_RESULT_COOLDOWN,
    ARMORY_RESULT_NO_EXPANSION,
};

enum D2ArmoryLocationStatus : uint8_t
{
    ARMORY_LOC_OK = 0,
    ARMORY_LOC_MISSING,
    ARMORY_LOC_REQUIREMENTS,
    ARMORY_LOC_NO_ROOM,
    ARMORY_LOC_NO_MERC,
};

constexpr int32_t ARMORY_ITEMS_PER_PACKET = 11;
constexpr int32_t ARMORY_SKILLS_PER_PACKET = 15;
constexpr uint16_t ARMORY_NO_ITEM = 0xFFFF;
constexpr uint16_t ARMORY_MERC_ITEM_NOT_SAVED = 0xFFFE;

#pragma pack(push, 1)

struct D2ArmoryPacketClt65
{
    uint8_t nHeader;                            // ARMORY_CLIENT_PACKET
    uint8_t nCommand;                           // D2ArmoryCommand
    uint8_t nSlot;
    char szName[ARMORY_NAME_LENGTH];            // ARMORY_CMD_SAVE, ARMORY_CMD_RENAME
};

struct D2ArmoryPacketSrv12
{
    uint8_t nHeader;                            // ARMORY_SERVER_PACKET
    uint8_t nType;                              // D2ArmoryServerPacketType
    uint8_t nSlot;
    union
    {
        struct
        {
            uint8_t bUsed;
            char szName[ARMORY_NAME_LENGTH];
            uint16_t nStatPoints[ARMORY_STAT_COUNT];
        } tHeader;

        struct
        {
            uint8_t nPart;                      // the player's 12 locations, then the mercenary's 4
            uint16_t nItemClassIds[ARMORY_ITEMS_PER_PACKET];
        } tItems;

        struct
        {
            uint8_t nPart;
            uint8_t nSkillPoints[ARMORY_SKILLS_PER_PACKET];
        } tSkills;

        struct
        {
            uint8_t nCommand;
            uint8_t nResult;
            uint8_t nPlayerLocs[ARMORY_PLAYER_LOCS];
            uint8_t nMercLocs[ARMORY_MERC_LOCS];
            uint16_t nUnspentStatPoints;
            uint16_t nUnspentSkillPoints;
        } tResult;

        uint8_t data[23];
    };
};

#pragma pack(pop)

static_assert(sizeof(D2ArmoryPacketClt65) == 17, "D2Net's size for client packet 0x65");
static_assert(sizeof(D2ArmoryPacketSrv12) == 26, "D2Net's size for server packet 0x12");

//  What the client knows of a slot, from the server's 0x12 packets.
struct D2ArmoryClientSlotStrc
{
    uint8_t bUsed;
    char szName[ARMORY_NAME_LENGTH];
    uint16_t nStatPoints[ARMORY_STAT_COUNT];
    uint16_t nItemClassIds[ARMORY_PLAYER_LOCS + ARMORY_MERC_LOCS];  // ARMORY_NO_ITEM, ARMORY_MERC_ITEM_NOT_SAVED or an item class id
    uint8_t nSkillPoints[ARMORY_SKILL_COUNT];
};

//  The result of the last command, for the panel's report line.
struct D2ArmoryClientResultStrc
{
    uint8_t bValid;
    uint8_t nCommand;
    uint8_t nSlot;
    uint8_t nResult;
    uint8_t nPlayerLocs[ARMORY_PLAYER_LOCS];
    uint8_t nMercLocs[ARMORY_MERC_LOCS];
    uint16_t nUnspentStatPoints;
    uint16_t nUnspentSkillPoints;
};

//  The client's copy of the armory. Reset when a game starts; filled by ARMORY_HandleSrv12.
inline D2ArmoryClientSlotStrc gaArmorySlots[ARMORY_SLOT_COUNT] = {};
inline D2ArmoryClientResultStrc gArmoryLastResult = {};
inline int32_t gbArmoryStateReceived = 0;

//  armory.cpp
void __fastcall ARMORY_HandleSrv12(uint8_t *pPacket);
void __fastcall ARMORY_ResetClientState();
void __fastcall ARMORY_SendCommand(D2ArmoryCommand nCommand, int32_t nSlot, const char *szName);

//  The panel. ARMORY_GameStarted / ARMORY_GameEnded register and remove the toggle key; ARMORY_Draw is called once a frame after the
//  in-game panels; ARMORY_ClosePanel is called by UI_CloseAllPanels.
void __fastcall ARMORY_GameStarted();
void __fastcall ARMORY_GameEnded();
void __fastcall ARMORY_Draw();
int32_t __fastcall ARMORY_IsPanelOpen();
void __fastcall ARMORY_TogglePanel();
void __fastcall ARMORY_ClosePanel();

#endif
