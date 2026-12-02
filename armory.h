//  armory.h -- the client half of the armory: five player loadouts per character (equipment, stat and skill allocation, skill bindings)
//  and five mercenary loadouts (the mercenary's equipment, for one mercenary type), each with a paper doll that holds its items, kept by the server (D2MOO's D2Game, PLAYER/PlrArmory.cpp,
//  doc/ArmoryStorage.md) in the .d2s. Not part of the original game; compiled only with D2_ARMORY.
//  The client asks with packet 0x65 and is answered with packets 0x12. The original D2Net.dll checks every packet's size, so both ids are
//  ones it already accepts and nothing else sends. The layouts here are the same as D2MOO's PlrArmory.h: change both together.
//  Include it after D2Client.h.
#pragma once

#ifdef D2_ARMORY

#include <cstdint>

constexpr int32_t ARMORY_SLOT_COUNT = 5;
constexpr int32_t ARMORY_PLAYER_LOCS = 12;      // BODYLOC_HEAD .. BODYLOC_SWLARM, index = body location - 1
constexpr int32_t ARMORY_MERC_LOCS = 4;         // BODYLOC_HEAD, BODYLOC_TORSO, BODYLOC_RARM, BODYLOC_LARM
//  A page: player loadout i's 12 locations, then mercenary loadout i's 4. The two are separate loadouts that share an index for packets.
constexpr int32_t ARMORY_LOC_COUNT = ARMORY_PLAYER_LOCS + ARMORY_MERC_LOCS;
constexpr int32_t ARMORY_STAT_COUNT = 4;        // Strength, Dexterity, Vitality, Energy
constexpr int32_t ARMORY_SKILL_COUNT = 30;
constexpr int32_t ARMORY_NAME_LENGTH = 14;      // terminator included

//  In packet 0x65's nSlot (Save, Load, Rename, Clear) and the RESULT's nSlot: a mercenary loadout.
constexpr uint8_t ARMORY_MERC_SLOT_FLAG = 0x80;

inline int32_t ARMORY_IsMercLoc(int32_t nLoc)
{
    return nLoc >= ARMORY_PLAYER_LOCS;
}

constexpr uint8_t ARMORY_CLIENT_PACKET = 0x65;
constexpr uint8_t ARMORY_SERVER_PACKET = 0x12;

enum D2ArmoryCommand : uint8_t
{
    ARMORY_CMD_REQUEST_STATE = 0,
    ARMORY_CMD_SAVE,
    ARMORY_CMD_LOAD,
    ARMORY_CMD_RENAME,
    ARMORY_CMD_CLEAR,
    ARMORY_CMD_DOLL_PUT,                // the cursor's item into doll location szName[0]
    ARMORY_CMD_DOLL_TAKE,               // what the doll holds at location szName[0] to the cursor
    ARMORY_CMD_LINK,                    // player loadout nSlot loads mercenary loadout szName[0] - 1 with it (0: none)
};

//  ARMORY_CMD_REQUEST_STATE's szName[0]: we still have the item bitstreams (the worn equipment changed with the panel open), so the
//  server sends only what changed. The doll commands carry a counter in szName[1], which the server ignores.
constexpr char ARMORY_STATE_REFRESH = 1;

enum D2ArmoryServerPacketType : uint8_t
{
    ARMORY_SRV_SLOT_HEADER = 0,
    ARMORY_SRV_SLOT_LOCS,               // where each location's item is (D2ArmoryPlace)
    ARMORY_SRV_SLOT_SKILLS,
    ARMORY_SRV_RESULT,
    ARMORY_SRV_OPEN_PANEL,              // the player operated an armory object (operate function 74): open the panel, data[0] = 1
    ARMORY_SRV_ITEM_DATA,               // a part of the bitstream of a location's item
    ARMORY_SRV_MERC_HEADER,             // mercenary loadout nSlot: used, name, mercenary type
};

//  SLOT_HEADER's and MERC_HEADER's bUsed. SLOT_HEADER's high nibble: the linked mercenary loadout + 1, 0: none.
constexpr uint8_t ARMORY_SLOT_USED = 1;
constexpr uint8_t ARMORY_SLOT_ACTIVE = 2;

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
    ARMORY_RESULT_NO_ROOM,
    ARMORY_RESULT_SLOT_IN_USE,
    ARMORY_RESULT_NOT_AT_OBJECT,
    ARMORY_RESULT_ACTIVE_SLOT,
    ARMORY_RESULT_WRONG_LOCATION,
    ARMORY_RESULT_NO_ACTIVE_SLOT,
    ARMORY_RESULT_UNAVAILABLE,
    ARMORY_RESULT_DAMAGED_ITEM,         // doll editing: the item held there cannot be built again; Clear sets it aside
    ARMORY_RESULT_CLEARED_DAMAGED,      // clear: done, and damaged held items were set aside in the save
    ARMORY_RESULT_NO_MERC,              // a mercenary loadout: there is no living mercenary
    ARMORY_RESULT_WRONG_MERC,           // a mercenary loadout made for another mercenary type
};

