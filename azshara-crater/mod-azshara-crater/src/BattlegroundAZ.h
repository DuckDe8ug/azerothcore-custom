/*
 * mod-azshara-crater: Azshara Crater (map 37) as an instanced battleground with Eye of the Storm rules.
 *
 * Rules copied from the core's BattlegroundEY (src/server/game/Battlegrounds/Zones/BattlegroundEY.*):
 *   4 bases, resource tick every 2 s (1/2/5/10 for 1/2/3/4 bases), neutral flag in the middle that can only be
 *   turned in at a base your team holds (75/85/100/500 for 1/2/3/4 bases), first to 1600 wins (warning at 1400),
 *   captured bases become graveyards, dropped flag returns after 10 s, captured flag respawns after 10 s.
 *
 * Differences from EY (because map 37 has no EY client data):
 *   - No area triggers on map 37, so capture points and flag turn-in are server-side distance checks.
 *   - No tower-cap gameobjects; capture uses the recorded base centre and a radius (EY: 50 yd).
 *   - No doors; players are kept in the start area by battleground_template.StartMaxDist.
 *   - Chat announcements are plain text (no broadcast_text rows), English only.
 *   - All positions come from world.azshara_crater_position (recorded in game, see POSITIONS.md).
 */

#ifndef MOD_AZSHARA_CRATER_BATTLEGROUND_AZ_H
#define MOD_AZSHARA_CRATER_BATTLEGROUND_AZ_H

#include "Battleground.h"
#include "BattlegroundScore.h"
#include "EventMap.h"
#include <array>
#include <string>

// ---------------------------------------------------------------- ids (keep in sync with sql/ and tools/)
constexpr BattlegroundTypeId      BATTLEGROUND_AZ       = BattlegroundTypeId(20);       // unused in 3.3.5 BattlemasterList (1-11, 30, 32 used)
constexpr BattlegroundQueueTypeId BATTLEGROUND_QUEUE_AZ = BattlegroundQueueTypeId(16);  // core uses 0-10, MAX_BATTLEGROUND_QUEUE_TYPES = 20
constexpr uint32                  MAP_AZSHARA_CRATER    = 37;

enum AZ_Points : uint8
{
    AZ_POINT_FURBOLG    = 0,   // proposed: the furbolg camps
    AZ_POINT_CAVE       = 1,   // proposed: the small cave
    AZ_POINT_TEMPLE     = 2,   // proposed: the temple behind the dragon statues
    AZ_POINT_FORT       = 3,   // proposed: the fortified camp
    AZ_POINTS_MAX       = 4
};

enum AZ_PosKey : uint8
{
    AZ_POS_START_ALLIANCE = 0,
    AZ_POS_START_HORDE,
    AZ_POS_FLAG_CENTER,
    AZ_POS_BASE_FIRST,                                   // base_<name> x4: banner, capture centre, flag turn-in spot
    AZ_POS_GY_FIRST  = AZ_POS_BASE_FIRST + AZ_POINTS_MAX, // gy_<name> x4: graveyard / spirit guide of that base
    AZ_POS_BUFF_FIRST = AZ_POS_GY_FIRST + AZ_POINTS_MAX,  // buff_<name> x4: optional power-up spot
    AZ_POS_MAX       = AZ_POS_BUFF_FIRST + AZ_POINTS_MAX,
    AZ_POS_REQUIRED  = AZ_POS_BUFF_FIRST                 // everything before the buffs is required
};

// game_graveyard ids owned by this package (1900-1909 are free in the stock world DB, max stock id is 1720)
constexpr uint32 AZ_GY_START_ALLIANCE = 1900;
constexpr uint32 AZ_GY_START_HORDE    = 1901;
constexpr uint32 AZ_GY_BASE_FIRST     = 1902;            // 1902..1905 = gy_furbolg, gy_cave, gy_temple, gy_fort

struct AzPosition
{
    float x = 0.0f, y = 0.0f, z = 0.0f, o = 0.0f;
    bool recorded = false;
};

struct AzPointDef
{
    char const* key;        // suffix used in azshara_crater_position.pos_key
    char const* name;       // shown in chat
};

constexpr std::array<AzPointDef, AZ_POINTS_MAX> AZ_POINT_DEFS =
{{
    { "furbolg", "Furbolg Camp"   },
    { "cave",    "Crater Cave"    },
    { "temple",  "Dragon Temple"  },
    { "fort",    "Fortified Camp" },
}};

// ---------------------------------------------------------------- shared config + positions (module singleton)
class AzsharaCraterData
{
public:
    static AzsharaCraterData* instance();

    void LoadConfig();
    void LoadPositions();                         // world.azshara_crater_position
    bool PositionsReady(std::string* missing = nullptr) const;

    static std::string KeyName(uint32 idx);       // "start_alliance", "base_furbolg", "gy_cave", "buff_fort" ...
    static int32 KeyIndex(std::string const& key);
    static uint32 GraveyardIdForKey(uint32 idx);  // 0 when the key has no game_graveyard row

