/*
 * mod-mythic-plus-classic : manager (config, data, keystones, runs, affixes, rewards)
 */
#include "MythicPlus.h"

#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "Log.h"
#include "Mail.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringConvert.h"
#include "TemporarySummon.h"
#include "Tokenize.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

using namespace MythicPlus;

namespace
{
    std::vector<uint32> ParseIdList(std::string const& text)
    {
        std::vector<uint32> out;
        for (std::string_view tok : Acore::Tokenize(text, ',', false))
        {
            std::string t(tok);
            t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return c == ' ' || c == '\t'; }), t.end());
            if (t.empty())
                continue;
            if (Optional<uint32> v = Acore::StringTo<uint32>(t))
                out.push_back(*v);
        }
        return out;
    }

    std::string FormatTime(uint32 ms)
    {
        uint32 s = ms / 1000;
        std::ostringstream o;
        o << (s / 60) << ":" << ((s % 60) < 10 ? "0" : "") << (s % 60);
        return o.str();
    }

    bool IsHumanPlayer(Player* p) { return p && !Mgr::IsBot(p); }
}

std::vector<uint32> MythicPlusParseIdList(std::string const& text) { return ParseIdList(text); }
std::string MythicPlusFormatTime(uint32 ms) { return FormatTime(ms); }

bool Run::HasAffix(uint32 a) const
{
    return std::find(affixes.begin(), affixes.end(), a) != affixes.end();
}

Mgr* Mgr::instance()
{
    static Mgr inst;
    return &inst;
}

bool Mgr::IsBot(Player const* player)
{
    // mod-playerbots creates its bot sessions without a socket; the core then labels the session "headless".
    if (!player || !player->GetSession())
        return true;
    return player->GetSession()->GetRemoteAddress() == "headless";
}

void Mgr::Announce(Map* map, std::string const& text, bool center)
{
    if (!map)
        return;
    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!IsHumanPlayer(p))
            continue;
        ChatHandler(p->GetSession()).SendSysMessage(text);
        if (center)
            p->GetSession()->SendAreaTriggerMessage(text);
    }
}

// =====================================================================================================
// config + data
// =====================================================================================================
void Mgr::LoadConfig()
{
    _enabled              = sConfigMgr->GetOption<bool>("MythicPlus.Enable", true);
    _announceLogin        = sConfigMgr->GetOption<bool>("MythicPlus.AnnounceOnLogin", true);
    _countdownSec         = sConfigMgr->GetOption<uint32>("MythicPlus.CountdownSeconds", 10);
    _maxLevel             = uint8(std::clamp<uint32>(sConfigMgr->GetOption<uint32>("MythicPlus.MaxLevel", 50), 2, 99));
    _startLevel           = uint8(std::clamp<uint32>(sConfigMgr->GetOption<uint32>("MythicPlus.StartLevel", 2), 2, _maxLevel));
    _deathPenaltySec      = sConfigMgr->GetOption<uint32>("MythicPlus.DeathPenaltySeconds", 5);
    _requireFreshInstance = sConfigMgr->GetOption<bool>("MythicPlus.RequireFreshInstance", true);
    _requireGroupLeader   = sConfigMgr->GetOption<bool>("MythicPlus.RequireGroupLeader", false);
    _abandonEmptySec      = sConfigMgr->GetOption<uint32>("MythicPlus.AbandonWhenEmptySeconds", 300);
    _randomizeDungeon     = sConfigMgr->GetOption<bool>("MythicPlus.RandomizeDungeonOnComplete", true);
    _downgradeOnOvertime  = sConfigMgr->GetOption<int32>("MythicPlus.DowngradeOnOvertime", 1);
    _downgradeOnAbandon   = sConfigMgr->GetOption<int32>("MythicPlus.DowngradeOnAbandon", 1);
    _upgradeTwoPct        = sConfigMgr->GetOption<uint32>("MythicPlus.UpgradeTwoWithinPercent", 80);
    _upgradeThreePct      = sConfigMgr->GetOption<uint32>("MythicPlus.UpgradeThreeWithinPercent", 60);
    _allowReroll          = sConfigMgr->GetOption<bool>("MythicPlus.AllowReroll", true);
    _weekOffset           = sConfigMgr->GetOption<uint32>("MythicPlus.AffixWeekOffset", 0);

    _hpBase               = sConfigMgr->GetOption<float>("MythicPlus.Scaling.BaseHealthMultiplier", 1.0f);
    _dmgBase              = sConfigMgr->GetOption<float>("MythicPlus.Scaling.BaseDamageMultiplier", 1.0f);
    _hpPerLevel           = sConfigMgr->GetOption<float>("MythicPlus.Scaling.HealthPerLevel", 0.08f);
    _hpPerLevelHigh       = sConfigMgr->GetOption<float>("MythicPlus.Scaling.HealthPerLevelAbove10", 0.10f);
    _dmgPerLevel          = sConfigMgr->GetOption<float>("MythicPlus.Scaling.DamagePerLevel", 0.08f);
    _dmgPerLevelHigh      = sConfigMgr->GetOption<float>("MythicPlus.Scaling.DamagePerLevelAbove10", 0.10f);
    _hpPerLevelTop        = sConfigMgr->GetOption<float>("MythicPlus.Scaling.HealthPerLevelAbove30", 0.05f);
    _dmgPerLevelTop       = sConfigMgr->GetOption<float>("MythicPlus.Scaling.DamagePerLevelAbove30", 0.05f);
    _maxMult              = sConfigMgr->GetOption<float>("MythicPlus.Scaling.MaxMultiplier", 40.0f);

    _itemsPerPlayer       = sConfigMgr->GetOption<uint32>("MythicPlus.Loot.ItemsPerPlayer", 1);
    _bonusItemsForPlus2   = sConfigMgr->GetOption<uint32>("MythicPlus.Loot.ExtraItemsWhenUpgradedBy2", 1);
    _overtimeItems        = sConfigMgr->GetOption<uint32>("MythicPlus.Loot.ItemsWhenOvertime", 1);
    _botsGetLoot          = sConfigMgr->GetOption<bool>("MythicPlus.Loot.BotsReceiveLoot", false);
    _mailIfBagsFull       = sConfigMgr->GetOption<bool>("MythicPlus.Loot.MailIfBagsFull", true);

    _bonusEnabled         = sConfigMgr->GetOption<bool>("MythicPlus.Bonus.Enable", true);
    _bonusMaxPerItem      = sConfigMgr->GetOption<uint32>("MythicPlus.Bonus.MaxPerItem", 2);
    _bonusMaxProcs        = sConfigMgr->GetOption<uint32>("MythicPlus.Bonus.MaxProcsPerItem", 1);
    _bonusChanceBase      = sConfigMgr->GetOption<float>("MythicPlus.Bonus.ChanceBase", 35.0f);
    _bonusChancePerLevel  = sConfigMgr->GetOption<float>("MythicPlus.Bonus.ChancePerKeyLevel", 3.0f);
    _bonusOnAnyLoot       = sConfigMgr->GetOption<bool>("MythicPlus.Bonus.RollOnAnyLoot", false);
    _bonusAnyLootChance   = sConfigMgr->GetOption<float>("MythicPlus.Bonus.AnyLootChance", 10.0f);
    _bonusExplicitAnywhere= sConfigMgr->GetOption<bool>("MythicPlus.Bonus.ExplicitItemsRollAnywhere", true);
    _bonusExplicitChance  = sConfigMgr->GetOption<float>("MythicPlus.Bonus.ExplicitItemsChance", 50.0f);
    _announceProcs        = sConfigMgr->GetOption<bool>("MythicPlus.Bonus.AnnounceProcs", false);

    _statSlots.clear();
    for (uint32 s : ParseIdList(sConfigMgr->GetOption<std::string>("MythicPlus.Bonus.StatEnchantSlots", "7,8,5")))
        if (s < MAX_ENCHANTMENT_SLOT && s != PERM_ENCHANTMENT_SLOT && s != TEMP_ENCHANTMENT_SLOT)
            _statSlots.push_back(uint8(s));

    _forcedAffixes = ParseIdList(sConfigMgr->GetOption<std::string>("MythicPlus.ForceAffixes", ""));

    std::string gating    = sConfigMgr->GetOption<std::string>("MythicPlus.Gating", "auto");
    _gating               = gating == "ip" ? 1 : (gating == "level" ? 2 : 0);
    _requireNoBossKilled  = sConfigMgr->GetOption<bool>("MythicPlus.RequireNoBossKilled", true);
    _raidEnabled          = sConfigMgr->GetOption<bool>("MythicPlus.Raid.Enable", true);
    _raidStartLevel       = uint8(std::clamp<uint32>(sConfigMgr->GetOption<uint32>("MythicPlus.Raid.StartLevel", 2), 2, 30));
    _raidMaxLevel         = uint8(std::clamp<uint32>(sConfigMgr->GetOption<uint32>("MythicPlus.Raid.MaxLevel", 20), 2, 99));
    _raidHpBase           = sConfigMgr->GetOption<float>("MythicPlus.Raid.BaseHealthMultiplier", 1.0f);
    _raidDmgBase          = sConfigMgr->GetOption<float>("MythicPlus.Raid.BaseDamageMultiplier", 1.0f);
    _raidHpPerLevel       = sConfigMgr->GetOption<float>("MythicPlus.Raid.HealthPerLevel", 0.05f);
    _raidDmgPerLevel      = sConfigMgr->GetOption<float>("MythicPlus.Raid.DamagePerLevel", 0.04f);
    _raidAffixes          = ParseIdList(sConfigMgr->GetOption<std::string>("MythicPlus.Raid.Affixes", "1,2,4,8"));
    _raidItemsPerPlayer   = sConfigMgr->GetOption<uint32>("MythicPlus.Raid.ItemsPerPlayer", 1);
    _raidOvertimeItems    = sConfigMgr->GetOption<uint32>("MythicPlus.Raid.ItemsWhenOvertime", 1);
    _raidDeathPenaltySec  = sConfigMgr->GetOption<uint32>("MythicPlus.Raid.DeathPenaltySeconds", 0);
    _raidUseTimer         = sConfigMgr->GetOption<bool>("MythicPlus.Raid.UseTimer", true);
    _raidRequireLeader    = sConfigMgr->GetOption<bool>("MythicPlus.Raid.RequireRaidLeader", true);
    _procRefIlvl          = std::max(1.0f, sConfigMgr->GetOption<float>("MythicPlus.Bonus.ProcReferenceItemLevel", 70.0f));
    _procScaleMax         = std::max(1.0f, sConfigMgr->GetOption<float>("MythicPlus.Bonus.ProcScaleMax", 5.0f));

    // upgrade levels: base chance row for levels 1..10 (tier 0); higher tiers blend it toward its reverse
    _upgradeBase = DefaultUpgradeBaseRow();
    {
        std::vector<float> vals;
        std::string const baseChances = sConfigMgr->GetOption<std::string>("MythicPlus.Upgrade.BaseChances", "25,20,16,12,9,7,5,3,2,1");
        for (std::string_view tok : Acore::Tokenize(baseChances, ',', false))
        {
            std::string t(tok);
            t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return c == ' ' || c == '	'; }), t.end());
            if (Optional<float> v = Acore::StringTo<float>(t))
                vals.push_back(std::max(0.f, *v));
        }
        if (vals.size() == UPGRADE_LEVELS)
            std::copy(vals.begin(), vals.end(), _upgradeBase.begin());
        else
            LOG_ERROR("module", "[MythicPlus] MythicPlus.Upgrade.BaseChances needs exactly 10 numbers - using 25,20,16,12,9,7,5,3,2,1");
    }
    _upgradeKeeperEnabled = sConfigMgr->GetOption<bool>("MythicPlus.Upgrade.Keeper.Enable", true);
    _shardsPerDungeon     = sConfigMgr->GetOption<uint32>("MythicPlus.Upgrade.ShardsPerDungeon", 1);
    _shardsPerRaid        = sConfigMgr->GetOption<uint32>("MythicPlus.Upgrade.ShardsPerRaid", 1);
}

