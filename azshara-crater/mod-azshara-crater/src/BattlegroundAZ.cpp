/*
 * mod-azshara-crater - BattlegroundAZ: Eye of the Storm rules on map 37.
 * Logic follows src/server/game/Battlegrounds/Zones/BattlegroundEY.cpp; see BattlegroundAZ.h for what differs.
 */

#include "BattlegroundAZ.h"
#include "BattlegroundMgr.h"
#include "Chat.h"
#include "Creature.h"
#include "GameGraveyard.h"
#include "GameObject.h"
#include "GameTime.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Util.h"
#include "WorldPacket.h"
#include "WorldStateDefines.h"
#include "WorldStatePackets.h"
#include <cmath>

namespace
{
    // Scoreboard world states are EY's ids, so the client UI cloned from EY's WorldStateUI rows reads them (CLIENT-PATCH.md).
    // Base order: furbolg = EY Fel Reaver, cave = EY Blood Elf, temple = EY Draenei Ruins, fort = EY Mage Tower.
    struct PointIcons { uint32 uncontrolled, alliance, horde; };
    constexpr PointIcons AZ_POINT_ICONS[AZ_POINTS_MAX] =
    {
        { WORLD_STATE_BATTLEGROUND_EY_FEL_REAVER_UNCONTROL,    WORLD_STATE_BATTLEGROUND_EY_FEL_REAVER_ALLIANCE_CONTROL,    WORLD_STATE_BATTLEGROUND_EY_FEL_REAVER_HORDE_CONTROL },
        { WORLD_STATE_BATTLEGROUND_EY_BLOOD_ELF_UNCONTROL,     WORLD_STATE_BATTLEGROUND_EY_BLOOD_ELF_ALLIANCE_CONTROL,     WORLD_STATE_BATTLEGROUND_EY_BLOOD_ELF_HORDE_CONTROL },
        { WORLD_STATE_BATTLEGROUND_EY_DRAENEI_RUINS_UNCONTROL, WORLD_STATE_BATTLEGROUND_EY_DRAENEI_RUINS_ALLIANCE_CONTROL, WORLD_STATE_BATTLEGROUND_EY_DRAENEI_RUINS_HORDE_CONTROL },
        { WORLD_STATE_BATTLEGROUND_EY_MAGE_TOWER_UNCONTROL,    WORLD_STATE_BATTLEGROUND_EY_MAGE_TOWER_ALLIANCE_CONTROL,    WORLD_STATE_BATTLEGROUND_EY_MAGE_TOWER_HORDE_CONTROL },
    };

    void Rot(float o, float& r2, float& r3) { r2 = std::sin(o / 2.0f); r3 = std::cos(o / 2.0f); }

    char const* TeamName(TeamId t) { return t == TEAM_ALLIANCE ? "The Alliance" : "The Horde"; }
    ChatMsg TeamChat(TeamId t) { return t == TEAM_ALLIANCE ? CHAT_MSG_BG_SYSTEM_ALLIANCE : CHAT_MSG_BG_SYSTEM_HORDE; }
}

void BattlegroundAZScore::BuildObjectivesBlock(WorldPacket& data)
{
    data << uint32(1); // objectives count, same as EY
    data << uint32(FlagCaptures);
}

BattlegroundAZ::BattlegroundAZ()
{
    m_BuffChange = true;
    BgObjects.resize(AZ_OBJECT_MAX);
    BgCreatures.resize(AZ_CREATURES_MAX);

    for (uint32 i = 0; i < AZ_POINTS_MAX; ++i)
    {
        _owner[i] = TEAM_NEUTRAL;
        _barStatus[i] = AZ_BAR_MIDDLE;
        _playersCount[i][TEAM_ALLIANCE] = _playersCount[i][TEAM_HORDE] = 0;
    }
    _honorTics = AZ_HONOR_TICK_NORMAL;
    _ownedPointsCount[TEAM_ALLIANCE] = _ownedPointsCount[TEAM_HORDE] = 0;
    _warned[TEAM_ALLIANCE] = _warned[TEAM_HORDE] = false;
    _flagState = AZ_FLAG_STATE_ON_BASE;
    _flagCapturedObject = -1;
    _maxScore = 1600;
}

