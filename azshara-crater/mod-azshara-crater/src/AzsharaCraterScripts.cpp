/*
 * mod-azshara-crater - registration, config, positions, hooks and GM commands.
 */

#include "BattlegroundAZ.h"
#include "BattlegroundMgr.h"
#include "BattlegroundQueue.h"
#include "Chat.h"
#include "CommandScript.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "GameGraveyard.h"
#include "GameObject.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "WorldSession.h"

using namespace Acore::ChatCommands;

// ---------------------------------------------------------------- data

AzsharaCraterData* AzsharaCraterData::instance()
{
    static AzsharaCraterData inst;
    return &inst;
}

void AzsharaCraterData::LoadConfig()
{
    enabled           = sConfigMgr->GetOption<bool>("AzsharaCrater.Enable", true);
    maxScore          = sConfigMgr->GetOption<uint32>("AzsharaCrater.MaxScore", 1600);
    warnScore         = sConfigMgr->GetOption<uint32>("AzsharaCrater.WarningScore", 1400);
    captureRadius     = sConfigMgr->GetOption<float>("AzsharaCrater.CaptureRadius", 50.0f);
    flagCaptureRadius = sConfigMgr->GetOption<float>("AzsharaCrater.FlagCaptureRadius", 6.0f);
    spawnBuffs        = sConfigMgr->GetOption<bool>("AzsharaCrater.SpawnBuffs", true);
    if (!maxScore)
        maxScore = 1600;
}

std::string AzsharaCraterData::KeyName(uint32 idx)
{
    if (idx == AZ_POS_START_ALLIANCE) return "start_alliance";
    if (idx == AZ_POS_START_HORDE)    return "start_horde";
    if (idx == AZ_POS_FLAG_CENTER)    return "flag_center";
    if (idx >= AZ_POS_BASE_FIRST && idx < AZ_POS_GY_FIRST)   return std::string("base_") + AZ_POINT_DEFS[idx - AZ_POS_BASE_FIRST].key;
    if (idx >= AZ_POS_GY_FIRST && idx < AZ_POS_BUFF_FIRST)   return std::string("gy_") + AZ_POINT_DEFS[idx - AZ_POS_GY_FIRST].key;
    if (idx >= AZ_POS_BUFF_FIRST && idx < AZ_POS_MAX)        return std::string("buff_") + AZ_POINT_DEFS[idx - AZ_POS_BUFF_FIRST].key;
    return "";
}

int32 AzsharaCraterData::KeyIndex(std::string const& key)
{
    for (uint32 i = 0; i < AZ_POS_MAX; ++i)
        if (KeyName(i) == key)
            return int32(i);
    return -1;
}

uint32 AzsharaCraterData::GraveyardIdForKey(uint32 idx)
{
    if (idx == AZ_POS_START_ALLIANCE) return AZ_GY_START_ALLIANCE;
    if (idx == AZ_POS_START_HORDE)    return AZ_GY_START_HORDE;
    if (idx >= AZ_POS_GY_FIRST && idx < AZ_POS_BUFF_FIRST) return AZ_GY_BASE_FIRST + (idx - AZ_POS_GY_FIRST);
    return 0;
}

void AzsharaCraterData::LoadPositions()
{
    _pos = {};
    QueryResult result = WorldDatabase.Query("SELECT pos_key, x, y, z, o, recorded FROM azshara_crater_position");
    if (!result)
    {
        LOG_ERROR("module", "Azshara Crater: table world.azshara_crater_position is missing or empty (import azshara-crater/sql/world/60_azshara_crater.sql).");
        return;
    }

    do
    {
        Field* f = result->Fetch();
        int32 idx = KeyIndex(f[0].Get<std::string>());
        if (idx < 0)
        {
            LOG_WARN("module", "Azshara Crater: unknown pos_key '{}' ignored.", f[0].Get<std::string>());
            continue;
        }
        AzPosition p;
        p.x = f[1].Get<float>();
        p.y = f[2].Get<float>();
        p.z = f[3].Get<float>();
        p.o = f[4].Get<float>();
        p.recorded = f[5].Get<uint8>() != 0;
        _pos[idx] = p;
    } while (result->NextRow());
}

bool AzsharaCraterData::PositionsReady(std::string* missing) const
{
    std::string out;
    for (uint32 i = 0; i < AZ_POS_REQUIRED; ++i)
        if (!_pos[i].recorded)
            out += (out.empty() ? "" : ", ") + KeyName(i);
    if (missing)
        *missing = out;
    return out.empty();
}