void Mgr::LoadData()
{
    uint32 oldMSTime = getMSTime();
    _dungeons.clear();
    _affixes.clear();
    _rotation.clear();
    _tiers.clear();
    _bonuses.clear();
    _procSpells.clear();
    _upgradeStats.clear();

    if (QueryResult r = WorldDatabase.Query("SELECT `id`, `name`, `map_id`, `end_boss_entry`, `timer_sec`, `boss_entries`, `enabled`, `kind`, `difficulty_mask`, `bracket`, "
        "`req_ip_state`, `min_level`, `scale_level`, `hp_mult`, `dmg_mult` FROM `mythic_plus_dungeons`"))
    {
        do
        {
            Field* f = r->Fetch();
            Dungeon d;
            d.id = f[0].Get<uint32>();
            d.name = f[1].Get<std::string>();
            d.mapId = f[2].Get<uint32>();
            d.endBossEntry = f[3].Get<uint32>();
            d.timerSec = f[4].Get<uint32>();
            for (uint32 e : ParseIdList(f[5].Get<std::string>()))
                d.bosses.insert(e);
            if (d.endBossEntry)
                d.bosses.insert(d.endBossEntry);
            d.enabled = f[6].Get<uint8>() != 0;
            d.kind = f[7].Get<uint8>();
            d.difficultyMask = f[8].Get<uint8>();
            d.bracket = f[9].Get<uint8>();
            d.reqIpState = f[10].Get<uint8>();
            d.minLevel = f[11].Get<uint8>();
            d.scaleLevel = f[12].Get<uint8>();
            d.hpMult = std::max(0.1f, f[13].Get<float>());
            d.dmgMult = std::max(0.1f, f[14].Get<float>());
            _dungeons[d.id] = d;
        } while (r->NextRow());
    }
    else
        LOG_ERROR("module", "[MythicPlus] world.mythic_plus_dungeons is empty or missing - import sql/world/*.sql");

    if (QueryResult r = WorldDatabase.Query("SELECT `dungeon_id`, `base_entry` FROM `mythic_plus_loot_pool`"))
    {
        do
        {
            Field* f = r->Fetch();
            auto it = _dungeons.find(f[0].Get<uint32>());
            if (it != _dungeons.end())
                it->second.lootPool.push_back(f[1].Get<uint32>());
        } while (r->NextRow());
    }

    if (QueryResult r = WorldDatabase.Query("SELECT `id`, `name`, `description`, `min_level`, `enabled`, `param1`, `param2`, `param3`, `spell_id` FROM `mythic_plus_affixes`"))
    {
        do
        {
            Field* f = r->Fetch();
            Affix a;
            a.id = f[0].Get<uint32>();
            a.name = f[1].Get<std::string>();
            a.description = f[2].Get<std::string>();
            a.minLevel = f[3].Get<uint8>();
            a.enabled = f[4].Get<uint8>() != 0;
            a.p1 = f[5].Get<float>();
            a.p2 = f[6].Get<float>();
            a.p3 = f[7].Get<float>();
            a.spellId = f[8].Get<uint32>();
            _affixes[a.id] = a;
        } while (r->NextRow());
    }

    if (QueryResult r = WorldDatabase.Query("SELECT `affix1`, `affix2`, `affix3` FROM `mythic_plus_affix_rotation` ORDER BY `week_index`"))
    {
        do
        {
            Field* f = r->Fetch();
            _rotation.push_back({ f[0].Get<uint32>(), f[1].Get<uint32>(), f[2].Get<uint32>() });
        } while (r->NextRow());
    }

    if (QueryResult r = WorldDatabase.Query("SELECT `tier`, `min_key_level`, `ilvl_add`, `stat_mult` FROM `mythic_plus_loot_tiers` ORDER BY `tier`"))
    {
        do
        {
            Field* f = r->Fetch();
            LootTier t;
            t.tier = f[0].Get<uint8>();
            t.minKey = f[1].Get<uint8>();
            t.ilvlAdd = f[2].Get<int32>();
            t.statMult = f[3].Get<float>();
            _tiers.push_back(t);
        } while (r->NextRow());
    }

    // upgrade ladders (must be loaded before the bonus pool, which checks upgrade_stat against them)
    uint32 ladderSteps = 0, ladderCustom = 0;
    if (QueryResult r = WorldDatabase.Query("SELECT `stat`, `level`, `stat_name`, `item_mod`, `amount`, `enchant_id`, `custom`, `fallback_enchant_id` FROM `mythic_plus_upgrade_ladder` ORDER BY `stat`, `level`"))
    {
        do
        {
            Field* f = r->Fetch();
            uint8 stat = f[0].Get<uint8>();
            uint8 level = f[1].Get<uint8>();
            if (!stat || level < 1 || level > UPGRADE_LEVELS)
                continue;
            UpgradeStat& us = _upgradeStats[stat];
            us.id = stat;
            us.name = f[2].Get<std::string>();
            us.itemMod = f[3].Get<uint32>();
            uint32 amount = f[4].Get<uint32>();
            uint32 enchantId = f[5].Get<uint32>();
            bool custom = f[6].Get<uint8>() != 0;
            uint32 fallbackId = f[7].Get<uint32>();
            // the enchant must exist and be exactly "+amount <item_mod>" (single stat effect)
            auto check = [&](uint32 id) -> bool
            {
                SpellItemEnchantmentEntry const* e = id ? sSpellItemEnchantmentStore.LookupEntry(id) : nullptr;
                if (!e)
                    return false;
                if (e->type[0] != ITEM_ENCHANTMENT_TYPE_STAT || e->spellid[0] != us.itemMod || e->amount[0] != amount || e->type[1] || e->type[2])
                {
                    LOG_WARN("module", "[MythicPlus] upgrade ladder {} level {}: enchant {} is type {} stat {} amount {}, expected stat {} amount {}",
                        us.name, level, id, e->type[0], e->spellid[0], e->amount[0], us.itemMod, amount);
                    return false;
                }
                return true;
            };
            if (!check(enchantId))
            {
                if (fallbackId && fallbackId != enchantId && check(fallbackId))
                {
                    LOG_WARN("module", "[MythicPlus] upgrade ladder {} level {}: enchant {} unusable, using server-only enchant {} (no client tooltip line)", us.name, level, enchantId, fallbackId);
                    enchantId = fallbackId;
                    custom = true;
                }
                else
                {
                    LOG_ERROR("module", "[MythicPlus] upgrade ladder {} level {}: neither enchant {} nor fallback {} is a valid +{} stat {} enchant (import sql/world/46_*.sql and restart) - level unusable",
                        us.name, level, enchantId, fallbackId, amount, us.itemMod);
                    continue;
                }
            }
            UpgradeStep& s = us.steps[level - 1];
            s.amount = amount;
            s.enchantId = enchantId;
            s.custom = custom;
            ++ladderSteps;
            if (s.custom)
                ++ladderCustom;
        } while (r->NextRow());
    }
    for (auto it = _upgradeStats.begin(); it != _upgradeStats.end();)
    {
        bool any = false;
        for (UpgradeStep const& s : it->second.steps)
            any = any || s.enchantId;
        it = any ? std::next(it) : _upgradeStats.erase(it);
    }
    LOG_INFO("server.loading", ">> [MythicPlus] {} upgrade ladders, {} usable steps ({} on server-only enchant rows)", _upgradeStats.size(), ladderSteps, ladderCustom);

    if (QueryResult r = WorldDatabase.Query("SELECT `bonus_id`, `name`, `description`, `type`, `spell_id`, `enchant_id`, `proc_chance`, `icd_ms`, `scaling_stat`, `coefficient`, "
        "`flat_value`, `bp_effect`, `target`, `item_class`, `item_subclass_mask`, `inventory_type_mask`, `item_entries`, `min_key_level`, `weight`, `enabled`, "
        "`min_req_level`, `max_req_level`, `ilvl_scaling`, `upgrade_stat` FROM `mythic_plus_bonus_pool`"))
    {
        do
        {
            Field* f = r->Fetch();
            Bonus b;
            b.id = f[0].Get<uint32>();
            b.name = f[1].Get<std::string>();
            b.description = f[2].Get<std::string>();
            b.type = f[3].Get<uint8>();
            b.spellId = f[4].Get<uint32>();
            b.enchantId = f[5].Get<uint32>();
            b.chance = f[6].Get<float>();
            b.icdMs = f[7].Get<uint32>();
            b.scaling = f[8].Get<uint8>();
            b.coefficient = f[9].Get<float>();
            b.flatValue = f[10].Get<int32>();
            b.bpEffect = std::min<uint8>(f[11].Get<uint8>(), 2);
            b.target = f[12].Get<uint8>();
            b.itemClass = f[13].Get<int32>();
            b.subclassMask = f[14].Get<uint32>();
            b.invTypeMask = f[15].Get<uint32>();
            for (uint32 e : ParseIdList(f[16].Get<std::string>()))
                b.itemEntries.insert(e);
            b.minKeyLevel = f[17].Get<uint8>();
            b.weight = f[18].Get<uint32>();
            b.enabled = f[19].Get<uint8>() != 0;
            b.minReqLevel = f[20].Get<uint8>();
            b.maxReqLevel = f[21].Get<uint8>();
            b.ilvlScaling = f[22].Get<uint8>() != 0;
            b.upgradeStat = b.type == BONUS_STAT_ENCHANT ? f[23].Get<uint8>() : 0;

            if (b.type == 0 || b.type >= BONUS_TYPE_MAX)
            {
                LOG_ERROR("module", "[MythicPlus] bonus {} has unknown type {} - disabled", b.id, b.type);
                b.enabled = false;
            }
            if (b.IsLadder())
            {
                // amount comes from the ladder; enchant_id only describes bonuses rolled before this row became a ladder row
                if (!GetUpgradeStat(b.upgradeStat))
                {
                    LOG_ERROR("module", "[MythicPlus] bonus {} uses upgrade_stat {} which has no usable rows in mythic_plus_upgrade_ladder - disabled", b.id, b.upgradeStat);
                    b.enabled = false;
                }
            }
            else if (b.type == BONUS_STAT_ENCHANT && !sSpellItemEnchantmentStore.LookupEntry(b.enchantId))
            {
                LOG_ERROR("module", "[MythicPlus] bonus {} uses enchant_id {} which is not in SpellItemEnchantment.dbc - disabled", b.id, b.enchantId);
                b.enabled = false;
            }
            bool needsSpell = b.type == BONUS_PROC_ON_HIT_TAKEN || b.type == BONUS_PROC_ON_SPELL_CAST || b.type == BONUS_PROC_ON_MELEE_HIT;
            if (needsSpell && !sSpellMgr->GetSpellInfo(b.spellId))
            {
                LOG_ERROR("module", "[MythicPlus] bonus {} uses spell_id {} which does not exist - disabled", b.id, b.spellId);
                b.enabled = false;
            }
            if (b.type == BONUS_PROC_EXTRA_SWING && b.icdMs < 250)
                b.icdMs = 250; // avoid endless extra-attack chains
            if (b.spellId)
                _procSpells.insert(b.spellId);
            _bonuses[b.id] = b;
        } while (r->NextRow());
    }

    uint32 pool = 0;
    for (auto const& [id, d] : _dungeons)
        pool += d.lootPool.size();
    LOG_INFO("server.loading", ">> [MythicPlus] {} dungeons, {} affixes, {} rotation weeks, {} loot tiers, {} pool items, {} bonuses in {} ms",
        _dungeons.size(), _affixes.size(), _rotation.size(), _tiers.size(), pool, _bonuses.size(), GetMSTimeDiffToNow(oldMSTime));
}