void BattlegroundAZ::Init()
{
    Battleground::Init();

    _bgEvents.Reset();
    for (uint32 i = 0; i < AZ_POINTS_MAX; ++i)
    {
        _owner[i] = TEAM_NEUTRAL;
        _barStatus[i] = AZ_BAR_MIDDLE;
        _playersCount[i][TEAM_ALLIANCE] = _playersCount[i][TEAM_HORDE] = 0;
        _lastPlayerAtPoint[i].Clear();
    }
    _ownedPointsCount[TEAM_ALLIANCE] = _ownedPointsCount[TEAM_HORDE] = 0;
    _warned[TEAM_ALLIANCE] = _warned[TEAM_HORDE] = false;
    _flagKeeperGUID.Clear();
    _droppedFlagGUID.Clear();
    _flagState = AZ_FLAG_STATE_ON_BASE;
    _flagCapturedObject = -1;
    _maxScore = sAzsharaCrater->maxScore ? sAzsharaCrater->maxScore : 1600;
}

bool BattlegroundAZ::SetupBattleground()
{
    std::string missing;
    if (!sAzsharaCrater->PositionsReady(&missing))
    {
        LOG_ERROR("module", "Azshara Crater: positions not recorded yet ({}). Battleground not created. See azshara-crater/POSITIONS.md.", missing);
        return false;
    }

    _honorTics = AZ_HONOR_TICK_NORMAL;
    float r2, r3;

    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        AzPosition const& b = sAzsharaCrater->Get(AZ_POS_BASE_FIRST + p);
        Rot(b.o, r2, r3);
        AddObject(AZ_OBJECT_A_BANNER_FIRST + p, AZ_GO_BANNER_ALLIANCE, b.x, b.y, b.z, b.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);
        AddObject(AZ_OBJECT_H_BANNER_FIRST + p, AZ_GO_BANNER_HORDE,    b.x, b.y, b.z, b.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);
        AddObject(AZ_OBJECT_N_BANNER_FIRST + p, AZ_GO_BANNER_NEUTRAL,  b.x, b.y, b.z, b.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);
        AddObject(AZ_OBJECT_FLAG_BASE_FIRST + p, AZ_GO_FLAG_CAPTURED,  b.x, b.y, b.z, b.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);

        AzPosition const& buff = sAzsharaCrater->Get(AZ_POS_BUFF_FIRST + p);
        if (sAzsharaCrater->spawnBuffs && buff.recorded)
        {
            Rot(buff.o, r2, r3);
            for (uint32 i = 0; i < 3; ++i)
                AddObject(AZ_OBJECT_BUFF_FIRST + p * 3 + i, Buff_Entries[i], buff.x, buff.y, buff.z, buff.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);
        }
    }

    AzPosition const& f = sAzsharaCrater->Get(AZ_POS_FLAG_CENTER);
    Rot(f.o, r2, r3);
    AddObject(AZ_OBJECT_FLAG_CENTER, AZ_GO_FLAG_STAND, f.x, f.y, f.z, f.o, 0, 0, r2, r3, RESPAWN_ONE_DAY);

    GraveyardStruct const* ga = sGraveyard->GetGraveyard(AZ_GY_START_ALLIANCE);
    GraveyardStruct const* gh = sGraveyard->GetGraveyard(AZ_GY_START_HORDE);
    if (!ga || !gh)
    {
        LOG_ERROR("module", "Azshara Crater: game_graveyard {} / {} missing (import sql/world/60_azshara_crater.sql). Battleground not created.", AZ_GY_START_ALLIANCE, AZ_GY_START_HORDE);
        return false;
    }
    AddSpiritGuide(AZ_SPIRIT_MAIN_ALLIANCE, ga->x, ga->y, ga->z, sAzsharaCrater->Get(AZ_POS_START_ALLIANCE).o, TEAM_ALLIANCE);
    AddSpiritGuide(AZ_SPIRIT_MAIN_HORDE,    gh->x, gh->y, gh->z, sAzsharaCrater->Get(AZ_POS_START_HORDE).o,    TEAM_HORDE);

    for (uint32 i = 0; i < AZ_OBJECT_BUFF_FIRST; ++i)
        if (!BgObjects[i])
        {
            LOG_ERROR("module", "Azshara Crater: failed to spawn object index {}. Battleground not created.", i);
            return false;
        }

    if (!BgCreatures[AZ_SPIRIT_MAIN_ALLIANCE] || !BgCreatures[AZ_SPIRIT_MAIN_HORDE])
    {
        LOG_ERROR("module", "Azshara Crater: failed to spawn the main spirit guides. Battleground not created.");
        return false;
    }

    return true;
}

