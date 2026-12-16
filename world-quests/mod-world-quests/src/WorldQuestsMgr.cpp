/*
 * mod-world-quests : manager (data, rotation, gating, rewards, camp credit, rare respawn, defend events, fence)
 */
#include "WorldQuests.h"

#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Group.h"
#include "Item.h"
#include "Log.h"
#include "Mail.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PoolMgr.h"
#include "QuestDef.h"
#include "Random.h"
#include "StringConvert.h"
#include "TemporarySummon.h"
#include "Tokenize.h"
#include "WorldSession.h"
#include "WorldState.h"
#include "WorldStateDefines.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>

// Optional link to mod-mythic-plus-classic (weak: resolves to nullptr when that module is not compiled in).
extern "C" int MythicPlusApi_GrantOrBumpKey(Player* player, uint8 maxBumpLevel, char* out, size_t outLen) __attribute__((weak));

namespace WorldQuests
{
namespace
{
    std::vector<uint32> ParseIds(std::string const& s)
    {
        std::vector<uint32> out;
        for (std::string_view tok : Acore::Tokenize(s, ',', false))
        {
            std::string t(tok);
            t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return c == ' ' || c == '\t'; }), t.end());
            if (Optional<uint32> v = Acore::StringTo<uint32>(t))
                if (*v)
                    out.push_back(*v);
        }
        return out;
    }

    QuestKind KindFromString(std::string const& s)
    {
        if (s == "camp") return KIND_CAMP;
        if (s == "collect") return KIND_COLLECT;
        if (s == "defend") return KIND_DEFEND;
        return KIND_KILL;
    }

    bool TableExists(DatabaseWorkerPool<WorldDatabaseConnection>& db, char const* name)
    {
        return db.Query("SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '{}'", name) != nullptr;
    }

    bool CharTableExists(char const* name)
    {
        return CharacterDatabase.Query("SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '{}'", name) != nullptr;
    }

    // weighted pick without replacement
    template <class Rng>
    int PickWeighted(std::vector<std::pair<uint32, uint32>> const& cand, Rng& rng)
    {
        uint64 total = 0;
        for (auto const& c : cand)
            total += c.second;
        if (!total)
            return -1;
        uint64 roll = std::uniform_int_distribution<uint64>(0, total - 1)(rng);
        for (size_t i = 0; i < cand.size(); ++i)
        {
            if (roll < cand[i].second)
                return int(i);
            roll -= cand[i].second;
        }
        return int(cand.size()) - 1;
    }

    std::string ItemName(uint32 entry)
    {
        if (ItemTemplate const* t = sObjectMgr->GetItemTemplate(entry))
            return t->Name1;
        return "item " + std::to_string(entry);
    }

    char const* EraName(uint8 era)
    {
        switch (era)
        {
            case 0: return "Azeroth (level 60)";
            case 1: return "Outland";
            case 2: return "Northrend";
        }
        return "?";
    }
}

Mgr* Mgr::instance()
{
    static Mgr inst;
    return &inst;
}

bool Mgr::IsBot(Player const* p)
{
    // mod-playerbots creates bot sessions without a socket; the core labels them "headless" (same test as mod-mythic-plus-classic).
    if (!p || !p->GetSession())
        return true;
    return p->GetSession()->GetRemoteAddress() == "headless";
}

void Mgr::Say(Player* p, std::string const& msg) const
{
    if (p && p->GetSession() && !IsBot(p))
        ChatHandler(p->GetSession()).SendSysMessage("|cff00ccff[World Quests]|r " + msg);
}

std::shared_ptr<Data const> Mgr::Snap() const
{
    std::lock_guard<std::mutex> g(_snapLock);
    return _data;
}