void Mgr::LoadItemBonuses()
{
    // drop rows of items that no longer exist (destroyed, sold, disenchanted)
    CharacterDatabase.DirectExecute("DELETE b FROM `mythic_item_bonus` b LEFT JOIN `item_instance` i ON i.`guid` = b.`item_guid` WHERE i.`guid` IS NULL");

    std::unique_lock<std::shared_mutex> g(_bonusLock);
    _itemBonuses.clear();
    uint32 count = 0;
    if (QueryResult r = CharacterDatabase.Query("SELECT `item_guid`, `bonus_id`, `enchant_slot`, `enchant_id`, `upgrade_level`, `source` FROM `mythic_item_bonus`"))
    {
        do
        {
            Field* f = r->Fetch();
            ItemBonus ib;
            ib.bonusId = f[1].Get<uint32>();
            ib.enchantSlot = f[2].Get<uint8>();
            ib.enchantId = f[3].Get<uint32>();
            ib.upgradeLevel = f[4].Get<uint8>();
            ib.source = f[5].Get<uint8>();
            _itemBonuses[f[0].Get<uint32>()].push_back(ib);
            ++count;
        } while (r->NextRow());
    }
    LOG_INFO("server.loading", ">> [MythicPlus] loaded {} item bonus rows", count);
}

// =====================================================================================================
// lookups
// =====================================================================================================
Dungeon const* Mgr::GetDungeon(uint32 id) const
{
    auto it = _dungeons.find(id);
    return it == _dungeons.end() ? nullptr : &it->second;
}

std::vector<Dungeon const*> Mgr::GetDungeonsForMap(uint32 mapId) const
{
    std::vector<Dungeon const*> out;
    for (auto const& [id, d] : _dungeons)
        if (d.mapId == mapId && d.enabled)
            out.push_back(&d);
    return out;
}

bool Mgr::IsMythicMap(uint32 mapId) const
{
    for (auto const& [id, d] : _dungeons)
        if (d.mapId == mapId)
            return true;
    return false;
}

Affix const* Mgr::GetAffix(uint32 id) const
{
    auto it = _affixes.find(id);
    return it == _affixes.end() ? nullptr : &it->second;
}

Bonus const* Mgr::GetBonus(uint32 id) const
{
    auto it = _bonuses.find(id);
    return it == _bonuses.end() ? nullptr : &it->second;
}

std::vector<uint32> Mgr::GetAffixesForLevel(uint8 level) const
{
    std::vector<uint32> src;
    if (!_forcedAffixes.empty())
        src = _forcedAffixes;
    else if (!_rotation.empty())
    {
        // weeks start on Wednesday 00:00 UTC (EU reset); unix day 0 was a Thursday
        uint64 day = uint64(GameTime::GetGameTime().count()) / DAY;
        uint32 week = uint32((day + 1) / 7) + _weekOffset;
        src = _rotation[week % _rotation.size()];
    }

    std::vector<uint32> out;
    for (uint32 id : src)
        if (Affix const* a = GetAffix(id))
            if (a->enabled && level >= a->minLevel)
                out.push_back(id);
    return out;
}

std::string Mgr::AffixNames(std::vector<uint32> const& ids) const
{
    std::string s;
    for (uint32 id : ids)
        if (Affix const* a = GetAffix(id))
            s += (s.empty() ? "" : ", ") + a->name;
    return s.empty() ? "none" : s;
}

LootTier const* Mgr::GetTierForLevel(uint8 level) const
{
    LootTier const* best = nullptr;
    for (LootTier const& t : _tiers)
        if (level >= t.minKey && (!best || t.minKey >= best->minKey))
            best = &t;
    return best;
}

uint32 Mgr::BaseEntryOf(uint32 entry)
{
    if (entry > TIER_ITEM_BASE && entry < TIER_ITEM_BASE * 2)
        return (entry - TIER_ITEM_BASE) / 10;
    return entry;
}

// three compounding bands: +2..+10 PerLevel, +11..+30 PerLevelAbove10, +31..+50 PerLevelAbove30 (capped by MaxMultiplier)
static float KeyMultiplier(uint8 level, float base, float perLevel, float perLevelHigh, float perLevelTop, float maxMult)
{
    uint8 low = std::min<uint8>(level, 10);
    float m = base * std::pow(1.f + perLevel, float(low > 1 ? low - 1 : 0));
    if (level > 10)
        m *= std::pow(1.f + perLevelHigh, float(std::min<uint8>(level, 30) - 10));
    if (level > 30)
        m *= std::pow(1.f + perLevelTop, float(level - 30));
    return std::min(m, maxMult);
}

float Mgr::HealthMultiplier(uint8 level) const
{
    return KeyMultiplier(level, _hpBase, _hpPerLevel, _hpPerLevelHigh, _hpPerLevelTop, _maxMult);
}

float Mgr::DamageMultiplier(uint8 level) const
{
    return KeyMultiplier(level, _dmgBase, _dmgPerLevel, _dmgPerLevelHigh, _dmgPerLevelTop, _maxMult);
}

float Mgr::RaidHealthMultiplier(uint8 level) const
{
    return std::min(_raidHpBase * std::pow(1.f + _raidHpPerLevel, float(level > 1 ? level - 1 : 0)), _maxMult);
}

float Mgr::RaidDamageMultiplier(uint8 level) const
{
    return std::min(_raidDmgBase * std::pow(1.f + _raidDmgPerLevel, float(level > 1 ? level - 1 : 0)), _maxMult);
}

// =====================================================================================================
// gating: mod-individual-progression keeps its state as hidden rewarded quests 66001..66018
// (state N = quest 66000+N rewarded), the same flags world-quests and legendary-ranks read.
// =====================================================================================================
bool Mgr::UseIpGating() const
{
    if (_gating == 2)
        return false;
    if (_gating == 1)
        return true;
    return sObjectMgr->GetQuestTemplate(66001) != nullptr;
}

uint8 Mgr::GetIpState(Player* player)
{
    if (!player)
        return 0;
    for (uint8 n = 18; n > 0; --n)
        if (player->GetQuestRewardStatus(66000 + n))
            return n;
    return 0;
}

bool Mgr::CanUseDungeon(Player* player, Dungeon const* d) const
{
    if (!d || !d->enabled)
        return false;
    if (!player)
        return true;
    if (player->GetLevel() < d->minLevel)
        return false;
    if (UseIpGating() && GetIpState(player) < d->reqIpState)
        return false;
    return true;
}