void BattlegroundAZ::StartingEventCloseDoors()
{
    // No doors on map 37: battleground_template.StartMaxDist keeps players near their start until the gates "open".
    for (uint32 i = 0; i < AZ_OBJECT_MAX; ++i)
        SpawnBGObject(i, RESPAWN_ONE_DAY);
}

void BattlegroundAZ::StartingEventOpenDoors()
{
    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
        SpawnBGObject(AZ_OBJECT_N_BANNER_FIRST + p, RESPAWN_IMMEDIATELY);

    SpawnBGObject(AZ_OBJECT_FLAG_CENTER, RESPAWN_IMMEDIATELY);

    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
        if (BgObjects[AZ_OBJECT_BUFF_FIRST + p * 3])
            SpawnBGObject(AZ_OBJECT_BUFF_FIRST + p * 3 + urand(0, 2), RESPAWN_IMMEDIATELY);

    UpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_FLAG, 1);

    _bgEvents.ScheduleEvent(AZ_EVENT_ADD_POINTS, 0ms);
    _bgEvents.ScheduleEvent(AZ_EVENT_CHECK_CPOINTS, 0ms);
    _bgEvents.ScheduleEvent(AZ_EVENT_CHECK_TURN_IN, AZ_TURN_IN_CHECK_TIME);
}

void BattlegroundAZ::PostUpdateImpl(uint32 diff)
{
    if (GetStatus() != STATUS_IN_PROGRESS)
        return;

    _bgEvents.Update(diff);
    while (uint32 eventId = _bgEvents.ExecuteEvent())
    {
        switch (eventId)
        {
            case AZ_EVENT_ADD_POINTS:
                if (_ownedPointsCount[TEAM_ALLIANCE] > 0)
                    AddPoints(TEAM_ALLIANCE, AZ_TickPoints[_ownedPointsCount[TEAM_ALLIANCE] - 1]);
                if (_ownedPointsCount[TEAM_HORDE] > 0)
                    AddPoints(TEAM_HORDE, AZ_TickPoints[_ownedPointsCount[TEAM_HORDE] - 1]);
                CheckVictory();
                if (GetStatus() != STATUS_IN_PROGRESS)
                    return;
                _bgEvents.ScheduleEvent(AZ_EVENT_ADD_POINTS, AZ_FPOINTS_TICK_TIME - (GameTime::GetGameTimeMS() % AZ_FPOINTS_TICK_TIME));
                break;
            case AZ_EVENT_FLAG_ON_GROUND:
                RespawnFlagAfterDrop();
                break;
            case AZ_EVENT_RESPAWN_FLAG:
                RespawnFlag();
                break;
            case AZ_EVENT_CHECK_CPOINTS:
                UpdatePointsState();
                _bgEvents.ScheduleEvent(AZ_EVENT_CHECK_CPOINTS, AZ_FPOINTS_CHECK_TIME - (GameTime::GetGameTimeMS() % AZ_FPOINTS_CHECK_TIME));
                break;
            case AZ_EVENT_CHECK_TURN_IN:
                CheckFlagTurnIn();
                if (GetStatus() != STATUS_IN_PROGRESS)
                    return;
                _bgEvents.ScheduleEvent(AZ_EVENT_CHECK_TURN_IN, AZ_TURN_IN_CHECK_TIME);
                break;
        }
    }
}