void Mgr::LoadConfig()
{
    _enabled          = sConfigMgr->GetOption<bool>("WorldQuests.Enable", true);
    _autoTurnIn       = sConfigMgr->GetOption<bool>("WorldQuests.AutoTurnIn", true);
    _botRewards       = sConfigMgr->GetOption<bool>("WorldQuests.BotExtraRewards", false);
    _hideLowerEras    = sConfigMgr->GetOption<bool>("WorldQuests.HideLowerEras", false);
    _announceLogin    = sConfigMgr->GetOption<bool>("WorldQuests.AnnounceOnLogin", true);
    _respawnOnAccept  = sConfigMgr->GetOption<bool>("WorldQuests.RespawnRareOnAccept", true);
    _respawnCooldown  = sConfigMgr->GetOption<uint32>("WorldQuests.RespawnRareCooldown", 300);
    _gatingMode       = sConfigMgr->GetOption<std::string>("WorldQuests.Gating", "auto");
    _outlandState     = sConfigMgr->GetOption<uint32>("WorldQuests.Gating.OutlandState", 8);
    _northrendState   = sConfigMgr->GetOption<uint32>("WorldQuests.Gating.NorthrendState", 13);
    _outlandLevel     = sConfigMgr->GetOption<uint32>("WorldQuests.Gating.OutlandLevel", 60);
    _northrendLevel   = sConfigMgr->GetOption<uint32>("WorldQuests.Gating.NorthrendLevel", 68);
    _dailyCount[0]    = sConfigMgr->GetOption<uint32>("WorldQuests.Daily.Vanilla", 6);
    _dailyCount[1]    = sConfigMgr->GetOption<uint32>("WorldQuests.Daily.Outland", 5);
    _dailyCount[2]    = sConfigMgr->GetOption<uint32>("WorldQuests.Daily.Northrend", 5);
    _emissaryMinPerDay = sConfigMgr->GetOption<uint32>("WorldQuests.Daily.EmissaryZoneMin", 2);
    _maxPerZone       = sConfigMgr->GetOption<uint32>("WorldQuests.Daily.MaxPerZone", 2);
    _creditGroup      = sConfigMgr->GetOption<bool>("WorldQuests.Camp.GroupCredit", true);
    _creditRange      = sConfigMgr->GetOption<float>("WorldQuests.Camp.GroupCreditRange", 74.0f);
    _keystoneEnabled  = sConfigMgr->GetOption<bool>("WorldQuests.Keystone.Enable", true);
    _keystoneMult     = sConfigMgr->GetOption<float>("WorldQuests.Keystone.ChanceMultiplier", 1.0f);
    _keystoneMaxBump  = sConfigMgr->GetOption<uint32>("WorldQuests.Keystone.MaxBumpLevel", 10);
    _keystoneMinLevel = sConfigMgr->GetOption<uint32>("WorldQuests.Keystone.MinLevel", 60);
    _materialGuard    = sConfigMgr->GetOption<bool>("WorldQuests.Rewards.LegendaryEraGuard", true);
    _fenceEnabled     = sConfigMgr->GetOption<bool>("WorldQuests.Fence.Enable", true);
    _fenceTiers       = sConfigMgr->GetOption<std::string>("WorldQuests.Fence.Tiers", "C,B");
    _markGoldValue    = std::max<uint32>(1, sConfigMgr->GetOption<uint32>("WorldQuests.Fence.MarkGoldValue", 100));
    _fenceItems       = sConfigMgr->GetOption<uint32>("WorldQuests.Fence.ItemsPerWeek", 6);
    _fencePerWeek     = sConfigMgr->GetOption<uint32>("WorldQuests.Fence.PurchasesPerWeek", 2);
    _fenceSkipActiveAuctions = sConfigMgr->GetOption<bool>("WorldQuests.Fence.SkipActiveAuctions", true);

    _noIpStateByLevel.clear();
    std::string map = sConfigMgr->GetOption<std::string>("WorldQuests.Rewards.NoIpStateByLevel", "61:8,70:12,71:13,80:16");
    for (std::string_view pair : Acore::Tokenize(map, ',', false))
    {
        std::string s(pair);
        size_t c = s.find(':');
        if (c == std::string::npos)
            continue;
        Optional<uint32> lvl = Acore::StringTo<uint32>(s.substr(0, c));
        Optional<uint32> st = Acore::StringTo<uint32>(s.substr(c + 1));
        if (lvl && st)
            _noIpStateByLevel.emplace_back(*lvl, uint8(std::min<uint32>(*st, IP_MAX_STATE)));
    }
    std::sort(_noIpStateByLevel.begin(), _noIpStateByLevel.end());

    { std::lock_guard<std::mutex> g(_fenceLock); _fenceWeek = 0; }
}