std::vector<uint8> Mgr::AvailableBrackets(Player* player) const
{
    std::set<uint8> b;
    for (auto const& [id, d] : _dungeons)
        if (!d.IsRaid() && CanUseDungeon(player, &d))
            b.insert(d.bracket);
    return std::vector<uint8>(b.begin(), b.end());
}

uint8 Mgr::HomeBracket(Player* player) const
{
    std::vector<uint8> b = AvailableBrackets(player);
    if (b.empty())
        return 60;
    // brackets are the top of their level band (19 = levels 10-19 ... 80): a level 15 twink gets 19, a level 25 one 29,
    // 50-60 gets 60. Above the highest unlocked bracket (e.g. level 72 without Northrend) the highest one, as before.
    if (player)
        for (uint8 x : b) // ascending
            if (x >= player->GetLevel())
                return x;
    return b.back();
}

char const* Mgr::BracketName(uint8 bracket)
{
    switch (bracket)
    {
        case 19: return "Classic 10-19";
        case 29: return "Classic 20-29";
        case 39: return "Classic 30-39";
        case 49: return "Classic 40-49";
        case 70: return "Outland";
        case 80: return "Northrend";
        default: return "Classic";
    }
}

std::vector<Dungeon const*> Mgr::AllDungeons() const
{
    std::vector<Dungeon const*> v;
    for (auto const& [id, d] : _dungeons)
        v.push_back(&d);
    std::sort(v.begin(), v.end(), [](Dungeon const* a, Dungeon const* b) { return a->id < b->id; });
    return v;
}

Dungeon const* Mgr::FindRaidForMap(Map* map) const
{
    if (!map || !map->IsRaid())
        return nullptr;
    for (auto const& [id, d] : _dungeons)
        if (d.enabled && d.IsRaid() && d.mapId == map->GetId() && d.MatchesDifficulty(map->GetDifficulty()))
            return &d;
    return nullptr;
}

// =====================================================================================================
// keystones
// =====================================================================================================
Keystone Mgr::GetKeystone(Player* player)
{
    uint32 low = player->GetGUID().GetCounter();
    {
        std::lock_guard<std::mutex> g(_keyLock);
        auto it = _keys.find(low);
        if (it != _keys.end())
            return it->second;
    }
    Keystone k;
    if (QueryResult r = CharacterDatabase.Query("SELECT `dungeon_id`, `level` FROM `mythic_plus_keystone` WHERE `guid` = {}", low))
    {
        k.dungeonId = r->Fetch()[0].Get<uint32>();
        k.level = r->Fetch()[1].Get<uint8>();
    }
    std::lock_guard<std::mutex> g(_keyLock);
    _keys[low] = k;
    return k;
}

void Mgr::SetKeystone(ObjectGuid guid, Keystone const& key)
{
    uint32 low = guid.GetCounter();
    {
        std::lock_guard<std::mutex> g(_keyLock);
        _keys[low] = key;
    }
    if (key.Valid())
        CharacterDatabase.Execute("REPLACE INTO `mythic_plus_keystone` (`guid`, `dungeon_id`, `level`, `updated`) VALUES ({}, {}, {}, UNIX_TIMESTAMP())", low, key.dungeonId, key.level);
    else
        CharacterDatabase.Execute("DELETE FROM `mythic_plus_keystone` WHERE `guid` = {}", low);
}

void Mgr::SetKeystone(Player* player, Keystone const& key)
{
    SetKeystone(player->GetGUID(), key);
    if (key.Valid())
        EnsureKeystoneToken(player);
}

void Mgr::ClearKeystoneCache(ObjectGuid guid)
{
    std::lock_guard<std::mutex> g(_keyLock);
    _keys.erase(guid.GetCounter());
    _raidLevels.erase(guid.GetCounter());
}

Mgr::RaidLevel Mgr::GetRaidLevel(Player* player)
{
    uint32 low = player->GetGUID().GetCounter();
    {
        std::lock_guard<std::mutex> g(_keyLock);
        auto it = _raidLevels.find(low);
        if (it != _raidLevels.end())
            return it->second;
    }
    RaidLevel rl;
    rl.level = _raidStartLevel;
    if (QueryResult r = CharacterDatabase.Query("SELECT `level`, `best_level` FROM `mythic_plus_raid_level` WHERE `guid` = {}", low))
    {
        rl.level = std::max<uint8>(2, r->Fetch()[0].Get<uint8>());
        rl.best = r->Fetch()[1].Get<uint8>();
    }
    std::lock_guard<std::mutex> g(_keyLock);
    _raidLevels[low] = rl;
    return rl;
}

void Mgr::SetRaidLevel(ObjectGuid guid, RaidLevel const& rl)
{
    {
        std::lock_guard<std::mutex> g(_keyLock);
        _raidLevels[guid.GetCounter()] = rl;
    }
    CharacterDatabase.Execute("REPLACE INTO `mythic_plus_raid_level` (`guid`, `level`, `best_level`, `updated`) VALUES ({}, {}, {}, {})",
        guid.GetCounter(), rl.level, rl.best, uint64(GameTime::GetGameTime().count()));
}

uint8 Mgr::MaxSelectableRaidLevel(Player* player)
{
    RaidLevel rl = GetRaidLevel(player);
    return std::clamp<uint8>(std::max<uint8>(rl.best + 1, _raidStartLevel), 2, _raidMaxLevel);
}

Keystone Mgr::CreateNewKeystone(uint8 level, uint32 excludeDungeon) const
{
    return CreateNewKeystone(nullptr, level, excludeDungeon, 0);
}

Keystone Mgr::CreateNewKeystone(Player* player, uint8 level, uint32 excludeDungeon, uint8 bracket) const
{
    if (!bracket)
    {
        if (player)
            bracket = HomeBracket(player);
        else if (Dungeon const* ex = GetDungeon(excludeDungeon))
            bracket = ex->bracket;
        else
            bracket = 60;
    }
    std::vector<uint32> ids;
    for (auto const& [id, d] : _dungeons)
        if (!d.IsRaid() && d.bracket == bracket && id != excludeDungeon && CanUseDungeon(player, &d))
            ids.push_back(id);
    if (ids.empty())
        for (auto const& [id, d] : _dungeons)
            if (!d.IsRaid() && d.bracket == bracket && CanUseDungeon(player, &d))
                ids.push_back(id);
    if (ids.empty()) // nothing in that bracket: fall back to anything the player may run
        for (auto const& [id, d] : _dungeons)
            if (!d.IsRaid() && CanUseDungeon(player, &d))
                ids.push_back(id);
    Keystone k;
    if (ids.empty())
        return k;
    k.dungeonId = ids[urand(0, ids.size() - 1)];
    k.level = std::clamp<uint8>(level, 2, _maxLevel);
    return k;
}

void Mgr::EnsureKeystoneToken(Player* player)
{
    if (!player || IsBot(player) || player->HasItemCount(ITEM_KEYSTONE, 1, true))
        return;
    if (!sObjectMgr->GetItemTemplate(ITEM_KEYSTONE))
        return;
    ItemPosCountVec dest;
    if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_KEYSTONE, 1) == EQUIP_ERR_OK)
    {
        if (Item* it = player->StoreNewItem(dest, ITEM_KEYSTONE, true))
            player->SendNewItem(it, 1, true, false);
    }
    else
        ChatHandler(player->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r Your bags are full - free a slot and type .mplus key to receive the Mythic Keystone token.");
}

std::string Mgr::KeystoneText(Keystone const& key) const
{
    if (!key.Valid())
        return "no keystone";
    Dungeon const* d = GetDungeon(key.dungeonId);
    std::ostringstream o;
    o << "|cffa335ee" << (d ? d->name : "unknown dungeon") << " +" << uint32(key.level) << "|r";
    if (d)
        o << " (" << BracketName(d->bracket) << ", timer " << FormatTime(d->timerSec * 1000) << ")";
    return o.str();
}

// =====================================================================================================
// runs
// =====================================================================================================
Run* Mgr::GetRun(uint32 instanceId)
{
    std::lock_guard<std::recursive_mutex> g(_runLock);
    auto it = _runs.find(instanceId);
    return it == _runs.end() ? nullptr : it->second.get();
}

Run* Mgr::GetRunForUnit(Unit const* unit)
{
    if (!unit || !unit->IsInWorld())
        return nullptr;
    Map* map = unit->GetMap();
    if (!map || !map->IsDungeon())
        return nullptr;
    std::lock_guard<std::recursive_mutex> g(_runLock);
    if (_runs.empty())
        return nullptr;
    auto it = _runs.find(map->GetInstanceId());
    return it == _runs.end() ? nullptr : it->second.get();
}

bool Mgr::CanStartIn(Player* player, Dungeon const* dungeon, std::string& error)
{
    Map* map = player->GetMap();
    if (!map || !map->IsDungeon() || map->GetId() != dungeon->mapId)
    {
        error = "Your keystone is for " + dungeon->name + ". Go inside that dungeon first.";
        return false;
    }
    if (!dungeon->MatchesDifficulty(map->GetDifficulty()))
    {
        if (dungeon->IsRaid())
            error = dungeon->name + " is not set up for this raid size / difficulty.";
        else
            error = std::string("Your keystone is for ") + dungeon->name + ": set the dungeon difficulty to " +
                ((dungeon->difficultyMask & 2) ? "Heroic" : "Normal") + " (portrait menu), reset the instance and enter again.";
        return false;
    }
    if (_requireNoBossKilled)
        if (InstanceMap* im = map->ToInstanceMap())
            if (InstanceScript* is = im->GetInstanceScript())
                if (is->GetCompletedEncounterMask())
                {
                    error = "A boss of this instance is already dead (saved lockout). Mythic+ needs a fresh instance: reset it, or wait for the raid lockout.";
                    return false;
                }
    if (!player->IsAlive() || player->IsInCombat())
    {
        error = "You must be alive and out of combat.";
        return false;
    }
    if (_requireGroupLeader)
        if (Group* grp = player->GetGroup())
            if (grp->GetLeaderGUID() != player->GetGUID())
            {
                error = "Only the group leader can start a keystone.";
                return false;
            }
    if (_requireFreshInstance && IsTainted(map->GetInstanceId()))
    {
        error = "Enemies have already been killed in this instance. Reset it (leave, then use 'Reset all instances' on your portrait) and start the key before pulling anything.";
        return false;
    }
    return true;
}