void BattlegroundAZ::AddPoints(TeamId teamId, uint32 points)
{
    uint8 honorRewards = uint8(m_TeamScores[teamId] / _honorTics);
    m_TeamScores[teamId] += points;
    if (m_TeamScores[teamId] > static_cast<int32>(_maxScore))
        m_TeamScores[teamId] = _maxScore;

    for (; honorRewards < uint8(m_TeamScores[teamId] / _honorTics); ++honorRewards)
        RewardHonorToTeam(GetBonusHonorFromKill(1), teamId);

    UpdateWorldState(teamId == TEAM_ALLIANCE ? WORLD_STATE_BATTLEGROUND_EY_ALLIANCE_RESOURCES : WORLD_STATE_BATTLEGROUND_EY_HORDE_RESOURCES,
        std::min<uint32>(m_TeamScores[teamId], _maxScore));

    uint32 warn = sAzsharaCrater->warnScore;
    if (warn && warn < _maxScore && !_warned[teamId] && uint32(m_TeamScores[teamId]) >= warn)
    {
        _warned[teamId] = true;
        Announce(Acore::StringFormat("{} has {} resources and is nearing victory!", TeamName(teamId), m_TeamScores[teamId]), CHAT_MSG_BG_SYSTEM_NEUTRAL);
    }
}

void BattlegroundAZ::CheckVictory()
{
    if (GetStatus() != STATUS_IN_PROGRESS)
        return;

    bool const allianceWon = GetTeamScore(TEAM_ALLIANCE) >= _maxScore;
    bool const hordeWon = GetTeamScore(TEAM_HORDE) >= _maxScore;
    if (allianceWon && hordeWon)
        EndBattleground(TEAM_NEUTRAL);
    else if (allianceWon || hordeWon)
        EndBattleground(allianceWon ? TEAM_ALLIANCE : TEAM_HORDE);
}

void BattlegroundAZ::UpdatePointsState()
{
    float const radius = sAzsharaCrater->captureRadius;

    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        _playersCount[p][TEAM_ALLIANCE] = _playersCount[p][TEAM_HORDE] = 0;
        _lastPlayerAtPoint[p].Clear();
    }

    for (auto const& [guid, player] : GetPlayers())
    {
        player->SendUpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_SHOW, 0);
        if (!player->CanCaptureTowerPoint())
            continue;

        for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
        {
            AzPosition const& b = sAzsharaCrater->Get(AZ_POS_BASE_FIRST + p);
            if (player->GetExactDist(b.x, b.y, b.z) > radius)
                continue;

            player->SendUpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_SHOW, 1);
            player->SendUpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_PERCENT_GREY, AZ_BAR_PERCENT_GREY);
            player->SendUpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_STATUS, _barStatus[p]);
            ++_playersCount[p][player->GetTeamId()];
            _lastPlayerAtPoint[p] = player->GetGUID();
        }
    }

    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        int32 diff = _playersCount[p][TEAM_ALLIANCE] - _playersCount[p][TEAM_HORDE];
        diff = std::max<int32>(std::min<int32>(diff, AZ_POINT_MAX_CAPTURERS_COUNT), -AZ_POINT_MAX_CAPTURERS_COUNT);
        int32 bar = std::max<int32>(std::min<int32>(_barStatus[p] + diff, AZ_BAR_ALI_CONTROLLED), AZ_BAR_HORDE_CONTROLLED);
        _barStatus[p] = int8(bar);

        TeamId newOwner = TEAM_NEUTRAL;
        if (_barStatus[p] <= AZ_BAR_NEUTRAL_LOW)
            newOwner = TEAM_HORDE;
        else if (_barStatus[p] >= AZ_BAR_NEUTRAL_HIGH)
            newOwner = TEAM_ALLIANCE;

        if (newOwner != _owner[p])
        {
            Player* who = ObjectAccessor::FindPlayer(_lastPlayerAtPoint[p]);
            if (_owner[p] == TEAM_NEUTRAL)
                EventTeamCapturedPoint(who, newOwner, p);
            else if (newOwner == TEAM_NEUTRAL)
                EventTeamLostPoint(who, p);
        }
    }
}