void Mgr::LoadAll()
{
    auto d = std::make_shared<Data>();

    if (!TableExists(WorldDatabase, "wq_quest_pool"))
    {
        LOG_ERROR("module", "mod-world-quests: table wq_quest_pool is missing - run tools/install_sql.sh. Module idle.");
        std::lock_guard<std::mutex> g(_snapLock);
        _data = d;
        return;
    }

    // ---- quest pool (only rows that also exist in quest_template count)
    if (QueryResult r = WorldDatabase.Query("SELECT quest_id, era, zone_id, zone_name, zone_group, type, title, target_entries, event_id, reward_group, keystone_chance, weight FROM wq_quest_pool WHERE enabled = 1"))
    {
        do
        {
            Field* f = r->Fetch();
            PoolQuest q;
            q.questId = f[0].Get<uint32>();
            if (!IsWorldQuest(q.questId) || !sObjectMgr->GetQuestTemplate(q.questId))
            {
                LOG_ERROR("module", "mod-world-quests: pool quest {} is outside 911100-911399 or has no quest_template row (run sql/world/53_wq_generate_quests.sql) - skipped.", q.questId);
                continue;
            }
            q.era = std::min<uint8>(f[1].Get<uint8>(), MAX_ERA - 1);
            q.zoneId = f[2].Get<uint32>();
            q.zoneName = f[3].Get<std::string>();
            q.zoneGroup = f[4].Get<std::string>();
            q.kind = KindFromString(f[5].Get<std::string>());
            q.title = f[6].Get<std::string>();
            q.targets = ParseIds(f[7].Get<std::string>());
            q.eventId = f[8].Get<uint32>();
            q.rewardGroup = f[9].Get<uint32>();
            q.keystoneChance = f[10].Get<float>();
            q.weight = std::max<uint32>(1, f[11].Get<uint32>());
            d->pool[q.questId] = q;
        } while (r->NextRow());
    }

    // ---- emissaries
    if (QueryResult r = WorldDatabase.Query("SELECT quest_id, era, zone_group, title, credit_entry, reward_group, keystone_chance FROM wq_emissary WHERE enabled = 1"))
    {
        do
        {
            Field* f = r->Fetch();
            Emissary e;
            e.questId = f[0].Get<uint32>();
            if (!IsWorldQuest(e.questId) || !sObjectMgr->GetQuestTemplate(e.questId))
                continue;
            e.era = std::min<uint8>(f[1].Get<uint8>(), MAX_ERA - 1);
            e.zoneGroup = f[2].Get<std::string>();
            e.title = f[3].Get<std::string>();
            e.creditEntry = f[4].Get<uint32>();
            e.rewardGroup = f[5].Get<uint32>();
            e.keystoneChance = f[6].Get<float>();
            d->emissaries[e.questId] = e;
        } while (r->NextRow());
    }

    // ---- reward pool
    if (QueryResult r = WorldDatabase.Query("SELECT reward_group, min_ip_state, max_ip_state, item_entry, count_min, count_max, chance FROM wq_reward_pool WHERE enabled = 1"))
    {
        do
        {
            Field* f = r->Fetch();
            RewardRow w;
            w.group = f[0].Get<uint32>();
            w.minState = f[1].Get<uint8>();
            w.maxState = f[2].Get<uint8>();
            w.item = f[3].Get<uint32>();
            w.countMin = std::max<uint32>(1, f[4].Get<uint32>());
            w.countMax = std::max<uint32>(w.countMin, f[5].Get<uint32>());
            w.chance = f[6].Get<float>();
            if (!sObjectMgr->GetItemTemplate(w.item))
            {
                LOG_ERROR("module", "mod-world-quests: wq_reward_pool item {} does not exist - skipped.", w.item);
                continue;
            }
            d->rewards.push_back(w);
        } while (r->NextRow());
    }

    // ---- defend events
    if (QueryResult r = WorldDatabase.Query("SELECT event_id, name, map, pos_x, pos_y, pos_z, radius, spawn_radius, waves, mobs_per_wave, mob_entries, wave_interval, time_limit, cooldown FROM wq_defend_event WHERE enabled = 1"))
    {
        do
        {
            Field* f = r->Fetch();
            DefendEvent e;
            e.id = f[0].Get<uint32>();
            e.name = f[1].Get<std::string>();
            e.mapId = f[2].Get<uint32>();
            e.x = f[3].Get<float>(); e.y = f[4].Get<float>(); e.z = f[5].Get<float>();
            e.radius = f[6].Get<float>();
            e.spawnRadius = f[7].Get<float>();
            e.waves = std::max<uint32>(1, f[8].Get<uint32>());
            e.mobsPerWave = std::max<uint32>(1, f[9].Get<uint32>());
            for (uint32 m : ParseIds(f[10].Get<std::string>()))
                if (sObjectMgr->GetCreatureTemplate(m))
                    e.mobs.push_back(m);
            e.waveIntervalSec = std::max<uint32>(15, f[11].Get<uint32>());
            e.timeLimitSec = std::max<uint32>(60, f[12].Get<uint32>());
            e.cooldownSec = f[13].Get<uint32>();
            if (e.mobs.empty())
            {
                LOG_ERROR("module", "mod-world-quests: defend event {} has no valid mob_entries - skipped.", e.id);
                continue;
            }
            d->eventMaps.insert(e.mapId);
            d->events[e.id] = e;
        } while (r->NextRow());
    }

    // ---- derived lookups
    std::unordered_set<uint32> rareTargets;
    for (auto const& [id, q] : d->pool)
    {
        if (q.kind == KIND_CAMP && q.targets.size() > 1)
            for (size_t i = 1; i < q.targets.size(); ++i)
                d->campByEntry.emplace(q.targets[i], id);
        if (q.kind == KIND_KILL)
            for (uint32 t : q.targets)
                rareTargets.insert(t);
        if (q.kind == KIND_DEFEND)
        {
            if (!d->events.count(q.eventId))
                LOG_ERROR("module", "mod-world-quests: defend quest {} points to missing/disabled event {}.", id, q.eventId);
            d->eventQuests[q.eventId].push_back(id);
        }
    }
    for (auto const& [guid, cd] : sObjectMgr->GetAllCreatureData())
        if (rareTargets.count(cd.id))
            d->rareSpawns[cd.id].emplace_back(cd.mapid, guid);

    d->ipQuestsPresent = sObjectMgr->GetQuestTemplate(IP_QUEST_BASE + 1) != nullptr;

    // ---- legendary-ranks integration: never hand out a material before the rank that first needs it is reachable
    if (TableExists(WorldDatabase, "custom_legendary_ranks"))
    {
        if (QueryResult r = WorldDatabase.Query(
            "SELECT m, MIN(req_ip_state) FROM ("
            " SELECT mat1_entry AS m, req_ip_state FROM custom_legendary_ranks WHERE mat1_entry > 0 UNION ALL"
            " SELECT mat2_entry, req_ip_state FROM custom_legendary_ranks WHERE mat2_entry > 0 UNION ALL"
            " SELECT mat3_entry, req_ip_state FROM custom_legendary_ranks WHERE mat3_entry > 0 UNION ALL"
            " SELECT mat4_entry, req_ip_state FROM custom_legendary_ranks WHERE mat4_entry > 0) t GROUP BY m"))
        {
            do
            {
                d->matMinState[r->Fetch()[0].Get<uint32>()] = r->Fetch()[1].Get<uint8>();
            } while (r->NextRow());
        }
    }

    d->bmPoolPresent = TableExists(WorldDatabase, "custom_blackmarket_pool");
    d->bmAuctionPresent = CharTableExists("custom_blackmarket_auction");

    LOG_INFO("module", "mod-world-quests: {} pool quests, {} emissaries, {} reward rows, {} defend events, {} legendary materials guarded, IP quests {}, Black Market pool {}, Mythic+ API {}.",
        d->pool.size(), d->emissaries.size(), d->rewards.size(), d->events.size(), d->matMinState.size(),
        d->ipQuestsPresent ? "found" : "absent", d->bmPoolPresent ? "found" : "absent", MythicPlusApi_GrantOrBumpKey ? "linked" : "absent");

    {
        std::lock_guard<std::mutex> g(_snapLock);
        _data = d;
    }

    if (QueryResult r = CharacterDatabase.Query("SELECT v FROM wq_state WHERE k = 'salt'"))
    {
        std::lock_guard<std::mutex> g(_rotLock);
        _salt = r->Fetch()[0].Get<uint32>();
    }
    { std::lock_guard<std::mutex> g(_fenceLock); _fenceWeek = 0; }
    UpdateRotation(true);
}

// ------------------------------------------------------------------ rotation

uint64 Mgr::DayKey() const
{
    uint64 v = sWorldState->getWorldState(WORLD_STATE_CUSTOM_DAILY_QUEST_RESET_TIME);
    return v ? v : uint64(GameTime::GetGameTime().count() / DAY + 1) * DAY;
}

uint64 Mgr::WeekKey() const
{
    uint64 v = sWorldState->getWorldState(WORLD_STATE_CUSTOM_WEEKLY_QUEST_RESET_TIME);
    return v ? v : uint64(GameTime::GetGameTime().count() / WEEK + 1) * WEEK;
}

void Mgr::UpdateRotation(bool force)
{
    uint64 day = DayKey(), week = WeekKey();
    uint32 salt;
    {
        std::lock_guard<std::mutex> g(_rotLock);
        if (!force && _rotated && day == _dayKey && week == _weekKey)
            return;
        salt = _salt;
    }
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return;
    ComputeRotation(*d, day, week, salt);
}