bool Mgr::RequestStart(Player* player, std::string& error)
{
    if (!_enabled)
    {
        error = "Mythic+ is disabled.";
        return false;
    }
    if (player->GetMap() && player->GetMap()->IsRaid())
        return RequestRaidStart(player, error);
    Keystone key = GetKeystone(player);
    if (!key.Valid())
    {
        error = "You have no keystone. Talk to the Keystone Keeper, or a GM can use .mplus givekey.";
        return false;
    }
    Dungeon const* d = GetDungeon(key.dungeonId);
    if (!d || !d->enabled || d->IsRaid())
    {
        error = "Your keystone points to a disabled dungeon. Reroll it at the Keystone Keeper.";
        return false;
    }
    if (!CanUseDungeon(player, d))
    {
        error = d->name + " is not unlocked for you yet (level " + std::to_string(d->minLevel) +
            (UseIpGating() ? ", progression state " + std::to_string(d->reqIpState) : std::string()) + "). Move your keystone to another bracket at the Keystone Keeper.";
        return false;
    }
    if (!CanStartIn(player, d, error))
        return false;

    Map* map = player->GetMap();
    std::lock_guard<std::recursive_mutex> g(_runLock);
    if (_runs.count(map->GetInstanceId()))
    {
        error = "A keystone is already active in this instance.";
        return false;
    }
    auto run = std::make_unique<Run>();
    run->instanceId = map->GetInstanceId();
    run->mapId = map->GetId();
    run->dungeon = d;
    run->level = key.level;
    run->affixes = GetAffixesForLevel(key.level);
    run->ownerGuid = player->GetGUID();
    run->ownerName = player->GetName();
    run->status = RUN_COUNTDOWN;
    run->countdownMs = int32(_countdownSec * 1000);
    run->lastCountdownShown = _countdownSec + 1;
    run->timeLimitMs = d->timerSec * 1000;
    run->hpMult = HealthMultiplier(key.level) * d->hpMult;
    run->dmgMult = DamageMultiplier(key.level) * d->dmgMult;
    _runs[run->instanceId] = std::move(run);
    return true;
}

bool Mgr::RequestRaidStart(Player* player, std::string& error)
{
    if (!_enabled || !_raidEnabled)
    {
        error = "Mythic+ raids are disabled.";
        return false;
    }
    Map* map = player->GetMap();
    Dungeon const* d = FindRaidForMap(map);
    if (!d)
    {
        error = "This is not a Mythic+ raid (or not this raid size / difficulty). See .mplus dungeons.";
        return false;
    }
    if (!CanUseDungeon(player, d))
    {
        error = d->name + " is not unlocked for you yet (level " + std::to_string(d->minLevel) +
            (UseIpGating() ? ", progression state " + std::to_string(d->reqIpState) : std::string()) + ").";
        return false;
    }
    if (_raidRequireLeader)
    {
        Group* grp = player->GetGroup();
        if (!grp || grp->GetLeaderGUID() != player->GetGUID())
        {
            error = "Only the raid leader can start a Mythic+ raid.";
            return false;
        }
    }
    if (!CanStartIn(player, d, error))
        return false;

    RaidLevel rl = GetRaidLevel(player);
    uint8 level = std::clamp<uint8>(rl.level, 2, MaxSelectableRaidLevel(player));
    std::lock_guard<std::recursive_mutex> g(_runLock);
    if (_runs.count(map->GetInstanceId()))
    {
        error = "A Mythic+ run is already active in this instance.";
        return false;
    }
    auto run = std::make_unique<Run>();
    run->raid = true;
    run->instanceId = map->GetInstanceId();
    run->mapId = map->GetId();
    run->dungeon = d;
    run->level = level;
    for (uint32 a : GetAffixesForLevel(level))
        if (std::find(_raidAffixes.begin(), _raidAffixes.end(), a) != _raidAffixes.end())
            run->affixes.push_back(a);
    run->ownerGuid = player->GetGUID();
    run->ownerName = player->GetName();
    run->status = RUN_COUNTDOWN;
    run->countdownMs = int32(_countdownSec * 1000);
    run->lastCountdownShown = _countdownSec + 1;
    run->timeLimitMs = _raidUseTimer ? d->timerSec * 1000 : 0;
    run->hpMult = RaidHealthMultiplier(level) * d->hpMult;
    run->dmgMult = RaidDamageMultiplier(level) * d->dmgMult;
    _runs[run->instanceId] = std::move(run);
    return true;
}

bool Mgr::RequestAbandon(Player* player, std::string& error)
{
    std::lock_guard<std::recursive_mutex> g(_runLock);
    Run* run = GetRunForUnit(player);
    if (!run)
    {
        error = "There is no active keystone in this instance.";
        return false;
    }
    if (run->ownerGuid != player->GetGUID() && player->GetSession()->GetSecurity() < SEC_GAMEMASTER)
    {
        error = "Only " + run->ownerName + " (the keystone owner) can abandon this run.";
        return false;
    }
    run->abandonRequested = true;
    return true;
}

bool Mgr::ForceComplete(Player* player)
{
    std::lock_guard<std::recursive_mutex> g(_runLock);
    Run* run = GetRunForUnit(player);
    if (!run || run->status != RUN_ACTIVE)
        return false;
    run->forceComplete = true;
    return true;
}

void Mgr::StartRun(Map* map, Run* run)
{
    run->status = RUN_ACTIVE;
    run->elapsedMs = 0;
    run->startUnix = uint64(GameTime::GetGameTime().count());

    // scale every creature that already exists in the instance (grids that load later go through OnCreatureAdded)
    for (auto const& [spawnId, creature] : map->GetCreatureBySpawnIdStore())
        ScaleCreature(run, creature);
    for (ObjectGuid const& g : run->pendingScale)
        if (Creature* c = map->GetCreature(g))
            ScaleCreature(run, c);
    run->pendingScale.clear();

    std::ostringstream o;
    o << "|cffff8000[Mythic+]|r " << run->dungeon->name << (run->raid ? " (raid level " : " +") << uint32(run->level) << (run->raid ? ")" : "")
      << " has begun! " << (run->timeLimitMs ? "Time limit " + FormatTime(run->timeLimitMs) : std::string("No timer"))
      << ". Affixes: " << AffixNames(run->affixes)
      << ". Enemy health x" << std::fixed;
    o.precision(2);
    o << run->hpMult << ", damage x" << run->dmgMult << ".";
    Announce(map, o.str(), false);
    Announce(map, "Mythic+ started - GO!", true);
    for (uint32 id : run->affixes)
        if (Affix const* a = GetAffix(id))
            Announce(map, "|cffff8000[Mythic+]|r |cffffd100" + a->name + "|r: " + a->description, false);
}

static void ApplyScaledHealth(Creature* c, CreatureState const& st, float bolsterPct)
{
    float pct = c->GetHealthPct();
    uint32 newMax = std::max<uint32>(1, uint32(float(st.baseHealth) * st.hpMult * (1.f + st.bolster * bolsterPct / 100.f)));
    c->SetCreateHealth(newMax);
    c->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, float(newMax));
    c->UpdateMaxHealth();
    c->SetHealth(std::max<uint32>(1, uint32(float(c->GetMaxHealth()) * pct / 100.f)));
}

void Mgr::ScaleCreature(Run* run, Creature* c)
{
    if (!c || !c->IsInWorld() || !c->IsAlive())
        return;
    if (run->creatures.count(c->GetGUID()))
        return;
    uint32 entry = c->GetEntry();
    if (entry == NPC_KEYSTONE_KEEPER || entry == NPC_SANGUINE_ICHOR || entry == NPC_EXPLOSIVE_ORB)
        return;
    if (c->IsPet() || c->IsTotem() || c->IsCivilian() || c->IsTrigger() || c->GetCharmerOrOwnerPlayerOrPlayerItself())
        return;
    if (!c->IsHostileToPlayers() || c->GetNpcFlags() != UNIT_NPC_FLAG_NONE)
        return;

    CreatureState st;
    st.boss = run->dungeon->bosses.count(entry) || c->IsDungeonBoss() || c->isWorldBoss();
    float base = c->GetFlatModifierValue(UNIT_MOD_HEALTH, BASE_VALUE);
    st.baseHealth = base > 1.f ? uint32(base) : c->GetMaxHealth();
    st.hpMult = run->hpMult;
    st.dmgMult = run->dmgMult;
    // level scaling (Outland / Northrend normal dungeons raised to 70 / 80): bump the level and carry the
    // difference of the core's base stats for that level into the health / damage multipliers
    if (uint8 target = run->dungeon->scaleLevel; target && c->GetLevel() < target)
    {
        CreatureTemplate const* ct = c->GetCreatureTemplate();
        uint8 newLevel = uint8(std::min<uint32>(target + (st.boss ? 2 : 0), DEFAULT_MAX_LEVEL + 3));
        CreatureBaseStats const* oldS = sObjectMgr->GetCreatureBaseStats(c->GetLevel(), ct->unit_class);
        CreatureBaseStats const* newS = sObjectMgr->GetCreatureBaseStats(newLevel, ct->unit_class);
        if (oldS && newS)
        {
            float oh = float(oldS->GenerateHealth(ct)), nh = float(newS->GenerateHealth(ct));
            float od = oldS->GenerateBaseDamage(ct), nd = newS->GenerateBaseDamage(ct);
            if (oh > 0.f && nh > oh)
                st.hpMult *= nh / oh;
            if (od > 0.f && nd > od)
                st.dmgMult *= nd / od;
        }
        c->SetLevel(newLevel);
    }
    if (Affix const* a = GetAffix(AFFIX_FORTIFIED); a && run->HasAffix(AFFIX_FORTIFIED) && !st.boss)
    {
        st.hpMult *= 1.f + a->p1 / 100.f;
        st.dmgMult *= 1.f + a->p2 / 100.f;
    }
    if (Affix const* a = GetAffix(AFFIX_TYRANNICAL); a && run->HasAffix(AFFIX_TYRANNICAL) && st.boss)
    {
        st.hpMult *= 1.f + a->p1 / 100.f;
        st.dmgMult *= 1.f + a->p2 / 100.f;
    }
    run->creatures[c->GetGUID()] = st;
    ApplyScaledHealth(c, st, 0.f);
}