void BattlegroundAZ::CheckFlagTurnIn()
{
    if (_flagState != AZ_FLAG_STATE_ON_PLAYER || !_flagKeeperGUID)
        return;

    Player* carrier = ObjectAccessor::FindPlayer(_flagKeeperGUID);
    if (!carrier || !carrier->IsAlive() || carrier->GetMapId() != GetMapId())
        return;

    float const r = sAzsharaCrater->flagCaptureRadius;
    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        if (_owner[p] != carrier->GetTeamId())
            continue;
        AzPosition const& b = sAzsharaCrater->Get(AZ_POS_BASE_FIRST + p);
        if (carrier->GetExactDist2d(b.x, b.y) <= r && std::fabs(carrier->GetPositionZ() - b.z) <= 10.0f)
        {
            EventPlayerCapturedFlag(carrier, p);
            return;
        }
    }
}

void BattlegroundAZ::EndBattleground(TeamId winnerTeamId)
{
    RewardHonorToTeam(GetBonusHonorFromKill(1), winnerTeamId);
    RewardHonorToTeam(GetBonusHonorFromKill(1), TEAM_ALLIANCE);
    RewardHonorToTeam(GetBonusHonorFromKill(1), TEAM_HORDE);
    Battleground::EndBattleground(winnerTeamId);
}

void BattlegroundAZ::UpdatePointsCount()
{
    UpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_ALLIANCE_BASE, _ownedPointsCount[TEAM_ALLIANCE]);
    UpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_HORDE_BASE, _ownedPointsCount[TEAM_HORDE]);
}

void BattlegroundAZ::UpdatePointsIcons(uint32 point)
{
    if (_owner[point] != TEAM_NEUTRAL)
    {
        UpdateWorldState(AZ_POINT_ICONS[point].uncontrolled, 0);
        UpdateWorldState(AZ_POINT_ICONS[point].alliance, _owner[point] == TEAM_ALLIANCE);
        UpdateWorldState(AZ_POINT_ICONS[point].horde, _owner[point] == TEAM_HORDE);
    }
    else
    {
        UpdateWorldState(AZ_POINT_ICONS[point].alliance, 0);
        UpdateWorldState(AZ_POINT_ICONS[point].horde, 0);
        UpdateWorldState(AZ_POINT_ICONS[point].uncontrolled, 1);
    }
}

void BattlegroundAZ::AddPlayer(Player* player)
{
    Battleground::AddPlayer(player);
    PlayerScores.emplace(player->GetGUID().GetCounter(), new BattlegroundAZScore(player->GetGUID()));
    SendAllWorldStates(player);
}

void BattlegroundAZ::RemovePlayer(Player* player)
{
    if (GetFlagPickerGUID() == player->GetGUID())
        EventPlayerDroppedFlag(player);
}

void BattlegroundAZ::HandleKillPlayer(Player* player, Player* killer)
{
    if (GetStatus() != STATUS_IN_PROGRESS)
        return;

    Battleground::HandleKillPlayer(player, killer);
    EventPlayerDroppedFlag(player);
}