void Mgr::ComputeRotation(Data const& d, uint64 dayKey, uint64 weekKey, uint32 salt)
{
    std::unordered_set<uint32> offered;
    std::vector<uint32> today[MAX_ERA];
    uint32 emissary[MAX_ERA] = { 0, 0, 0 };

    for (uint8 era = 0; era < MAX_ERA; ++era)
    {
        // weekly emissary group
        std::vector<Emissary const*> ems;
        for (auto const& [id, e] : d.emissaries)
            if (e.era == era)
                ems.push_back(&e);
        std::sort(ems.begin(), ems.end(), [](Emissary const* a, Emissary const* b) { return a->questId < b->questId; });
        std::string group;
        if (!ems.empty())
        {
            std::mt19937_64 wrng(weekKey * 31 + era * 7 + uint64(salt) * 13);
            Emissary const* e = ems[wrng() % ems.size()];
            emissary[era] = e->questId;
            group = e->zoneGroup;
            offered.insert(e->questId);
        }

        // daily set
        std::vector<std::pair<uint32, uint32>> cand;
        for (auto const& [id, q] : d.pool)
            if (q.era == era)
                cand.emplace_back(id, q.weight);
        std::sort(cand.begin(), cand.end());
        std::mt19937_64 rng(dayKey * 1000003ULL + era * 7919ULL + uint64(salt) * 104729ULL);
        std::unordered_map<uint32, uint32> perZone;
        uint32 want = std::min<uint32>(_dailyCount[era], cand.size());
        auto take = [&](bool groupOnly, bool zoneCap, uint32 limit)
        {
            while (today[era].size() < limit)
            {
                std::vector<std::pair<uint32, uint32>> sub;
                for (auto const& c : cand)
                {
                    PoolQuest const& q = d.pool.at(c.first);
                    if (groupOnly && q.zoneGroup != group)
                        continue;
                    if (zoneCap && _maxPerZone && perZone[q.zoneId] >= _maxPerZone)
                        continue;
                    sub.push_back(c);
                }
                int i = PickWeighted(sub, rng);
                if (i < 0)
                    return;
                uint32 id = sub[i].first;
                today[era].push_back(id);
                perZone[d.pool.at(id).zoneId]++;
                cand.erase(std::remove_if(cand.begin(), cand.end(), [id](auto const& c) { return c.first == id; }), cand.end());
            }
        };
        if (!group.empty())
            take(true, true, std::min<uint32>(_emissaryMinPerDay, want));
        take(false, true, want);
        take(false, false, want);   // relax the zone cap if the pool is small
        for (uint32 id : today[era])
            offered.insert(id);
    }

    std::lock_guard<std::mutex> g(_rotLock);
    bool changed = !_rotated || dayKey != _dayKey || weekKey != _weekKey || salt != _salt;
    _offered.swap(offered);
    for (uint8 e = 0; e < MAX_ERA; ++e)
    {
        _today[e].swap(today[e]);
        _emissary[e] = emissary[e];
    }
    _dayKey = dayKey;
    _weekKey = weekKey;
    _rotated = true;
    if (changed)
        LOG_INFO("module", "mod-world-quests: rotation day {} week {} salt {} -> {} quests offered.", dayKey, weekKey, salt, _offered.size());
}

void Mgr::ForceRotate()
{
    uint32 salt;
    {
        std::lock_guard<std::mutex> g(_rotLock);
        salt = ++_salt;
    }
    CharacterDatabase.Execute("REPLACE INTO wq_state (k, v) VALUES ('salt', {})", salt);
    UpdateRotation(true);
}

bool Mgr::IsOffered(uint32 questId) const
{
    std::lock_guard<std::mutex> g(_rotLock);
    return _offered.count(questId) != 0;
}

void Mgr::GetToday(uint8 era, std::vector<uint32>& out, uint32& emissary) const
{
    std::lock_guard<std::mutex> g(_rotLock);
    out = _today[era];
    emissary = _emissary[era];
}

// ------------------------------------------------------------------ gating

bool Mgr::IpPresent() const
{
    if (_gatingMode == "ip")
        return true;
    if (_gatingMode == "level")
        return false;
    std::shared_ptr<Data const> d = Snap();
    return d && d->ipQuestsPresent;
}

int32 Mgr::GetIpState(Player const* p) const
{
    if (!IpPresent())
        return -1;
    for (uint8 n = IP_MAX_STATE; n >= 1; --n)
        if (p->GetQuestRewardStatus(IP_QUEST_BASE + n))
            return n;
    return 0;
}

uint8 Mgr::RewardState(Player const* p) const
{
    int32 s = GetIpState(p);
    if (s >= 0)
        return uint8(s);
    uint8 out = 0;
    for (auto const& [lvl, st] : _noIpStateByLevel)
        if (p->GetLevel() >= lvl)
            out = st;
    return out;
}

bool Mgr::EraUnlocked(Player const* p, uint8 era) const
{
    if (era == 0)
        return true;
    int32 s = GetIpState(p);
    if (s >= 0)
        return uint32(s) >= (era == 1 ? _outlandState : _northrendState);
    return p->GetLevel() >= (era == 1 ? _outlandLevel : _northrendLevel);
}

bool Mgr::CanSee(Player const* p, uint32 questId) const
{
    if (!_enabled || !IsOffered(questId))
        return false;
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return false;
    uint8 era = 0;
    if (auto it = d->pool.find(questId); it != d->pool.end())
        era = it->second.era;
    else if (auto e = d->emissaries.find(questId); e != d->emissaries.end())
        era = e->second.era;
    else
        return false;
    if (!EraUnlocked(p, era))
        return false;
    if (_hideLowerEras)
        for (uint8 higher = era + 1; higher < MAX_ERA; ++higher)
            if (EraUnlocked(p, higher))
                return false;
    return true;
}

// ------------------------------------------------------------------ rewards