    AzPosition const& Get(uint32 idx) const { return _pos[idx]; }
    void Set(uint32 idx, AzPosition const& p) { _pos[idx] = p; }

    bool  enabled = true;
    uint32 maxScore = 1600;
    uint32 warnScore = 1400;
    float captureRadius = 50.0f;                  // EY BG_EY_POINT_RADIUS
    float flagCaptureRadius = 6.0f;               // EY used area triggers; this is the turn-in distance to base_<name>
    bool  spawnBuffs = true;

private:
    std::array<AzPosition, AZ_POS_MAX> _pos{};
};

#define sAzsharaCrater AzsharaCraterData::instance()

// ---------------------------------------------------------------- the battleground

enum AZ_Events
{
    AZ_EVENT_ADD_POINTS      = 1,
    AZ_EVENT_FLAG_ON_GROUND  = 2,
    AZ_EVENT_RESPAWN_FLAG    = 3,
    AZ_EVENT_CHECK_CPOINTS   = 4,
    AZ_EVENT_CHECK_TURN_IN   = 5
};

constexpr Milliseconds AZ_FLAG_RESPAWN_TIME   = 10s;   // EY BG_EY_FLAG_RESPAWN_TIME
constexpr Milliseconds AZ_FLAG_ON_GROUND_TIME = 10s;   // EY BG_EY_FLAG_ON_GROUND_TIME
constexpr Milliseconds AZ_FPOINTS_CHECK_TIME  = 2s;
constexpr Milliseconds AZ_FPOINTS_TICK_TIME   = 2s;
constexpr Milliseconds AZ_TURN_IN_CHECK_TIME  = 250ms; // replaces EY's client area triggers

constexpr uint32 AZ_TickPoints[AZ_POINTS_MAX] = { 1, 2, 5, 10 };       // = BG_EY_TickPoints
constexpr uint32 AZ_FlagPoints[AZ_POINTS_MAX] = { 75, 85, 100, 500 };  // = BG_EY_FlagPoints

constexpr uint32 AZ_HONOR_TICK_NORMAL = 260;   // = BG_EY_HONOR_TICK_NORMAL (no Call to Arms weekend for this BG)

// progress bar, identical to EY
constexpr int8 AZ_POINT_MAX_CAPTURERS_COUNT = 5;
constexpr int8 AZ_BAR_HORDE_CONTROLLED = 0;
constexpr int8 AZ_BAR_NEUTRAL_LOW      = 30;
constexpr int8 AZ_BAR_MIDDLE           = 50;
constexpr int8 AZ_BAR_NEUTRAL_HIGH     = 70;
constexpr int8 AZ_BAR_ALI_CONTROLLED   = 100;
constexpr uint32 AZ_BAR_PERCENT_GREY   = 40;

// gameobject / spell / sound entries reused from Eye of the Storm (present in every 3.3.5 client + world DB)
enum AZ_Entries : uint32
{
    AZ_GO_FLAG_STAND        = 184141,  // Netherstorm Flag (flagstand, casts 34976 on use)
    AZ_GO_FLAG_DROP         = 184142,  // Netherstorm Flag (dropped, type FLAGDROP)
    AZ_GO_FLAG_CAPTURED     = 184493,  // Netherstorm Flag (generic, shown at the base where it was turned in)
    AZ_GO_BANNER_HORDE      = 184380,
    AZ_GO_BANNER_ALLIANCE   = 184381,
    AZ_GO_BANNER_NEUTRAL    = 184382,

    AZ_SPELL_FLAG           = 34976,   // Netherstorm Flag aura (core patch needed outside map 566)
    AZ_SPELL_DROPPED_FLAG   = 34991,   // summons 184142

    AZ_SOUND_FLAG_PICKED_UP_ALLIANCE = 8212,
    AZ_SOUND_FLAG_CAPTURED_HORDE     = 8213,
    AZ_SOUND_FLAG_PICKED_UP_HORDE    = 8174,
    AZ_SOUND_FLAG_CAPTURED_ALLIANCE  = 8173,
    AZ_SOUND_FLAG_RESET              = 8192
};

enum AZ_ObjectTypes
{
    AZ_OBJECT_A_BANNER_FIRST  = 0,                                  // 0-3
    AZ_OBJECT_H_BANNER_FIRST  = AZ_OBJECT_A_BANNER_FIRST + AZ_POINTS_MAX, // 4-7
    AZ_OBJECT_N_BANNER_FIRST  = AZ_OBJECT_H_BANNER_FIRST + AZ_POINTS_MAX, // 8-11
    AZ_OBJECT_FLAG_CENTER     = AZ_OBJECT_N_BANNER_FIRST + AZ_POINTS_MAX, // 12
    AZ_OBJECT_FLAG_BASE_FIRST = AZ_OBJECT_FLAG_CENTER + 1,              // 13-16 (flag shown at base after turn-in)
    AZ_OBJECT_BUFF_FIRST      = AZ_OBJECT_FLAG_BASE_FIRST + AZ_POINTS_MAX, // 17-28 (3 per base, one is shown)
    AZ_OBJECT_MAX             = AZ_OBJECT_BUFF_FIRST + AZ_POINTS_MAX * 3
};