void BattlegroundAZ::RespawnFlag()
{
    if (_flagState != AZ_FLAG_STATE_ON_BASE)
        return;

    if (_flagCapturedObject >= 0)
        SpawnBGObject(_flagCapturedObject, RESPAWN_ONE_DAY);
    _flagCapturedObject = -1;

    SpawnBGObject(AZ_OBJECT_FLAG_CENTER, RESPAWN_IMMEDIATELY);
    Announce("The flag has been reset!", CHAT_MSG_BG_SYSTEM_NEUTRAL);
    PlaySoundToAll(AZ_SOUND_FLAG_RESET);
    UpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_FLAG, 1);
}

void BattlegroundAZ::RespawnFlagAfterDrop()
{
    if (_flagState != AZ_FLAG_STATE_ON_GROUND)
        return;

    _flagState = AZ_FLAG_STATE_ON_BASE;
    RespawnFlag();
    if (GameObject* flag = FindBgMap()->GetGameObject(GetDroppedFlagGUID()))
        flag->Delete();
    SetDroppedFlagGUID(ObjectGuid::Empty);
}

void BattlegroundAZ::EventPlayerDroppedFlag(Player* player)
{
    if (GetFlagPickerGUID() != player->GetGUID())
        return;

    _flagKeeperGUID.Clear();
    player->RemoveAurasDueToSpell(AZ_SPELL_FLAG);
    if (GetStatus() != STATUS_IN_PROGRESS)
        return;

    _flagState = AZ_FLAG_STATE_ON_GROUND;
    _bgEvents.RescheduleEvent(AZ_EVENT_FLAG_ON_GROUND, AZ_FLAG_ON_GROUND_TIME);

    player->CastSpell(player, SPELL_RECENTLY_DROPPED_FLAG, true);
    player->CastSpell(player, AZ_SPELL_DROPPED_FLAG, true);

    Announce("The flag has been dropped!", TeamChat(player->GetTeamId()));
}

void BattlegroundAZ::EventPlayerClickedOnFlag(Player* player, GameObject* gameObject)
{
    if (GetStatus() != STATUS_IN_PROGRESS || GetFlagPickerGUID() || !player->IsWithinDistInMap(gameObject, 10.0f))
        return;

    _flagState = AZ_FLAG_STATE_ON_PLAYER;
    SpawnBGObject(AZ_OBJECT_FLAG_CENTER, RESPAWN_ONE_DAY);
    _flagKeeperGUID = player->GetGUID();
    SetDroppedFlagGUID(ObjectGuid::Empty);

    player->CastSpell(player, AZ_SPELL_FLAG, true);
    player->RemoveAurasWithInterruptFlags(AURA_INTERRUPT_FLAG_ENTER_PVP_COMBAT);

    PlaySoundToAll(player->GetTeamId() == TEAM_ALLIANCE ? AZ_SOUND_FLAG_PICKED_UP_ALLIANCE : AZ_SOUND_FLAG_PICKED_UP_HORDE);
    UpdateWorldState(WORLD_STATE_BATTLEGROUND_EY_FLAG, 0);

    Announce(Acore::StringFormat("{} has taken the flag!", player->GetName()), TeamChat(player->GetTeamId()), player);
}

void BattlegroundAZ::SpawnBanner(uint32 point, TeamId teamId, uint32 respawn)
{
    uint32 first = teamId == TEAM_ALLIANCE ? AZ_OBJECT_A_BANNER_FIRST : teamId == TEAM_HORDE ? AZ_OBJECT_H_BANNER_FIRST : AZ_OBJECT_N_BANNER_FIRST;
    SpawnBGObject(first + point, respawn);
}