// ---------------------------------------------------------------- core registration
// BattlegroundMgr keeps its battleground classes in public static maps that the core fills at static-init time
// and reads in LoadBattlegroundTemplates() (World::SetInitialWorldSettings). Script loaders run earlier (Main.cpp:
// sScriptMgr->Initialize()), so adding our entries here is enough - no core patch is needed for registration.
// IMPORTANT: if battleground_template has a row for type 20 and BattlemasterList has id 20 but this module is not
// compiled in, CreateBattleground() hits ASSERT(bg) at startup. Remove the SQL (69_rollback) when you drop the module.
static void RegisterAzsharaCraterBattleground()
{
    BattlegroundMgr::bgtypeToBattleground[BATTLEGROUND_AZ] = new BattlegroundAZ;
    BattlegroundMgr::bgTypeToTemplate[BATTLEGROUND_AZ] = [](Battleground* bg_t) -> Battleground* { return new BattlegroundAZ(*static_cast<BattlegroundAZ*>(bg_t)); };
    BattlegroundMgr::bgToQueue[BATTLEGROUND_AZ] = BATTLEGROUND_QUEUE_AZ;
    BattlegroundMgr::queueToBg[BATTLEGROUND_QUEUE_AZ] = BATTLEGROUND_AZ;

    // Dropped flag (184142, FLAGDROP): GameObject::Use() only forwards it for BATTLEGROUND_EY unless an entry is
    // registered here. Keep EY working exactly as before and add ours.
    GameObject::gameObjectToEventFlag[AZ_GO_FLAG_DROP] = [](Player* player, GameObject* go, Battleground* bg)
    {
        BattlegroundTypeId t = bg->GetBgTypeID(true);
        if (t == BATTLEGROUND_EY || t == BATTLEGROUND_AZ)
            bg->EventPlayerClickedOnFlag(player, go);
    };
}

static BattlegroundAZ* GetAZ(Player* player)
{
    Battleground* bg = player ? player->GetBattleground() : nullptr;
    if (!bg || bg->GetBgTypeID(true) != BATTLEGROUND_AZ)
        return nullptr;
    return static_cast<BattlegroundAZ*>(bg);
}

// ---------------------------------------------------------------- scripts

class AzsharaCrater_WorldScript : public WorldScript
{
public:
    AzsharaCrater_WorldScript() : WorldScript("AzsharaCrater_WorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        sAzsharaCrater->LoadConfig();
    }

    void OnStartup() override
    {
        sAzsharaCrater->LoadPositions();
        std::string missing;
        if (!sBattlegroundMgr->GetBattlegroundTemplate(BATTLEGROUND_AZ))
            LOG_WARN("module", "Azshara Crater: battleground template {} not loaded (battleground_template row, battlemasterlist_dbc row or disables?). Queue closed.", uint32(BATTLEGROUND_AZ));
        else if (!sAzsharaCrater->PositionsReady(&missing))
            LOG_ERROR("module", "Azshara Crater: queue closed until these positions are recorded: {}. Use .azshara mark <key> (POSITIONS.md).", missing);
        else
            LOG_INFO("module", "Azshara Crater: ready (type {}, queue {}, map {}).", uint32(BATTLEGROUND_AZ), uint32(BATTLEGROUND_QUEUE_AZ), MAP_AZSHARA_CRATER);
    }
};

class AzsharaCrater_BGScript : public AllBattlegroundScript
{
public:
    AzsharaCrater_BGScript() : AllBattlegroundScript("AzsharaCrater_BGScript", { ALLBATTLEGROUNDHOOK_ON_QUEUE_UPDATE_VALIDITY }) { }

    bool OnQueueUpdateValidity(BattlegroundQueue* queue, uint32 /*diff*/, BattlegroundTypeId bgTypeId, BattlegroundBracketId /*bracket*/,
        uint8 /*arenaType*/, bool /*isRated*/, uint32 /*arenaRating*/) override
    {
        if (queue != &sBattlegroundMgr->GetBattlegroundQueue(BATTLEGROUND_QUEUE_AZ))
            return true;

        // BattlegroundMgr::Update() sweeps every queue id >= BATTLEGROUND_QUEUE_2v2 (8) as a rated arena queue with
        // BATTLEGROUND_AA. Our queue id is 16, so refuse that sweep; only real Azshara Crater updates pass.
        if (bgTypeId != BATTLEGROUND_AZ)
            return false;

        // Do not form matches until the module is enabled and every required position is recorded.
        return sAzsharaCrater->enabled && sAzsharaCrater->PositionsReady();
    }
};

class AzsharaCrater_PlayerScript : public PlayerScript
{
public:
    AzsharaCrater_PlayerScript() : PlayerScript("AzsharaCrater_PlayerScript", { PLAYERHOOK_ON_UPDATE_ZONE }) { }

    // Player::SendInitWorldStates() has no case for zone 268, so after every SMSG_INIT_WORLD_STATES resend ours.
    void OnPlayerUpdateZone(Player* player, uint32 /*newZone*/, uint32 /*newArea*/) override
    {
        if (BattlegroundAZ* bg = GetAZ(player))
            bg->SendAllWorldStates(player);
    }
};

class AzsharaCrater_CommandScript : public CommandScript
{
public:
    AzsharaCrater_CommandScript() : CommandScript("AzsharaCrater_CommandScript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable azTable =
        {
            { "status", HandleStatus, SEC_GAMEMASTER,    Console::Yes },
            { "mark",   HandleMark,   SEC_ADMINISTRATOR, Console::No  },
            { "go",     HandleGo,     SEC_GAMEMASTER,    Console::No  },
            { "reload", HandleReload, SEC_ADMINISTRATOR, Console::Yes },
        };
        static ChatCommandTable commandTable =
        {
            { "azshara", azTable },
        };
        return commandTable;
    }