enum D2ArmoryLocationStatus : uint8_t
{
    ARMORY_LOC_OK = 0,
    ARMORY_LOC_MISSING,
    ARMORY_LOC_REQUIREMENTS,
    ARMORY_LOC_NO_ROOM,
    ARMORY_LOC_NO_MERC,
    ARMORY_LOC_KEPT,                    // it cannot be worn there: the loadout's doll keeps it
    ARMORY_LOC_WRONG_MERC,              // the linked mercenary loadout is for another mercenary type
    ARMORY_LOC_NO_ACTIVE,               // the linked mercenary loadout was not loaded: no mercenary loadout keeps what the mercenary wears
};

//  Where the item of a doll location is: the low nibble; the high nibble is the loadout for the OTHER_ places.
enum D2ArmoryPlace : uint8_t
{
    ARMORY_PLACE_EMPTY = 0,
    ARMORY_PLACE_HELD,                  // in this loadout's doll
    ARMORY_PLACE_WORN,
    ARMORY_PLACE_MERC_WORN,
    ARMORY_PLACE_OTHER_DOLL,            // in the doll of player loadout (high nibble)
    ARMORY_PLACE_STORED,                // stash, cube or inventory
    ARMORY_PLACE_MISSING,
    ARMORY_PLACE_OTHER_MERC_DOLL,       // in the doll of mercenary loadout (high nibble)
};

constexpr int32_t ARMORY_SKILLS_PER_PACKET = 15;
//  The .d2s version the item bitstreams of ITEM_DATA decode with: the server's armory saves are 97, items as in 96.
constexpr uint32_t ARMORY_D2S_BASE_VERSION = 96;
constexpr int32_t ARMORY_ITEM_BYTES_PER_PACKET = 18;
constexpr int32_t ARMORY_ITEM_MAX_BYTES = 1024;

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
            uint8_t bUsed;
            char szName[ARMORY_NAME_LENGTH];
            uint16_t nMercClass;
        } tMercHeader;

        struct
        {
            uint8_t nPlaces[ARMORY_LOC_COUNT];  // D2ArmoryPlace, loadout in the high nibble
        } tLocs;

        struct
        {
            uint8_t nLoc;
            uint16_t nOffset;
            uint16_t nTotal;                    // 0: the location shows no item
            uint8_t nBytes[ARMORY_ITEM_BYTES_PER_PACKET];
        } tItemData;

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

//  What the client knows of a page (player loadout i and mercenary loadout i), from the server's 0x12 packets.
struct D2ArmoryClientSlotStrc
{
    uint8_t bUsed;
    uint8_t bActive;                            // follows what is worn
    char szName[ARMORY_NAME_LENGTH];
    uint16_t nStatPoints[ARMORY_STAT_COUNT];
    uint8_t nPlaces[ARMORY_LOC_COUNT];          // D2ArmoryPlace, loadout in the high nibble
    uint8_t nSkillPoints[ARMORY_SKILL_COUNT];
    int8_t nLinkedMercSlot;                     // the mercenary loadout loaded with the player loadout, -1: none
    uint8_t bMercUsed;
    uint8_t bMercActive;
    char szMercName[ARMORY_NAME_LENGTH];
    uint16_t nMercClass;                        // the mercenary type (monster class) the mercenary loadout is for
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
//  Opened at an armory object (the server's OPEN_PANEL): the dolls can be edited. The server checks the distance itself.
inline int32_t gbArmoryAtObject = 0;

//  armory.cpp
void __fastcall ARMORY_HandleSrv12(uint8_t *pPacket);
void __fastcall ARMORY_ResetClientState();
void __fastcall ARMORY_SendCommand(D2ArmoryCommand nCommand, int32_t nSlot, const char *szName);

//  The panel. ARMORY_GameStarted / ARMORY_GameEnded register and remove the toggle key; ARMORY_Draw is called once a frame after the
//  in-game panels; ARMORY_ClosePanel is called by UI_CloseAllPanels.
void __fastcall ARMORY_GameStarted();
void __fastcall ARMORY_GameEnded();
//  Free the armory's item units. Called before CUNIT_DestroyAllUnits when the game closes: freeing an item unlinks it from its
//  parent's inventory, so the parents must still be there.
void __fastcall ARMORY_FreeItemUnits();
void __fastcall ARMORY_Draw();
int32_t __fastcall ARMORY_IsPanelOpen();
void __fastcall ARMORY_TogglePanel();
void __fastcall ARMORY_ClosePanel();

#endif