void BattlegroundAZ::EventTeamLostPoint(Player* player, uint32 point)
{
    TeamId oldTeamId = _owner[point];
    if (oldTeamId == TEAM_NEUTRAL)
        return;

    --_ownedPointsCount[oldTeamId];
    SpawnBanner(point, oldTeamId, RESPAWN_ONE_DAY);
    SpawnBanner(point, TEAM_NEUTRAL, RESPAWN_IMMEDIATELY);
    Announce(Acore::StringFormat("{} has lost the {}!", TeamName(oldTeamId), AZ_POINT_DEFS[point].name), TeamChat(oldTeamId), player);

    _owner[point] = TEAM_NEUTRAL;

    UpdatePointsIcons(point);
    UpdatePointsCount();
    DelCreature(AZ_TRIGGER_FIRST + point);

    _reviveEvents.AddEventAtOffset([this, point]()
    {
        RelocateDeadPlayers(BgCreatures[AZ_SPIRIT_BASE_FIRST + point]);
        DelCreature(AZ_SPIRIT_BASE_FIRST + point);
    }, 500ms);
}

void BattlegroundAZ::EventTeamCapturedPoint(Player* player, TeamId teamId, uint32 point)
{
    SpawnBanner(point, TEAM_NEUTRAL, RESPAWN_ONE_DAY);
    SpawnBanner(point, teamId, RESPAWN_IMMEDIATELY);
    ++_ownedPointsCount[teamId];
    Announce(Acore::StringFormat("{} has taken the {}!", TeamName(teamId), AZ_POINT_DEFS[point].name), TeamChat(teamId), player);

    _owner[point] = teamId;

    if (GraveyardStruct const* sg = sGraveyard->GetGraveyard(AZ_GY_BASE_FIRST + point))
        AddSpiritGuide(AZ_SPIRIT_BASE_FIRST + point, sg->x, sg->y, sg->z, sAzsharaCrater->Get(AZ_POS_GY_FIRST + point).o, teamId);

    UpdatePointsIcons(point);
    UpdatePointsCount();

    AzPosition const& b = sAzsharaCrater->Get(AZ_POS_BASE_FIRST + point);
    Creature* trigger = GetBgMap()->GetCreature(BgCreatures[AZ_TRIGGER_FIRST + point]);
    if (!trigger)
        trigger = AddCreature(WORLD_TRIGGER, AZ_TRIGGER_FIRST + point, b.x, b.y, b.z, b.o);

    if (trigger)
    {
        trigger->SetFaction(teamId == TEAM_ALLIANCE ? FACTION_ALLIANCE_GENERIC : FACTION_HORDE_GENERIC);
        trigger->CastSpell(trigger, SPELL_HONORABLE_DEFENDER_25Y, true);
    }
}

void BattlegroundAZ::EventPlayerCapturedFlag(Player* player, uint32 point)
{
    _flagKeeperGUID.Clear();
    _flagState = AZ_FLAG_STATE_ON_BASE;
    player->RemoveAurasDueToSpell(AZ_SPELL_FLAG);
    player->RemoveAurasWithInterruptFlags(AURA_INTERRUPT_FLAG_ENTER_PVP_COMBAT);

    _flagCapturedObject = AZ_OBJECT_FLAG_BASE_FIRST + point;
    SpawnBGObject(_flagCapturedObject, RESPAWN_IMMEDIATELY);
    _bgEvents.RescheduleEvent(AZ_EVENT_RESPAWN_FLAG, AZ_FLAG_RESPAWN_TIME);

    TeamId team = player->GetTeamId();
    PlaySoundToAll(team == TEAM_ALLIANCE ? AZ_SOUND_FLAG_CAPTURED_ALLIANCE : AZ_SOUND_FLAG_CAPTURED_HORDE);
    Announce(Acore::StringFormat("{} has captured the flag at the {}!", player->GetName(), AZ_POINT_DEFS[point].name), TeamChat(team), player);

    UpdatePlayerScore(player, SCORE_FLAG_CAPTURES, 1);
    if (_ownedPointsCount[team] > 0)
        AddPoints(team, AZ_FlagPoints[_ownedPointsCount[team] - 1]);
    CheckVictory();
}