enum AZ_CreatureTypes
{
    AZ_SPIRIT_BASE_FIRST    = 0,   // 0-3 spirit guide of a captured base (same layout as EY)
    AZ_SPIRIT_MAIN_ALLIANCE = 4,
    AZ_SPIRIT_MAIN_HORDE    = 5,
    AZ_TRIGGER_FIRST        = 6,   // 6-9 honorable-defender trigger of a captured base
    AZ_CREATURES_MAX        = 10
};

enum AZ_FlagState
{
    AZ_FLAG_STATE_ON_BASE   = 1,
    AZ_FLAG_STATE_ON_PLAYER = 2,
    AZ_FLAG_STATE_ON_GROUND = 3
};

struct BattlegroundAZScore final : public BattlegroundScore
{
    friend class BattlegroundAZ;

    BattlegroundAZScore(ObjectGuid playerGuid) : BattlegroundScore(playerGuid) { }

    void UpdateScore(uint32 type, uint32 value) override
    {
        if (type == SCORE_FLAG_CAPTURES)
            FlagCaptures += value;
        else
            BattlegroundScore::UpdateScore(type, value);
    }

    void BuildObjectivesBlock(WorldPacket& data) override;
    uint32 GetAttr1() const override { return FlagCaptures; }

    uint32 FlagCaptures = 0;
};

class BattlegroundAZ : public Battleground
{
public:
    BattlegroundAZ();
    ~BattlegroundAZ() override = default;

    void AddPlayer(Player* player) override;
    void RemovePlayer(Player* player) override;
    void StartingEventCloseDoors() override;
    void StartingEventOpenDoors() override;
    bool SetupBattleground() override;
    void Init() override;
    void EndBattleground(TeamId winnerTeamId) override;
    void HandleKillPlayer(Player* player, Player* killer) override;
    GraveyardStruct const* GetClosestGraveyard(Player* player) override;
    bool UpdatePlayerScore(Player* player, uint32 type, uint32 value, bool doAddHonor = true) override;
    void FillInitialWorldStates(WorldPackets::WorldState::InitWorldStates& packet) override;
    bool AllNodesConrolledByTeam(TeamId teamId) const override;
    TeamId GetPrematureWinner() override;

    ObjectGuid GetFlagPickerGUID(TeamId /*teamId*/ = TEAM_NEUTRAL) const override { return _flagKeeperGUID; }
    void SetDroppedFlagGUID(ObjectGuid guid, TeamId /*teamId*/ = TEAM_NEUTRAL) override { _droppedFlagGUID = guid; }
    ObjectGuid GetDroppedFlagGUID() const { return _droppedFlagGUID; }
    void EventPlayerClickedOnFlag(Player* player, GameObject* gameObject) override;
    void EventPlayerDroppedFlag(Player* player) override;

    // Resends the full world state set to one player (Player::SendInitWorldStates has no case for zone 268).
    void SendAllWorldStates(Player* player);

    uint32 GetOwnedPoints(TeamId teamId) const { return _ownedPointsCount[teamId]; }
    TeamId GetPointOwner(uint32 point) const { return _owner[point]; }

private:
    void PostUpdateImpl(uint32 diff) override;

    void RespawnFlag();
    void RespawnFlagAfterDrop();
    void CheckFlagTurnIn();
    void EventPlayerCapturedFlag(Player* player, uint32 point);
    void EventTeamLostPoint(Player* player, uint32 point);
    void EventTeamCapturedPoint(Player* player, TeamId teamId, uint32 point);
    void UpdatePointsState();
    void UpdatePointsCount();
    void UpdatePointsIcons(uint32 point);
    void AddPoints(TeamId teamId, uint32 points);
    void CheckVictory();
    void Announce(std::string const& text, ChatMsg type, Player* source = nullptr);
    void SpawnBanner(uint32 point, TeamId teamId, uint32 respawn);

    TeamId _owner[AZ_POINTS_MAX];
    int8   _barStatus[AZ_POINTS_MAX];
    int8   _playersCount[AZ_POINTS_MAX][PVP_TEAMS_COUNT];
    ObjectGuid _lastPlayerAtPoint[AZ_POINTS_MAX];

    EventMap _bgEvents;
    uint32 _honorTics;
    uint8  _ownedPointsCount[PVP_TEAMS_COUNT];
    bool   _warned[PVP_TEAMS_COUNT];
    ObjectGuid _flagKeeperGUID;
    ObjectGuid _droppedFlagGUID;
    uint8  _flagState;
    int32  _flagCapturedObject;   // object index of the base flag shown after a turn-in, -1 none
    uint32 _maxScore;
};

#endif