bool Mgr::GiveItem(Player* p, uint32 item, uint32 count, std::string const& why)
{
    ItemTemplate const* t = sObjectMgr->GetItemTemplate(item);
    if (!t || !count)
        return false;
    ItemPosCountVec dest;
    if (p->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, item, count) == EQUIP_ERR_OK)
    {
        if (Item* it = p->StoreNewItem(dest, item, true))
        {
            p->SendNewItem(it, count, true, false);
            return true;
        }
    }
    // bags full: mail it
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    MailDraft draft("World Quest reward", why + "\n\nYour bags were full, so the Bounty Board clerk mailed it.");
    uint32 left = count;
    uint32 maxStack = std::max<uint32>(1, t->GetMaxStackSize());
    uint32 stacks = 0;
    while (left && stacks < MAX_MAIL_ITEMS)
    {
        uint32 n = std::min(left, maxStack);
        if (Item* it = Item::CreateItem(item, n, p))
        {
            it->SaveToDB(trans);
            draft.AddItem(it);
        }
        left -= n;
        ++stacks;
    }
    draft.SendMailTo(trans, MailReceiver(p), MailSender(MAIL_CREATURE, NPC_BOARD_CLERK));
    CharacterDatabase.CommitTransaction(trans);
    return true;
}

void Mgr::GrantExtras(Player* p, uint8 era, uint32 group, float keystoneChance, uint32 questId)
{
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return;
    uint8 state = RewardState(p);
    std::ostringstream got;
    bool any = false;

    for (RewardRow const& w : d->rewards)
    {
        if (w.group != group || state < w.minState || state > w.maxState)
            continue;
        if (_materialGuard)
            if (auto it = d->matMinState.find(w.item); it != d->matMinState.end() && state < it->second)
                continue;   // a legendary rank material from a later era: never
        if (!roll_chance_f(w.chance))
            continue;
        uint32 n = urand(w.countMin, w.countMax);
        if (GiveItem(p, w.item, n, "Bounty extras for world quest " + std::to_string(questId) + "."))
        {
            got << (any ? ", " : "") << n << "x " << ItemName(w.item);
            any = true;
        }
    }

    std::string key;
    if (_keystoneEnabled && MythicPlusApi_GrantOrBumpKey && p->GetLevel() >= _keystoneMinLevel && keystoneChance > 0.0f
        && roll_chance_f(std::min(100.0f, keystoneChance * _keystoneMult)))
    {
        char buf[256];
        int r = MythicPlusApi_GrantOrBumpKey(p, uint8(std::min<uint32>(_keystoneMaxBump, 255)), buf, sizeof(buf));
        if (r == 1)
            key = std::string("new Mythic Keystone: ") + buf;
        else if (r == 2)
            key = std::string("your keystone was upgraded to ") + buf;
    }

    if (any)
        Say(p, "Bounty extras: " + got.str() + ".");
    if (!key.empty())
        Say(p, "|cffa335eeMythic+|r - " + key + ".");

    CharacterDatabase.Execute("INSERT INTO wq_reward_log (guid, quest_id, era, reward_state, extras, keystone, rewarded_at) VALUES ({}, {}, {}, {}, '{}', {}, UNIX_TIMESTAMP())",
        p->GetGUID().GetCounter(), questId, era, state, got.str().substr(0, 250), key.empty() ? 0 : 1);
}

void Mgr::OnQuestRewarded(Player* p, Quest const* q)
{
    if (!_enabled || !p || !q || !IsWorldQuest(q->GetQuestId()))
        return;
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return;
    uint32 id = q->GetQuestId();
    bool extras = _botRewards || !IsBot(p);

    if (auto it = d->pool.find(id); it != d->pool.end())
    {
        PoolQuest const& pq = it->second;
        // emissary progress: every world quest of the same era + zone group counts
        for (auto const& [eid, e] : d->emissaries)
            if (e.era == pq.era && e.zoneGroup == pq.zoneGroup && e.creditEntry && p->GetQuestStatus(eid) == QUEST_STATUS_INCOMPLETE)
                p->KilledMonsterCredit(e.creditEntry);
        if (extras)
            GrantExtras(p, pq.era, pq.rewardGroup, pq.keystoneChance, id);
    }
    else if (auto e = d->emissaries.find(id); e != d->emissaries.end())
    {
        if (extras)
            GrantExtras(p, e->second.era, e->second.rewardGroup, e->second.keystoneChance, id);
    }
}

// ------------------------------------------------------------------ camp credit

void Mgr::OnKillCredit(Player* killer, Creature* killed)
{
    if (!_enabled || !killer || !killed)
        return;
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return;
    uint32 entry = killed->GetEntry();
    auto range = d->campByEntry.equal_range(entry);
    if (range.first == range.second)
        return;

    std::vector<Player*> who;
    who.push_back(killer);
    if (_creditGroup)
        if (Group* g = killer->GetGroup())
            for (GroupReference* ref = g->GetFirstMember(); ref; ref = ref->next())
                if (Player* m = ref->GetSource())
                    if (m != killer && m->IsInMap(killed) && m->IsWithinDistInMap(killed, _creditRange))
                        who.push_back(m);

    for (auto it = range.first; it != range.second; ++it)
    {
        auto pq = d->pool.find(it->second);
        if (pq == d->pool.end() || pq->second.targets.empty())
            continue;
        uint32 credit = pq->second.targets.front();
        if (credit == entry)
            continue;   // the core already counted it
        for (Player* m : who)
            if (m->GetQuestStatus(it->second) == QUEST_STATUS_INCOMPLETE)
                m->KilledMonsterCredit(credit);
    }
}

// ------------------------------------------------------------------ accept / auto turn-in