bool BattlegroundAZ::UpdatePlayerScore(Player* player, uint32 type, uint32 value, bool doAddHonor)
{
    // No achievement credit: EY's flag criteria (objective 183) belong to Eye of the Storm.
    return Battleground::UpdatePlayerScore(player, type, value, doAddHonor);
}

void BattlegroundAZ::FillInitialWorldStates(WorldPackets::WorldState::InitWorldStates& packet)
{
    packet.Worldstates.reserve(packet.Worldstates.size() + 22);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_HORDE_BASE, _ownedPointsCount[TEAM_HORDE]);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_ALLIANCE_BASE, _ownedPointsCount[TEAM_ALLIANCE]);
    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        packet.Worldstates.emplace_back(AZ_POINT_ICONS[p].horde, _owner[p] == TEAM_HORDE);
        packet.Worldstates.emplace_back(AZ_POINT_ICONS[p].alliance, _owner[p] == TEAM_ALLIANCE);
        packet.Worldstates.emplace_back(AZ_POINT_ICONS[p].uncontrolled, _owner[p] == TEAM_NEUTRAL);
    }
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_FLAG, _flagState == AZ_FLAG_STATE_ON_BASE);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_FLAG_STATE_HORDE, 1);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_FLAG_STATE_ALLIANCE, 1);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_HORDE_RESOURCES, GetTeamScore(TEAM_HORDE));
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_ALLIANCE_RESOURCES, GetTeamScore(TEAM_ALLIANCE));
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_SHOW, 0);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_PERCENT_GREY, 0);
    packet.Worldstates.emplace_back(WORLD_STATE_BATTLEGROUND_EY_PROGRESS_BAR_STATUS, 0);
}

void BattlegroundAZ::SendAllWorldStates(Player* player)
{
    WorldPackets::WorldState::InitWorldStates packet;
    FillInitialWorldStates(packet);
    for (auto const& ws : packet.Worldstates)
        player->SendUpdateWorldState(uint32(ws.VariableID), uint32(ws.Value));
}

GraveyardStruct const* BattlegroundAZ::GetClosestGraveyard(Player* player)
{
    GraveyardStruct const* nearest = sGraveyard->GetGraveyard(player->GetTeamId() == TEAM_ALLIANCE ? AZ_GY_START_ALLIANCE : AZ_GY_START_HORDE);
    if (!nearest)
        return Battleground::GetClosestGraveyard(player);

    float const pX = player->GetPositionX(), pY = player->GetPositionY(), pZ = player->GetPositionZ();
    auto distSq = [&](GraveyardStruct const* e) { return (e->x - pX) * (e->x - pX) + (e->y - pY) * (e->y - pY) + (e->z - pZ) * (e->z - pZ); };
    float minDist = distSq(nearest);

    for (uint32 p = 0; p < AZ_POINTS_MAX; ++p)
    {
        if (_owner[p] != player->GetTeamId())
            continue;
        if (GraveyardStruct const* e = sGraveyard->GetGraveyard(AZ_GY_BASE_FIRST + p))
        {
            float d = distSq(e);
            if (d < minDist)
            {
                minDist = d;
                nearest = e;
            }
        }
    }
    return nearest;
}

bool BattlegroundAZ::AllNodesConrolledByTeam(TeamId teamId) const
{
    return _ownedPointsCount[teamId] == AZ_POINTS_MAX;
}

TeamId BattlegroundAZ::GetPrematureWinner()
{
    if (GetTeamScore(TEAM_ALLIANCE) > GetTeamScore(TEAM_HORDE))
        return TEAM_ALLIANCE;
    return GetTeamScore(TEAM_HORDE) > GetTeamScore(TEAM_ALLIANCE) ? TEAM_HORDE : Battleground::GetPrematureWinner();
}

void BattlegroundAZ::Announce(std::string const& text, ChatMsg type, Player* source)
{
    WorldPacket data;
    ChatHandler::BuildChatPacket(data, type, LANG_UNIVERSAL, source, nullptr, text);
    SendPacketToAll(&data);
}