void Mgr::OnCreatureAdded(Creature* creature)
{
    if (!creature || !creature->GetMap() || !creature->GetMap()->IsDungeon())
        return;
    std::lock_guard<std::recursive_mutex> g(_runLock);
    if (_runs.empty())
        return;
    auto it = _runs.find(creature->GetMap()->GetInstanceId());
    if (it == _runs.end() || it->second->status == RUN_FINISHED)
        return;
    it->second->pendingScale.push_back(creature->GetGUID());
}

void Mgr::ModifyDamageDealt(Unit* target, Unit* attacker, uint32& damage)
{
    if (!damage || !attacker || !target || attacker->GetTypeId() != TYPEID_UNIT)
        return;
    if (!target->GetCharmerOrOwnerPlayerOrPlayerItself())
        return; // only damage against players, bots and their pets is scaled
    Run* run = GetRunForUnit(attacker);
    if (!run || run->status != RUN_ACTIVE)
        return;
    Creature* c = attacker->ToCreature();
    if (c->GetCharmerOrOwnerPlayerOrPlayerItself())
        return;

    float mult = run->dmgMult;
    auto it = run->creatures.find(c->GetGUID());
    if (it == run->creatures.end() && c->IsSummon())
        if (Unit* owner = c->GetOwner()) // adds summoned by a boss hit as hard as their master's scaling
            it = run->creatures.find(owner->GetGUID());
    if (it != run->creatures.end())
    {
        CreatureState& st = it->second;
        mult = st.dmgMult;
        if (st.bolster)
            if (Affix const* a = GetAffix(AFFIX_BOLSTERING))
                mult *= 1.f + st.bolster * a->p1 / 100.f;
        if (run->HasAffix(AFFIX_RAGING) && !st.boss)
            if (Affix const* a = GetAffix(AFFIX_RAGING))
            {
                if (!st.enraged && attacker->GetHealthPct() <= a->p1)
                {
                    st.enraged = true;
                    c->TextEmote("%s becomes enraged!", nullptr, false);
                    if (a->spellId)
                        c->CastSpell(c, a->spellId, true);
                }
                if (st.enraged)
                    mult *= 1.f + a->p2 / 100.f;
            }
    }
    damage = uint32(float(damage) * mult);
}

void Mgr::OnUnitDied(Unit* unit, Unit* /*killer*/)
{
    if (!unit || !unit->IsInWorld())
        return;
    Map* map = unit->GetMap();
    if (!map || !map->IsDungeon() || !IsMythicMap(map->GetId()))
        return;

    std::lock_guard<std::recursive_mutex> g(_runLock);
    auto rit = _runs.find(map->GetInstanceId());
    Run* run = rit == _runs.end() ? nullptr : rit->second.get();

    if (Player* p = unit->ToPlayer())
    {
        if (run && run->status == RUN_ACTIVE)
        {
            uint32 pen = run->raid ? _raidDeathPenaltySec : _deathPenaltySec;
            run->deaths++;
            run->penaltyMs += pen * 1000;
            if (pen && run->timeLimitMs)
                Announce(map, "|cffff8000[Mythic+]|r " + p->GetName() + " died: -" + std::to_string(pen) + " s (" + std::to_string(run->deaths) + " deaths).", false);
        }
        return;
    }

    Creature* c = unit->ToCreature();
    if (!c || c->GetCharmerOrOwnerPlayerOrPlayerItself())
        return;
    uint32 entry = c->GetEntry();
    if (entry == NPC_SANGUINE_ICHOR || entry == NPC_EXPLOSIVE_ORB || entry == NPC_KEYSTONE_KEEPER)
        return;

    if (!run || run->status == RUN_COUNTDOWN)
    {
        if (c->IsHostileToPlayers() && !run)
            _tainted.insert(map->GetInstanceId());
        return;
    }
    if (run->status != RUN_ACTIVE)
        return;

    auto it = run->creatures.find(c->GetGUID());
    bool boss = it != run->creatures.end() ? it->second.boss : (run->dungeon->bosses.count(entry) || c->IsDungeonBoss());
    if (boss)
        run->bossesKilled++;

    if (run->dungeon->endBossEntry && entry == run->dungeon->endBossEntry)
    {
        FinishRun(map, run, run->InTime() ? RESULT_TIMED : RESULT_OVERTIME);
        return; // the run is erased on the next map update
    }

    if (!boss)
    {
        if (run->HasAffix(AFFIX_BOLSTERING))
            ApplyBolster(map, run, c);
        if (run->HasAffix(AFFIX_SANGUINE))
            SpawnSanguine(run, c);
        if (run->HasAffix(AFFIX_BURSTING))
            ApplyBursting(map, run);
    }
    it = run->creatures.find(c->GetGUID());
    if (it != run->creatures.end())
        run->creatures.erase(it);
}

void Mgr::OnEncounterDone(Map* map, uint32 dungeonCompleted)
{
    // the core reports the last encounter of an LFG dungeon (also scripted endings: Culling of Stratholme,
    // Halls of Reflection, Trial of the Champion...). Rows with end_boss_entry = 0 complete here.
    if (!dungeonCompleted || !map || !map->IsDungeon())
        return;
    std::lock_guard<std::recursive_mutex> g(_runLock);
    auto it = _runs.find(map->GetInstanceId());
    if (it == _runs.end())
        return;
    Run* run = it->second.get();
    if (run->status != RUN_ACTIVE || run->dungeon->endBossEntry)
        return;
    FinishRun(map, run, run->InTime() ? RESULT_TIMED : RESULT_OVERTIME);
}

void Mgr::ApplyBolster(Map* map, Run* run, Creature* dead)
{
    Affix const* a = GetAffix(AFFIX_BOLSTERING);
    if (!a)
        return;
    float radius = a->p2 > 0.f ? a->p2 : 30.f;
    uint32 n = 0;
    for (auto& [guid, st] : run->creatures)
    {
        if (st.boss || guid == dead->GetGUID())
            continue;
        Creature* c = map->GetCreature(guid);
        if (!c || !c->IsAlive() || !c->IsWithinDist(dead, radius))
            continue;
        st.bolster = std::min<uint8>(st.bolster + 1, 20);
        ApplyScaledHealth(c, st, a->p1);
        if (a->spellId)
            c->CastSpell(c, a->spellId, true);
        ++n;
    }
    if (n)
        dead->TextEmote("Nearby enemies are bolstered!", nullptr, false);
}

void Mgr::SpawnSanguine(Run* run, Creature* dead)
{
    Affix const* a = GetAffix(AFFIX_SANGUINE);
    if (!a)
        return;
    uint32 life = uint32((a->p3 > 0.f ? a->p3 : 20.f) * 1000);
    if (TempSummon* ichor = dead->SummonCreature(NPC_SANGUINE_ICHOR, dead->GetPositionX(), dead->GetPositionY(), dead->GetPositionZ(), 0.f, TEMPSUMMON_TIMED_DESPAWN, life))
    {
        TimedObject t;
        t.guid = ichor->GetGUID();
        t.lifeMs = int32(life);
        t.timerMs = 0;
        t.pos = dead->GetPosition();
        run->pools.push_back(t);
    }
}

void Mgr::ApplyBursting(Map* map, Run* /*run*/)
{
    Affix const* a = GetAffix(AFFIX_BURSTING);
    if (!a)
        return;
    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!p || !p->IsAlive() || p->IsGameMaster())
            continue;
        uint32 tick = std::max<uint32>(1, uint32(float(p->GetMaxHealth()) * a->p1 / 100.f / 4.f));
        for (uint32 i = 1; i <= 4; ++i)
            p->m_Events.AddEventAtOffset([p, tick]()
            {
                if (p->IsAlive() && p->IsInWorld())
                    p->EnvironmentalDamage(DAMAGE_FIRE, tick);
            }, Milliseconds(1000 * i));
    }
}

void Mgr::SpawnExplosiveOrb(Map* map, Run* run)
{
    Affix const* a = GetAffix(AFFIX_EXPLOSIVE);
    if (!a)
        return;
    std::vector<Player*> fighting;
    for (auto const& ref : map->GetPlayers())
        if (Player* p = ref.GetSource())
            if (p->IsAlive() && p->IsInCombat() && !p->IsGameMaster())
                fighting.push_back(p);
    if (fighting.empty())
        return;
    Player* p = fighting[urand(0, fighting.size() - 1)];
    float ang = frand(0.f, 2.f * float(M_PI));
    float x = p->GetPositionX() + 6.f * std::cos(ang);
    float y = p->GetPositionY() + 6.f * std::sin(ang);
    float z = p->GetPositionZ();
    p->UpdateAllowedPositionZ(x, y, z);
    uint32 fuse = uint32((a->p3 > 0.f ? a->p3 : 8.f) * 1000);
    if (TempSummon* orb = p->SummonCreature(NPC_EXPLOSIVE_ORB, x, y, z, 0.f, TEMPSUMMON_TIMED_DESPAWN, fuse + 2000))
    {
        orb->SetFaction(14); // hostile to everyone
        orb->SetReactState(REACT_PASSIVE);
        orb->SetControlled(true, UNIT_STATE_ROOT);
        orb->SetInCombatWithZone();
        orb->TextEmote("An Explosive orb appears! Kill it!", nullptr, false);
        TimedObject t;
        t.guid = orb->GetGUID();
        t.timerMs = int32(fuse);
        run->orbs.push_back(t);
    }
}