void Mgr::OnQuestAccept(Player* p, Quest const* q)
{
    if (!_enabled || !_respawnOnAccept || !q || !IsWorldQuest(q->GetQuestId()))
        return;
    std::shared_ptr<Data const> d = Snap();
    if (!d)
        return;
    auto it = d->pool.find(q->GetQuestId());
    if (it == d->pool.end() || it->second.kind != KIND_KILL)
        return;
    time_t now = GameTime::GetGameTime().count();
    std::lock_guard<std::mutex> g(_respawnLock);
    time_t& cd = _respawnCd[q->GetQuestId()];
    if (now < cd)
        return;
    cd = now + _respawnCooldown;
    for (uint32 t : it->second.targets)
        if (auto s = d->rareSpawns.find(t); s != d->rareSpawns.end())
            for (auto const& [mapId, spawnId] : s->second)
                _respawnQueue[mapId].push_back(spawnId);
    (void)p;
}

void Mgr::OnBeforeComplete(Player* p, uint32 questId)
{
    if (!_enabled || !_autoTurnIn || !p || !IsWorldQuest(questId))
        return;
    p->m_Events.AddEventAtOffset([p, questId]()
    {
        Quest const* q = sObjectMgr->GetQuestTemplate(questId);
        if (!q || p->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE)
            return;
        if (!p->CanRewardQuest(q, false))
        {
            sWorldQuests->Say(p, "Objective complete, but the bounty could not be paid in the field (bags full?). Turn it in at any Bounty Board.");
            return;
        }
        p->RewardQuest(q, 0, p, true);
    }, 500ms);
}

// ------------------------------------------------------------------ map thread: rare respawns and defend events

void Mgr::OnMapUpdate(Map* map)
{
    if (!_enabled || !map || map->Instanceable())
        return;

    std::vector<uint32> spawns;
    {
        std::lock_guard<std::mutex> g(_respawnLock);
        if (auto it = _respawnQueue.find(map->GetId()); it != _respawnQueue.end())
        {
            spawns.swap(it->second);
            _respawnQueue.erase(it);
        }
    }
    for (uint32 spawnId : spawns)
    {
        if (sPoolMgr->IsPartOfAPool<Creature>(spawnId))
            continue;   // pooled rares (placeholder rotation) are left to the pool system
        if (!map->GetCreatureRespawnTime(spawnId))
            continue;   // alive or never killed
        map->RemoveCreatureRespawnTime(spawnId);
        auto bounds = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
        for (auto it = bounds.first; it != bounds.second; ++it)
            if (Creature* c = it->second)
                if (!c->IsAlive())
                    c->Respawn(true);
    }

    std::shared_ptr<Data const> d = Snap();
    if (!d || !d->eventMaps.count(map->GetId()))
        return;
    time_t now = GameTime::GetGameTime().count();
    std::lock_guard<std::mutex> g(_defendLock);
    for (auto const& [id, ev] : d->events)
        if (ev.mapId == map->GetId())
            UpdateDefend(map, *d, ev, _defend[id], now);
}

void Mgr::UpdateDefend(Map* map, Data const& d, DefendEvent const& ev, DefendState& st, time_t now)
{
    if (now < st.nextCheck)
        return;
    st.nextCheck = now + 1;

    std::vector<uint32> quests;
    if (auto it = d.eventQuests.find(ev.id); it != d.eventQuests.end())
        quests = it->second;

    std::vector<Player*> inside;
    bool anyWithQuest = false;
    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!p || !p->IsInWorld() || p->GetPhaseMask() == 0)
            continue;
        if (p->GetDistance2d(ev.x, ev.y) > ev.radius * 1.5f || std::fabs(p->GetPositionZ() - ev.z) > 60.0f)
            continue;
        inside.push_back(p);
        if (p->GetDistance2d(ev.x, ev.y) <= ev.radius && p->IsAlive() && !p->IsGameMaster())
            for (uint32 q : quests)
                if (p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE)
                    anyWithQuest = true;
    }

    if (!st.running)
    {
        if (!st.forceStart && (now < st.cooldownUntil || !anyWithQuest))
            return;
        st.forceStart = false;
        st.running = true;
        st.startedAt = now;
        st.nextWaveAt = now + 10;
        st.emptySince = 0;
        st.wave = 0;
        st.summons.clear();
        for (Player* p : inside)
            Say(p, "|cffff4040" + ev.name + " is under attack!|r The first wave arrives in 10 seconds - hold the line.");
        return;
    }

    uint32 alive = 0;
    for (ObjectGuid const& g : st.summons)
        if (Creature* c = map->GetCreature(g))
            if (c->IsAlive())
            {
                ++alive;
                if (!c->IsInCombat() && !c->isMoving())
                {
                    Player* best = nullptr;
                    float bestDist = 60.0f;
                    for (Player* p : inside)
                        if (p->IsAlive() && !p->IsGameMaster() && c->GetDistance(p) < bestDist && c->IsValidAttackTarget(p))
                        {
                            best = p;
                            bestDist = c->GetDistance(p);
                        }
                    if (best)
                        c->AI()->AttackStart(best);
                    else
                        c->GetMotionMaster()->MovePoint(1, ev.x + frand(-6.0f, 6.0f), ev.y + frand(-6.0f, 6.0f), ev.z);
                }
            }

    if (inside.empty())
    {
        if (!st.emptySince)
            st.emptySince = now;
        else if (now - st.emptySince >= 60)
        {
            EndDefend(map, d, ev, st, false, inside, "the defenders left");
            return;
        }
    }
    else
        st.emptySince = 0;

    if (now - st.startedAt >= time_t(ev.timeLimitSec))
    {
        EndDefend(map, d, ev, st, false, inside, "time ran out");
        return;
    }

    if (st.wave < ev.waves)
    {
        time_t lastSpawn = st.nextWaveAt - time_t(ev.waveIntervalSec);
        bool due = now >= st.nextWaveAt;                                  // first-wave delay or wave interval elapsed
        bool cleared = st.wave > 0 && alive == 0 && now >= lastSpawn + 5;  // current wave dead: send the next one early
        if (due || cleared)
        {
            SpawnWave(map, ev, st);
            for (Player* p : inside)
                Say(p, "Wave " + std::to_string(st.wave) + "/" + std::to_string(ev.waves) + " is attacking " + ev.name + "!");
        }
        return;
    }

    if (st.wave >= ev.waves && alive == 0)
        EndDefend(map, d, ev, st, true, inside, "");
}