    static bool HandleStatus(ChatHandler* handler)
    {
        handler->PSendSysMessage("Azshara Crater: type {}, queue {}, map {}, template {}, module {}.", uint32(BATTLEGROUND_AZ), uint32(BATTLEGROUND_QUEUE_AZ),
            MAP_AZSHARA_CRATER, sBattlegroundMgr->GetBattlegroundTemplate(BATTLEGROUND_AZ) ? "loaded" : "NOT loaded", sAzsharaCrater->enabled ? "enabled" : "disabled");
        for (uint32 i = 0; i < AZ_POS_MAX; ++i)
        {
            AzPosition const& p = sAzsharaCrater->Get(i);
            handler->PSendSysMessage("  {:<15} {} {:.2f} {:.2f} {:.2f} o={:.3f}{}", AzsharaCraterData::KeyName(i), p.recorded ? "OK     " : "MISSING",
                p.x, p.y, p.z, p.o, i >= AZ_POS_REQUIRED ? " (optional)" : "");
        }
        std::string missing;
        handler->PSendSysMessage(sAzsharaCrater->PositionsReady(&missing) ? "All required positions recorded." : "Still missing: {}", missing);
        return true;
    }

    // .azshara mark <key>  - stores the GM's current position (map 37 only) in azshara_crater_position and, for start/gy
    // keys, in game_graveyard. Graveyards and start locations are read at startup, so restart after marking those.
    static bool HandleMark(ChatHandler* handler, std::string key)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;
        int32 idx = AzsharaCraterData::KeyIndex(key);
        if (idx < 0)
        {
            handler->SendErrorMessage("Unknown key. Use .azshara status for the list.");
            return false;
        }
        if (p->GetMapId() != MAP_AZSHARA_CRATER)
        {
            handler->SendErrorMessage("You must be on map 37 (Azshara Crater) to record a position.");
            return false;
        }

        AzPosition pos;
        pos.x = p->GetPositionX(); pos.y = p->GetPositionY(); pos.z = p->GetPositionZ(); pos.o = p->GetOrientation();
        pos.recorded = true;
        sAzsharaCrater->Set(idx, pos);

        WorldDatabase.Execute("UPDATE azshara_crater_position SET x = {}, y = {}, z = {}, o = {}, recorded = 1, recorded_by = '{}' WHERE pos_key = '{}'",
            pos.x, pos.y, pos.z, pos.o, p->GetName(), key);
        if (uint32 gy = AzsharaCraterData::GraveyardIdForKey(idx))
            WorldDatabase.Execute("UPDATE game_graveyard SET Map = {}, x = {}, y = {}, z = {} WHERE ID = {}", MAP_AZSHARA_CRATER, pos.x, pos.y, pos.z, gy);
        if (idx == AZ_POS_START_ALLIANCE)
            WorldDatabase.Execute("UPDATE battleground_template SET AllianceStartO = {} WHERE ID = {}", pos.o, uint32(BATTLEGROUND_AZ));
        else if (idx == AZ_POS_START_HORDE)
            WorldDatabase.Execute("UPDATE battleground_template SET HordeStartO = {} WHERE ID = {}", pos.o, uint32(BATTLEGROUND_AZ));

        handler->PSendSysMessage("Recorded {} = {:.2f} {:.2f} {:.2f} o={:.3f}{}", key, pos.x, pos.y, pos.z, pos.o,
            AzsharaCraterData::GraveyardIdForKey(idx) ? " (also game_graveyard; restart the worldserver to apply)" : "");
        return true;
    }

    static bool HandleGo(ChatHandler* handler, std::string key)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;
        int32 idx = AzsharaCraterData::KeyIndex(key);
        if (idx < 0)
        {
            handler->SendErrorMessage("Unknown key. Use .azshara status for the list.");
            return false;
        }
        AzPosition const& pos = sAzsharaCrater->Get(idx);
        if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
        {
            handler->SendErrorMessage("That key has no coordinates yet.");
            return false;
        }
        // Works while map 37 is still a normal map. After the map_dbc override it is a battleground map and the core
        // refuses teleports into it from outside a battleground; then use this from inside a test match.
        p->TeleportTo(MAP_AZSHARA_CRATER, pos.x, pos.y, pos.z, pos.o);
        return true;
    }

    static bool HandleReload(ChatHandler* handler)
    {
        sAzsharaCrater->LoadPositions();
        std::string missing;
        handler->PSendSysMessage(sAzsharaCrater->PositionsReady(&missing) ? "Positions reloaded, all required present." : "Positions reloaded, missing: {}", missing);
        return true;
    }
};

void AddAzsharaCraterScripts()
{
    RegisterAzsharaCraterBattleground();
    new AzsharaCrater_WorldScript();
    new AzsharaCrater_BGScript();
    new AzsharaCrater_PlayerScript();
    new AzsharaCrater_CommandScript();
}