void Mgr::TickAffixes(Map* map, Run* run, uint32 diff)
{
    // Grievous: players below the threshold take stacking damage every 3 s while in combat
    if (run->HasAffix(AFFIX_GRIEVOUS))
        if (Affix const* a = GetAffix(AFFIX_GRIEVOUS))
        {
            run->grievousMs += diff;
            if (run->grievousMs >= 3000)
            {
                run->grievousMs = 0;
                for (auto const& ref : map->GetPlayers())
                {
                    Player* p = ref.GetSource();
                    if (!p || !p->IsAlive() || p->IsGameMaster())
                        continue;
                    uint8& stacks = run->grievousStacks[p->GetGUID()];
                    if (p->GetHealthPct() < (a->p2 > 0.f ? a->p2 : 90.f) && p->IsInCombat())
                    {
                        stacks = std::min<uint8>(stacks + 1, 5);
                        p->EnvironmentalDamage(DAMAGE_SLIME, std::max<uint32>(1, uint32(float(p->GetMaxHealth()) * a->p1 / 100.f * stacks)));
                    }
                    else
                        stacks = 0;
                }
            }
        }

    // Quaking: every p1 seconds everyone in combat is interrupted and takes p2 % of max health
    if (run->HasAffix(AFFIX_QUAKING))
        if (Affix const* a = GetAffix(AFFIX_QUAKING))
        {
            run->quakeMs += diff;
            if (run->quakeMs >= uint32((a->p1 > 1.f ? a->p1 : 20.f) * 1000))
            {
                run->quakeMs = 0;
                bool any = false;
                for (auto const& ref : map->GetPlayers())
                {
                    Player* p = ref.GetSource();
                    if (!p || !p->IsAlive() || p->IsGameMaster() || !p->IsInCombat())
                        continue;
                    any = true;
                    p->InterruptNonMeleeSpells(false);
                    p->EnvironmentalDamage(DAMAGE_FALL, std::max<uint32>(1, uint32(float(p->GetMaxHealth()) * a->p2 / 100.f)));
                    if (a->spellId)
                        p->CastSpell(p, a->spellId, true);
                }
                if (any)
                    Announce(map, "The ground quakes!", true);
            }
        }

    // Explosive: spawn orbs while the party is fighting; orbs that survive their fuse explode
    if (run->HasAffix(AFFIX_EXPLOSIVE))
        if (Affix const* a = GetAffix(AFFIX_EXPLOSIVE))
        {
            run->explosiveMs += diff;
            if (run->explosiveMs >= uint32((a->p1 > 1.f ? a->p1 : 12.f) * 1000))
            {
                run->explosiveMs = 0;
                SpawnExplosiveOrb(map, run);
            }
            for (auto it = run->orbs.begin(); it != run->orbs.end();)
            {
                Creature* orb = map->GetCreature(it->guid);
                if (!orb || !orb->IsAlive())
                {
                    it = run->orbs.erase(it);
                    continue;
                }
                it->timerMs -= int32(diff);
                if (it->timerMs <= 0)
                {
                    for (auto const& ref : map->GetPlayers())
                    {
                        Player* p = ref.GetSource();
                        if (p && p->IsAlive() && !p->IsGameMaster() && p->IsWithinDist(orb, 60.f))
                            p->EnvironmentalDamage(DAMAGE_FIRE, std::max<uint32>(1, uint32(float(p->GetMaxHealth()) * a->p2 / 100.f)));
                    }
                    orb->DespawnOrUnsummon();
                    it = run->orbs.erase(it);
                    continue;
                }
                ++it;
            }
        }

    // Sanguine pools: heal enemies and hurt players standing in them, once per second
    if (!run->pools.empty())
        if (Affix const* a = GetAffix(AFFIX_SANGUINE))
            for (auto it = run->pools.begin(); it != run->pools.end();)
            {
                it->lifeMs -= int32(diff);
                it->timerMs += int32(diff);
                if (it->lifeMs <= 0)
                {
                    it = run->pools.erase(it);
                    continue;
                }
                if (it->timerMs >= 1000)
                {
                    it->timerMs = 0;
                    for (auto const& [guid, st] : run->creatures)
                        if (Creature* c = map->GetCreature(guid))
                            if (c->IsAlive() && c->GetExactDist(&it->pos) <= 5.f && c->GetHealth() < c->GetMaxHealth())
                                c->ModifyHealth(int32(float(c->GetMaxHealth()) * a->p1 / 100.f));
                    for (auto const& ref : map->GetPlayers())
                    {
                        Player* p = ref.GetSource();
                        if (p && p->IsAlive() && !p->IsGameMaster() && p->GetExactDist(&it->pos) <= 5.f)
                            p->EnvironmentalDamage(DAMAGE_SLIME, std::max<uint32>(1, uint32(float(p->GetMaxHealth()) * a->p2 / 100.f)));
                    }
                }
                ++it;
            }
}

void Mgr::UpdateMap(Map* map, uint32 diff)
{
    if (!map->IsDungeon())
        return;
    std::lock_guard<std::recursive_mutex> g(_runLock);
    if (_runs.empty())
        return;
    auto it = _runs.find(map->GetInstanceId());
    if (it == _runs.end())
        return;
    Run* run = it->second.get();

    if (run->status == RUN_FINISHED)
    {
        _runs.erase(it);
        return;
    }
    if (run->abandonRequested)
    {
        FinishRun(map, run, RESULT_ABANDONED);
        _runs.erase(it);
        return;
    }

    if (run->status == RUN_COUNTDOWN)
    {
        if (run->lastCountdownShown == _countdownSec + 1)
        {
            // first tick in the map thread: now it is safe to look at the creatures
            if (_requireFreshInstance)
                for (auto const& [spawnId, c] : map->GetCreatureBySpawnIdStore())
                    if (c && !c->IsAlive() && c->IsHostileToPlayers() && c->GetNpcFlags() == UNIT_NPC_FLAG_NONE && !c->IsCivilian())
                    {
                        Announce(map, "|cffff8000[Mythic+]|r Cannot start: enemies have already been killed in this instance. Reset it first.", false);
                        _tainted.insert(run->instanceId);
                        _runs.erase(it);
                        return;
                    }
            Announce(map, "|cffff8000[Mythic+]|r " + run->ownerName + " activated " + run->dungeon->name + (run->raid ? " at raid level " : " +") + std::to_string(run->level) +
                ". Affixes: " + AffixNames(run->affixes) + ". Starting in " + std::to_string(_countdownSec) + " seconds...", false);
            run->lastCountdownShown = _countdownSec;
        }
        run->countdownMs -= int32(diff);
        uint32 left = run->countdownMs > 0 ? uint32((run->countdownMs + 999) / 1000) : 0;
        if (left < run->lastCountdownShown && left > 0 && (left <= 5 || left == 10))
            Announce(map, std::to_string(left) + "...", true);
        run->lastCountdownShown = std::min(run->lastCountdownShown, left);
        if (run->countdownMs <= 0)
            StartRun(map, run);
        return;
    }

    // ---------------- active ----------------
    run->elapsedMs += diff;
    if (!run->pendingScale.empty())
    {
        std::vector<ObjectGuid> pending;
        pending.swap(run->pendingScale);
        for (ObjectGuid const& g2 : pending)
            if (Creature* c = map->GetCreature(g2))
                ScaleCreature(run, c);
    }

    if (run->forceComplete)
    {
        FinishRun(map, run, run->InTime() ? RESULT_TIMED : RESULT_OVERTIME);
        _runs.erase(it);
        return;
    }

    bool human = false;
    for (auto const& ref : map->GetPlayers())
        if (IsHumanPlayer(ref.GetSource()))
            human = true;
    if (!human)
    {
        run->emptyMs += diff;
        if (_abandonEmptySec && run->emptyMs >= _abandonEmptySec * 1000)
        {
            FinishRun(map, run, RESULT_ABANDONED);
            _runs.erase(it);
            return;
        }
    }
    else
        run->emptyMs = 0;

    uint32 total = run->TotalElapsedMs();
    run->announceMs += diff;
    if (!run->timeLimitMs)
        ; // untimed raid: no timer messages
    else if (!run->overtimeAnnounced && total > run->timeLimitMs)
    {
        run->overtimeAnnounced = true;
        Announce(map, run->raid ? std::string("|cffff8000[Mythic+]|r Time is up! Kill the last boss anyway for a reward - this run will not raise your best raid level.")
                                : std::string("|cffff8000[Mythic+]|r Time is up! Finish the dungeon anyway for a reward - the keystone will be downgraded."), false);
        Announce(map, "Mythic+ timer expired", true);
    }
    else if (run->announceMs >= 300000 && total < run->timeLimitMs)
    {
        run->announceMs = 0;
        Announce(map, "|cffff8000[Mythic+]|r " + FormatTime(run->timeLimitMs - total) + " remaining (" + std::to_string(run->deaths) + " deaths, " +
            std::to_string(run->bossesKilled) + " bosses).", false);
    }

    TickAffixes(map, run, diff);
}

void Mgr::OnMapDestroyed(Map* map)
{
    if (!map || !map->IsDungeon())
        return;
    std::lock_guard<std::recursive_mutex> g(_runLock);
    _tainted.erase(map->GetInstanceId());
    auto it = _runs.find(map->GetInstanceId());
    if (it == _runs.end())
        return;
    if (it->second->status == RUN_ACTIVE)
        FinishRun(map, it->second.get(), RESULT_ABANDONED);
    _runs.erase(it);
}