void Mgr::SpawnWave(Map* map, DefendEvent const& ev, DefendState& st)
{
    ++st.wave;
    st.nextWaveAt = GameTime::GetGameTime().count() + ev.waveIntervalSec;
    st.summons.erase(std::remove_if(st.summons.begin(), st.summons.end(), [map](ObjectGuid const& g)
    {
        Creature* c = map->GetCreature(g);
        return !c || !c->IsAlive();
    }), st.summons.end());

    uint32 remainingMs = uint32(std::max<int64>(30, int64(ev.timeLimitSec) - (GameTime::GetGameTime().count() - st.startedAt))) * 1000;
    for (uint32 i = 0; i < ev.mobsPerWave; ++i)
    {
        uint32 entry = ev.mobs[urand(0, ev.mobs.size() - 1)];
        float ang = frand(0.0f, 2.0f * float(M_PI));
        float dist = frand(ev.spawnRadius * 0.8f, ev.spawnRadius);
        float x = ev.x + std::cos(ang) * dist;
        float y = ev.y + std::sin(ang) * dist;
        float z = map->GetHeight(PHASEMASK_NORMAL, x, y, ev.z + 30.0f, true, 80.0f);
        if (z <= INVALID_HEIGHT + 1.0f || std::fabs(z - ev.z) > 35.0f)
        {
            x = ev.x + std::cos(ang) * ev.radius * 0.5f;
            y = ev.y + std::sin(ang) * ev.radius * 0.5f;
            z = map->GetHeight(PHASEMASK_NORMAL, x, y, ev.z + 10.0f, true, 40.0f);
            if (z <= INVALID_HEIGHT + 1.0f)
                z = ev.z;
        }
        Position pos(x, y, z + 0.5f, ang + float(M_PI));
        if (TempSummon* s = map->SummonCreature(entry, pos, nullptr, remainingMs))
        {
            s->SetTempSummonType(TEMPSUMMON_TIMED_OR_CORPSE_DESPAWN);
            s->SetHomePosition(ev.x, ev.y, ev.z, 0.0f);
            s->SetReactState(REACT_AGGRESSIVE);
            s->GetMotionMaster()->MovePoint(1, ev.x + frand(-6.0f, 6.0f), ev.y + frand(-6.0f, 6.0f), ev.z);
            st.summons.push_back(s->GetGUID());
        }
    }
}

void Mgr::EndDefend(Map* map, Data const& d, DefendEvent const& ev, DefendState& st, bool success, std::vector<Player*> const& inside, char const* reason)
{
    if (success)
    {
        std::vector<uint32> quests;
        if (auto it = d.eventQuests.find(ev.id); it != d.eventQuests.end())
            quests = it->second;
        for (Player* p : inside)
        {
            for (uint32 q : quests)
                if (p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE)
                    p->AreaExploredOrEventHappens(q);
            Say(p, "|cff40ff40" + ev.name + " holds!|r The attackers are beaten.");
        }
    }
    else
    {
        for (ObjectGuid const& g : st.summons)
            if (Creature* c = map->GetCreature(g))
                c->DespawnOrUnsummon();
        for (Player* p : inside)
            Say(p, "|cffff4040The defence of " + ev.name + " failed|r (" + reason + "). Try again in a few minutes.");
    }
    st.running = false;
    st.summons.clear();
    st.wave = 0;
    st.cooldownUntil = GameTime::GetGameTime().count() + (success ? ev.cooldownSec : ev.cooldownSec / 2);
}

bool Mgr::ForceDefend(uint32 eventId, std::string& err)
{
    std::shared_ptr<Data const> d = Snap();
    if (!d || !d->events.count(eventId))
    {
        err = "unknown or disabled event";
        return false;
    }
    std::lock_guard<std::mutex> g(_defendLock);
    DefendState& st = _defend[eventId];
    if (st.running)
    {
        err = "already running";
        return false;
    }
    st.forceStart = true;
    st.cooldownUntil = 0;
    st.nextCheck = 0;
    return true;
}

std::string Mgr::DefendStatus(uint32 eventId)
{
    std::lock_guard<std::mutex> g(_defendLock);
    auto it = _defend.find(eventId);
    if (it == _defend.end() || !it->second.running)
    {
        time_t now = GameTime::GetGameTime().count();
        if (it != _defend.end() && it->second.cooldownUntil > now)
            return "idle (cooldown " + std::to_string(it->second.cooldownUntil - now) + "s)";
        return "idle";
    }
    return "running, wave " + std::to_string(it->second.wave);
}

// ------------------------------------------------------------------ Black Market Fence

std::vector<FenceOffer> Mgr::GetFenceStock()
{
    std::shared_ptr<Data const> d = Snap();
    uint64 week = WeekKey();
    uint32 salt;
    {
        std::lock_guard<std::mutex> g(_rotLock);
        salt = _salt;
    }
    std::lock_guard<std::mutex> g(_fenceLock);
    if (_fenceWeek == week + salt)
        return _fence;
    _fence.clear();
    _fenceWeek = week + salt;
    if (!_fenceEnabled || !d || !d->bmPoolPresent)
        return _fence;

    std::string tiers;
    for (std::string_view t : Acore::Tokenize(_fenceTiers, ',', false))
        if (!t.empty() && std::isalpha(static_cast<unsigned char>(t.front())))
            tiers += std::string(tiers.empty() ? "" : ",") + "'" + char(std::toupper(static_cast<unsigned char>(t.front()))) + "'";
    if (tiers.empty())
        return _fence;

    std::unordered_set<uint32> onAuction;
    if (_fenceSkipActiveAuctions && d->bmAuctionPresent)
        if (QueryResult r = CharacterDatabase.Query("SELECT item_entry FROM custom_blackmarket_auction WHERE status = 0"))
            do { onAuction.insert(r->Fetch()[0].Get<uint32>()); } while (r->NextRow());

    std::vector<std::pair<uint32, uint32>> cand;
    std::unordered_map<uint32, std::pair<char, uint32>> info;
    if (QueryResult r = WorldDatabase.Query("SELECT item_entry, tier, min_bid_gold, weight FROM custom_blackmarket_pool WHERE enabled = 1 AND tier IN (" + tiers + ") ORDER BY item_entry"))
    {
        do
        {
            Field* f = r->Fetch();
            uint32 item = f[0].Get<uint32>();
            if (onAuction.count(item) || !sObjectMgr->GetItemTemplate(item) || info.count(item))
                continue;
            std::string tier = f[1].Get<std::string>();
            uint32 gold = f[2].Get<uint32>();
            uint32 marks = std::max<uint32>(1, (gold + _markGoldValue - 1) / _markGoldValue);
            info[item] = { tier.empty() ? 'C' : tier[0], marks };
            cand.emplace_back(item, std::max<uint32>(1, f[3].Get<uint32>()));
        } while (r->NextRow());
    }
    std::mt19937_64 rng(week * 2654435761ULL + salt);
    while (_fence.size() < _fenceItems && !cand.empty())
    {
        int i = PickWeighted(cand, rng);
        if (i < 0)
            break;
        uint32 item = cand[i].first;
        _fence.push_back({ item, info[item].first, info[item].second });
        cand.erase(cand.begin() + i);
    }
    return _fence;
}