void Mgr::FinishRun(Map* map, Run* run, RunResult result)
{
    if (run->status == RUN_FINISHED)
        return;
    bool wasActive = run->status == RUN_ACTIVE;
    run->status = RUN_FINISHED;
    _tainted.insert(run->instanceId);

    if (run->raid)
    {
        std::string members;
        uint32 total = run->TotalElapsedMs();
        std::ostringstream o;
        if (result == RESULT_ABANDONED)
            o << "|cffff8000[Mythic+]|r " << run->dungeon->name << " (raid level " << uint32(run->level) << ") was abandoned.";
        else
        {
            o << "|cffff8000[Mythic+]|r " << run->dungeon->name << " (raid level " << uint32(run->level) << ") cleared in " << FormatTime(total);
            if (run->timeLimitMs)
                o << " (limit " << FormatTime(run->timeLimitMs) << ")";
            o << ", " << run->deaths << " deaths. ";
            o << (result == RESULT_TIMED ? "|cff1eff00Best raid level updated for everyone inside.|r" : "|cffff2020Over time - best raid level unchanged.|r");
        }
        for (auto const& ref : map->GetPlayers())
            if (Player* p = ref.GetSource())
            {
                members += (members.empty() ? "" : ",") + p->GetName();
                if (result == RESULT_TIMED && !IsBot(p))
                {
                    RaidLevel rl = GetRaidLevel(p);
                    if (run->level > rl.best)
                    {
                        rl.best = run->level;
                        SetRaidLevel(p->GetGUID(), rl);
                    }
                }
            }
        Announce(map, o.str(), false);
        if (result != RESULT_ABANDONED)
        {
            Announce(map, result == RESULT_TIMED ? std::string("Mythic+ raid cleared!") : std::string("Mythic+ raid cleared (over time)"), true);
            GiveUpgradeShards(map, run);
            GiveRewards(map, run, result, result == RESULT_TIMED ? 1 : -1);
        }
        SaveRunLog(run, result, 0, members);
        return;
    }

    int32 change = 0;
    uint32 total = run->TotalElapsedMs();
    if (result == RESULT_TIMED)
    {
        change = 1;
        if (uint64(total) * 100 <= uint64(run->timeLimitMs) * _upgradeThreePct)
            change = 3;
        else if (uint64(total) * 100 <= uint64(run->timeLimitMs) * _upgradeTwoPct)
            change = 2;
    }
    else if (result == RESULT_OVERTIME)
        change = -_downgradeOnOvertime;
    else if (result == RESULT_ABANDONED)
        change = wasActive ? -_downgradeOnAbandon : 0;

    int32 newLevel = std::clamp<int32>(int32(run->level) + change, 2, _maxLevel);
    Keystone nk;
    nk.dungeonId = run->dungeon->id;
    nk.level = uint8(newLevel);
    if (result != RESULT_ABANDONED && _randomizeDungeon)
        nk = CreateNewKeystone(ObjectAccessor::FindPlayer(run->ownerGuid), uint8(newLevel), run->dungeon->id, run->dungeon->bracket);
    if (Player* owner = ObjectAccessor::FindPlayer(run->ownerGuid))
        SetKeystone(owner, nk);
    else
        SetKeystone(run->ownerGuid, nk);

    std::string members;
    for (auto const& ref : map->GetPlayers())
        if (Player* p = ref.GetSource())
            members += (members.empty() ? "" : ",") + p->GetName();

    std::ostringstream o;
    if (result == RESULT_ABANDONED)
        o << "|cffff8000[Mythic+]|r " << run->dungeon->name << " +" << uint32(run->level) << " was abandoned. New keystone: " << KeystoneText(nk) << ".";
    else
    {
        o << "|cffff8000[Mythic+]|r " << run->dungeon->name << " +" << uint32(run->level) << " completed in " << FormatTime(total)
          << " (limit " << FormatTime(run->timeLimitMs) << ", " << run->deaths << " deaths). ";
        if (change > 0)
            o << "|cff1eff00Timed! Keystone upgraded +" << change << "|r. ";
        else
            o << "|cffff2020Over time - keystone downgraded.|r ";
        o << "New keystone for " << run->ownerName << ": " << KeystoneText(nk) << ".";
    }
    Announce(map, o.str(), false);
    if (result != RESULT_ABANDONED)
        Announce(map, change > 0 ? "Mythic+ timed! +" + std::to_string(change) : std::string("Mythic+ completed (over time)"), true);

    if (result == RESULT_TIMED || result == RESULT_OVERTIME)
    {
        GiveUpgradeShards(map, run);
        GiveRewards(map, run, result, change);
    }
    SaveRunLog(run, result, change, members);
}

void Mgr::SaveRunLog(Run* run, RunResult result, int32 keyChange, std::string const& members)
{
    std::string aff;
    for (uint32 a : run->affixes)
        aff += (aff.empty() ? "" : ",") + std::to_string(a);
    std::string m = members;
    CharacterDatabase.EscapeString(m);
    CharacterDatabase.Execute("INSERT INTO `mythic_plus_runs` (`instance_id`, `map_id`, `dungeon_id`, `level`, `affixes`, `owner_guid`, `members`, `start_time`, `duration_sec`, "
        "`time_limit_sec`, `deaths`, `result`, `key_change`) VALUES ({}, {}, {}, {}, '{}', {}, '{}', {}, {}, {}, {}, {}, {})",
        run->instanceId, run->mapId, run->dungeon->id, run->level, aff, run->ownerGuid.GetCounter(), m, run->startUnix,
        run->TotalElapsedMs() / 1000, run->timeLimitMs / 1000, run->deaths, uint32(result), keyChange);
}

// =====================================================================================================
// rewards
// =====================================================================================================
void Mgr::GiveRewards(Map* map, Run* run, RunResult result, int32 keyChange)
{
    LootTier const* tier = GetTierForLevel(run->level);
    if (!tier || run->dungeon->lootPool.empty())
        return;
    uint32 count = result == RESULT_TIMED ? _itemsPerPlayer + (keyChange >= 2 ? _bonusItemsForPlus2 : 0) : _overtimeItems;
    if (run->raid)
        count = result == RESULT_TIMED ? _raidItemsPerPlayer : _raidOvertimeItems;
    if (!count)
        return;

    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!p || (IsBot(p) && !_botsGetLoot))
            continue;

        std::vector<uint32> usable, any;
        for (uint32 base : run->dungeon->lootPool)
        {
            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(TierEntry(base, tier->tier));
            if (!proto)
                continue;
            any.push_back(base);
            if (p->CanUseItem(proto) == EQUIP_ERR_OK)
                usable.push_back(base);
        }
        std::vector<uint32>& pick = usable.empty() ? any : usable;
        if (pick.empty())
        {
            ChatHandler(p->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r No tier items found - import sql/world/42_mythic_plus_tier_items.sql and restart the worldserver.");
            continue;
        }
        Acore::Containers::RandomShuffle(pick);
        for (uint32 i = 0; i < count && i < pick.size(); ++i)
            GiveTierItem(p, pick[i], tier->tier, run->level, true);
    }
}

Item* Mgr::GiveTierItem(Player* player, uint32 baseEntry, uint8 tier, uint8 keyLevel, bool rollBonus)
{
    uint32 entry = tier ? TierEntry(baseEntry, tier) : baseEntry;
    if (!sObjectMgr->GetItemTemplate(entry))
        return nullptr;
    Item* item = Item::CreateItem(entry, 1, player);
    if (!item)
        return nullptr;
    if (rollBonus && _bonusEnabled)
        RollBonuses(player, item, keyLevel, ROLL_MYTHIC);

    ItemPosCountVec dest;
    if (player->CanStoreItem(NULL_BAG, NULL_SLOT, dest, item, false) == EQUIP_ERR_OK)
    {
        Item* stored = player->StoreItem(dest, item, true);
        player->SendNewItem(stored, 1, true, false);
        return stored;
    }
    if (_mailIfBagsFull)
    {
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        item->SaveToDB(trans);
        MailDraft("Mythic+ reward", "Your bags were full, so your Mythic+ reward was sent by mail.")
            .AddItem(item)
            .SendMailTo(trans, MailReceiver(player, player->GetGUID().GetCounter()), MailSender(MAIL_NORMAL, 0, MAIL_STATIONERY_GM), MAIL_CHECK_MASK_COPIED);
        CharacterDatabase.CommitTransaction(trans);
        ChatHandler(player->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r Bags full - your reward was mailed to you.");
        return item;
    }
    delete item;
    return nullptr;
}


// ---------------------------------------------------------------------------------------------
// Cross-module API (used by mod-world-quests, optional for anything else).
// C linkage so another module can reference it weakly and still link when this module is absent.
// Returns 0 = nothing changed (disabled, bot, already at cap), 1 = new keystone created at
// MythicPlus.StartLevel, 2 = existing keystone raised by one level (never above maxBumpLevel or
// MythicPlus.MaxLevel). 'out' receives a short human readable description (may be null).
// Must be called from the player's map/session thread (same rule as the rest of the keystone API).
// ---------------------------------------------------------------------------------------------
extern "C" int MythicPlusApi_GrantOrBumpKey(Player* player, uint8 maxBumpLevel, char* out, size_t outLen)
{
    using namespace MythicPlus;
    auto write = [&](std::string const& s)
    {
        if (out && outLen)
        {
            size_t n = std::min(outLen - 1, s.size());
            std::memcpy(out, s.data(), n);
            out[n] = 0;
        }
    };
    write("");
    if (!player || !sMythicPlus->_enabled || Mgr::IsBot(player))
        return 0;
    Keystone key = sMythicPlus->GetKeystone(player);
    if (!key.Valid())
    {
        Keystone k = sMythicPlus->CreateNewKeystone(player, sMythicPlus->_startLevel);
        if (!k.Valid())
            return 0;
        sMythicPlus->SetKeystone(player, k);
        write(sMythicPlus->KeystoneText(k));
        return 1;
    }
    uint8 cap = std::min<uint8>(maxBumpLevel ? maxBumpLevel : sMythicPlus->_maxLevel, sMythicPlus->_maxLevel);
    if (key.level >= cap)
        return 0;
    key.level = uint8(key.level + 1);
    // a key from an older era moves to the player's current bracket (e.g. a Classic key bumped by a Northrend world quest)
    Dungeon const* kd = sMythicPlus->GetDungeon(key.dungeonId);
    uint8 home = sMythicPlus->HomeBracket(player);
    if (!kd || kd->bracket < home || !sMythicPlus->CanUseDungeon(player, kd))
    {
        Keystone moved = sMythicPlus->CreateNewKeystone(player, key.level, 0, home);
        if (moved.Valid())
            key = moved;
    }
    sMythicPlus->SetKeystone(player, key);
    write(sMythicPlus->KeystoneText(key));
    return 2;
}