bool Mgr::BuyFromFence(Player* p, uint32 index, std::string& msg)
{
    std::vector<FenceOffer> stock = GetFenceStock();
    if (index >= stock.size())
    {
        msg = "That item is gone - the stock changed.";
        return false;
    }
    FenceOffer const& o = stock[index];
    uint64 week = WeekKey();
    uint32 total = 0, same = 0;
    if (QueryResult r = CharacterDatabase.Query("SELECT COUNT(*), COALESCE(SUM(item_entry = {}), 0) FROM wq_fence_purchase WHERE guid = {} AND week_key = {}", o.item, p->GetGUID().GetCounter(), week))
    {
        total = uint32(r->Fetch()[0].Get<uint64>());
        same = uint32(r->Fetch()[1].Get<double>());
    }
    if (same)
    {
        msg = "You already bought that this week.";
        return false;
    }
    if (_fencePerWeek && total >= _fencePerWeek)
    {
        msg = "You have used all " + std::to_string(_fencePerWeek) + " Fence purchases this week.";
        return false;
    }
    if (!p->HasItemCount(ITEM_MARK, o.marks))
    {
        msg = "You need " + std::to_string(o.marks) + " Black Market Marks (you have " + std::to_string(p->GetItemCount(ITEM_MARK)) + ").";
        return false;
    }
    Item* item = Item::CreateItem(o.item, 1, p);
    if (!item)
    {
        msg = "The Fence could not produce that item.";
        return false;
    }
    p->DestroyItemCount(ITEM_MARK, o.marks, true);
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    item->SaveToDB(trans);
    MailDraft("Black Market Fence", "As agreed. No questions, no receipts.\n\n- The Fence").AddItem(item)
        .SendMailTo(trans, MailReceiver(p), MailSender(MAIL_CREATURE, NPC_FENCE));
    trans->Append("INSERT INTO wq_fence_purchase (guid, week_key, item_entry, marks, bought_at) VALUES ({}, {}, {}, {}, UNIX_TIMESTAMP())",
        p->GetGUID().GetCounter(), week, o.item, o.marks);
    CharacterDatabase.CommitTransaction(trans);
    msg = ItemName(o.item) + " is on its way by mail (" + std::to_string(o.marks) + " Marks).";
    return true;
}

// ------------------------------------------------------------------ status text

void Mgr::PrintStatus(Player* p)
{
    std::shared_ptr<Data const> d = Snap();
    if (!d || !p)
        return;
    int32 ip = GetIpState(p);
    Say(p, std::string("Progression: ") + (ip >= 0 ? "Individual Progression state " + std::to_string(ip) : "level based") +
        ", reward era " + std::to_string(RewardState(p)) + ".");
    for (uint8 era = 0; era < MAX_ERA; ++era)
    {
        std::vector<uint32> today;
        uint32 em = 0;
        GetToday(era, today, em);
        if (today.empty() && !em)
            continue;
        if (!EraUnlocked(p, era))
        {
            Say(p, std::string(EraName(era)) + ": |cff808080locked|r (" + (ip >= 0 ? "needs progression state " + std::to_string(era == 1 ? _outlandState : _northrendState) : "needs level " + std::to_string(era == 1 ? _outlandLevel : _northrendLevel)) + ").");
            continue;
        }
        Say(p, std::string("|cffffd100") + EraName(era) + "|r");
        for (uint32 id : today)
        {
            auto it = d->pool.find(id);
            Quest const* q = sObjectMgr->GetQuestTemplate(id);
            if (it == d->pool.end() || !q)
                continue;
            std::string st;
            QuestStatus qs = p->GetQuestStatus(id);
            if (qs == QUEST_STATUS_COMPLETE) st = "|cff40ff40ready|r";
            else if (qs == QUEST_STATUS_INCOMPLETE) st = "|cffffff00in your log|r";
            else if (!p->SatisfyQuestDay(q, false)) st = "|cff808080done today|r";
            else st = "available";
            Say(p, "  [" + std::to_string(id) + "] " + it->second.title + " - " + it->second.zoneName + " (" + st + ")");
        }
        if (auto e = d->emissaries.find(em); e != d->emissaries.end())
        {
            Quest const* q = sObjectMgr->GetQuestTemplate(em);
            std::string st = "available";
            QuestStatus qs = p->GetQuestStatus(em);
            if (qs == QUEST_STATUS_COMPLETE) st = "|cff40ff40ready|r";
            else if (qs == QUEST_STATUS_INCOMPLETE) st = "|cffffff00in your log|r";
            else if (q && !p->SatisfyQuestWeek(q, false)) st = "|cff808080done this week|r";
            Say(p, "  Emissary [" + std::to_string(em) + "] " + e->second.title + " (" + st + ")");
        }
    }
}
}
