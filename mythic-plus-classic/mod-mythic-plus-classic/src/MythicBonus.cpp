/*
 * mod-mythic-plus-classic : random item bonuses (stat enchants + custom procs scaled by AP / SP)
 */
#include "MythicPlus.h"

#include "Chat.h"
#include "DatabaseEnv.h"
#include "DBCStores.h"
#include "GameTime.h"
#include "Item.h"
#include "Mail.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldSession.h"
#include <algorithm>
#include <sstream>

using namespace MythicPlus;

namespace
{
    char const* TypeName(uint8 t)
    {
        switch (t)
        {
            case BONUS_STAT_ENCHANT:        return "enchant";
            case BONUS_PROC_ON_HIT_TAKEN:   return "when struck";
            case BONUS_PROC_ON_SPELL_CAST:  return "on spell cast";
            case BONUS_PROC_EXTRA_SWING:    return "extra swing";
            case BONUS_PROC_DOUBLE_SPECIAL: return "double special";
            case BONUS_PROC_ON_MELEE_HIT:   return "on melee hit";
            default:                        return "?";
        }
    }

    std::string ItemName(Item* item)
    {
        return item && item->GetTemplate() ? item->GetTemplate()->Name1 : std::string("item");
    }
}

std::vector<ItemBonus> Mgr::GetItemBonuses(uint32 itemGuidLow)
{
    std::shared_lock<std::shared_mutex> g(_bonusLock);
    auto it = _itemBonuses.find(itemGuidLow);
    return it == _itemBonuses.end() ? std::vector<ItemBonus>() : it->second;
}

std::string Mgr::DescribeBonus(Bonus const* b, Player* forPlayer) const
{
    std::ostringstream o;
    o << "|cff1eff00" << b->name << "|r";
    if (b->IsProc())
    {
        o << " (" << TypeName(b->type);
        if (b->chance > 0.f)
            o << ", " << b->chance << "%";
        if (b->icdMs)
            o << ", " << (b->icdMs / 1000.f) << "s cd";
        o << ")";
        if (forPlayer && b->type != BONUS_PROC_EXTRA_SWING && b->type != BONUS_PROC_DOUBLE_SPECIAL && (b->scaling != SCALE_NONE || b->flatValue))
            o << " ~" << ComputeBpValue(forPlayer, b) << " now" << (b->ilvlScaling ? " (more on higher item levels)" : "");
    }
    if (!b->description.empty())
        o << ": " << b->description;
    return o.str();
}

uint8 Mgr::FindFreeStatSlot(Item* item) const
{
    if (!item || !item->GetTemplate())
        return 255;
    ItemTemplate const* proto = item->GetTemplate();
    bool hasRandomProps = proto->RandomProperty != 0 || proto->RandomSuffix != 0;
    for (uint8 slot : _statSlots)
    {
        if (slot >= PROP_ENCHANTMENT_SLOT_0 && hasRandomProps)
            continue; // random "of the X" items keep their own stats in the PROP slots
        if (slot == BONUS_ENCHANTMENT_SLOT && proto->socketBonus)
            continue;
        if (item->GetEnchantmentId(EnchantmentSlot(slot)))
            continue;
        return slot;
    }
    return 255;
}

bool Mgr::AddBonusToItem(Player* owner, Item* item, Bonus const* bonus, bool announce, uint8 upgradeLevel, uint8 source)
{
    if (!item || !bonus)
        return false;
    uint32 low = item->GetGUID().GetCounter();
    std::vector<ItemBonus> existing = GetItemBonuses(low);
    for (ItemBonus const& ib : existing)
        if (ib.bonusId == bonus->id)
            return false;

    ItemBonus nb;
    nb.bonusId = bonus->id;
    nb.source = source;
    if (bonus->type == BONUS_STAT_ENCHANT)
    {
        uint32 enchantId = bonus->enchantId;
        if (bonus->IsLadder())
        {
            if (!upgradeLevel)
                upgradeLevel = RollUpgradeLevel(0);
            upgradeLevel = std::min<uint8>(upgradeLevel, UPGRADE_LEVELS);
            UpgradeStep const* step = nullptr;
            for (uint8 l = upgradeLevel; l >= 1 && !step; --l) // a level whose enchant failed validation falls back to the next lower one
                if ((step = GetUpgradeStep(bonus->upgradeStat, l)))
                    upgradeLevel = l;
            if (!step)
                return false;
            enchantId = step->enchantId;
            nb.upgradeLevel = upgradeLevel;
        }
        nb.enchantId = enchantId;
        nb.enchantSlot = FindFreeStatSlot(item);
        if (nb.enchantSlot == 255)
            return false; // no free slot
        bool equipped = owner && item->IsEquipped() && item->GetOwnerGUID() == owner->GetGUID();
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(nb.enchantSlot), false);
        item->SetEnchantment(EnchantmentSlot(nb.enchantSlot), enchantId, 0, 0);
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(nb.enchantSlot), true);
        if (owner && item->IsInWorld())
            item->SetState(ITEM_CHANGED, owner);
    }

    {
        std::unique_lock<std::shared_mutex> g(_bonusLock);
        _itemBonuses[low].push_back(nb);
    }
    CharacterDatabase.Execute("REPLACE INTO `mythic_item_bonus` (`item_guid`, `bonus_id`, `enchant_slot`, `item_entry`, `created`, `enchant_id`, `upgrade_level`, `source`) "
        "VALUES ({}, {}, {}, {}, UNIX_TIMESTAMP(), {}, {}, {})",
        low, bonus->id, nb.enchantSlot, item->GetEntry(), nb.enchantId, nb.upgradeLevel, nb.source);

    if (announce && owner && !IsBot(owner))
        ChatHandler(owner->GetSession()).PSendSysMessage("|cffff8000[Mythic+]|r {} rolled a bonus: {}", ItemName(item), DescribeItemBonus(nb, owner));
    return true;
}

bool Mgr::RemoveItemBonus(Player* owner, Item* item, uint32 bonusId)
{
    if (!item)
        return false;
    uint32 low = item->GetGUID().GetCounter();
    ItemBonus found;
    bool have = false;
    for (ItemBonus const& ib : GetItemBonuses(low))
        if (ib.bonusId == bonusId)
        {
            found = ib;
            have = true;
        }
    if (!have)
        return false;
    if (found.enchantSlot != 255 && item->GetEnchantmentId(EnchantmentSlot(found.enchantSlot)) == EffectiveEnchant(found))
    {
        bool equipped = owner && item->IsEquipped() && item->GetOwnerGUID() == owner->GetGUID();
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(found.enchantSlot), false);
        item->ClearEnchantment(EnchantmentSlot(found.enchantSlot));
        if (owner && item->IsInWorld())
            item->SetState(ITEM_CHANGED, owner);
    }
    {
        std::unique_lock<std::shared_mutex> g(_bonusLock);
        auto it = _itemBonuses.find(low);
        if (it != _itemBonuses.end())
        {
            it->second.erase(std::remove_if(it->second.begin(), it->second.end(), [bonusId](ItemBonus const& b) { return b.bonusId == bonusId; }), it->second.end());
            if (it->second.empty())
                _itemBonuses.erase(it);
        }
    }
    CharacterDatabase.Execute("DELETE FROM `mythic_item_bonus` WHERE `item_guid` = {} AND `bonus_id` = {}", low, bonusId);
    return true;
}

void Mgr::ClearItemBonuses(Player* owner, Item* item)
{
    if (!item)
        return;
    uint32 low = item->GetGUID().GetCounter();
    std::vector<ItemBonus> existing = GetItemBonuses(low);
    for (ItemBonus const& ib : existing)
    {
        if (ib.enchantSlot == 255)
            continue;
        uint32 enchantId = EffectiveEnchant(ib);
        if (enchantId && item->GetEnchantmentId(EnchantmentSlot(ib.enchantSlot)) != enchantId)
            continue; // slot was overwritten by something else since
        bool equipped = owner && item->IsEquipped();
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(ib.enchantSlot), false);
        item->ClearEnchantment(EnchantmentSlot(ib.enchantSlot));
        if (owner && item->IsInWorld())
            item->SetState(ITEM_CHANGED, owner);
    }
    {
        std::unique_lock<std::shared_mutex> g(_bonusLock);
        _itemBonuses.erase(low);
    }
    CharacterDatabase.Execute("DELETE FROM `mythic_item_bonus` WHERE `item_guid` = {}", low);
}

uint32 Mgr::RollBonuses(Player* owner, Item* item, uint8 keyLevel, RollMode mode)
{
    if (!_bonusEnabled || !item)
        return 0;
    ItemTemplate const* proto = item->GetTemplate();
    if (!proto || (proto->Class != ITEM_CLASS_WEAPON && proto->Class != ITEM_CLASS_ARMOR) || proto->InventoryType == INVTYPE_NON_EQUIP)
        return 0;
    uint32 base = BaseEntryOf(proto->ItemId);
    uint32 reqLevel = proto->RequiredLevel ? proto->RequiredLevel : (owner ? owner->GetLevel() : 0);

    std::vector<Bonus const*> candidates;
    for (auto const& [id, b] : _bonuses)
    {
        if (!b.enabled || b.weight == 0 || keyLevel < b.minKeyLevel)
            continue;
        if ((b.minReqLevel && reqLevel < b.minReqLevel) || (b.maxReqLevel && reqLevel > b.maxReqLevel))
            continue; // item level band (Classic / Outland / Northrend stat rows)
        if (!b.itemEntries.empty())
        {
            if (!b.itemEntries.count(base) && !b.itemEntries.count(proto->ItemId))
                continue;
        }
        else
        {
            if (mode == ROLL_EXPLICIT)
                continue;
            if (b.itemClass >= 0 && uint32(b.itemClass) != proto->Class)
                continue;
            if (b.subclassMask && !(b.subclassMask & (1u << proto->SubClass)))
                continue;
            if (b.invTypeMask && !(b.invTypeMask & (1u << proto->InventoryType)))
                continue;
        }
        candidates.push_back(&b);
    }
    if (candidates.empty())
        return 0;

    float chance = mode == ROLL_EXPLICIT ? _bonusExplicitChance
                 : mode == ROLL_ANY_LOOT ? _bonusAnyLootChance
                 : _bonusChanceBase + _bonusChancePerLevel * keyLevel;
    chance = std::min(chance, 100.f);

    uint32 added = 0, procs = 0;
    for (ItemBonus const& ib : GetItemBonuses(item->GetGUID().GetCounter()))
        if (Bonus const* b = GetBonus(ib.bonusId); b && b->IsProc())
            ++procs;

    for (uint32 n = 0; n < _bonusMaxPerItem; ++n)
    {
        if (!roll_chance_f(n == 0 ? chance : chance / 2.f))
            break;
        uint32 total = 0;
        for (Bonus const* b : candidates)
            if (!(b->IsProc() && procs >= _bonusMaxProcs))
                total += b->weight;
        if (!total)
            break;
        uint32 r = urand(1, total);
        Bonus const* pick = nullptr;
        for (Bonus const* b : candidates)
        {
            if (b->IsProc() && procs >= _bonusMaxProcs)
                continue;
            if (r <= b->weight)
            {
                pick = b;
                break;
            }
            r -= b->weight;
        }
        if (!pick)
            break;
        candidates.erase(std::remove(candidates.begin(), candidates.end(), pick), candidates.end());
        // stat ladder rows also roll their upgrade level 1..10 from the chance row of this key's tier
        uint8 upgradeLevel = pick->IsLadder() ? RollUpgradeLevel(UpgradeTierForLevel(mode == ROLL_MYTHIC ? keyLevel : 0)) : 0;
        if (AddBonusToItem(owner, item, pick, true, upgradeLevel, SOURCE_DROP))
        {
            ++added;
            if (pick->IsProc())
                ++procs;
        }
        if (candidates.empty())
            break;
    }
    return added;
}

void Mgr::OnItemObtained(Player* player, Item* item)
{
    if (!_enabled || !_bonusEnabled || !player || !item || IsBot(player))
        return;
    if (!GetItemBonuses(item->GetGUID().GetCounter()).empty())
        return;
    if (_bonusOnAnyLoot)
    {
        RollBonuses(player, item, 0, ROLL_ANY_LOOT);
        return;
    }
    if (_bonusExplicitAnywhere)
        RollBonuses(player, item, 0, ROLL_EXPLICIT);
}

void Mgr::GiveTestKit(Player* player)
{
    QueryResult r = WorldDatabase.Query("SELECT `item_entry`, `bonus_id`, `tier` FROM `mythic_plus_testkit` ORDER BY `sort`");
    if (!r)
    {
        ChatHandler(player->GetSession()).SendSysMessage("world.mythic_plus_testkit is empty.");
        return;
    }
    do
    {
        Field* f = r->Fetch();
        uint32 entry = f[0].Get<uint32>();
        uint32 bonusId = f[1].Get<uint32>();
        uint8 tier = f[2].Get<uint8>();
        uint32 real = tier ? TierEntry(entry, tier) : entry;
        if (!sObjectMgr->GetItemTemplate(real))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Test kit: item {} does not exist (tier items imported?)", real);
            continue;
        }
        Item* item = Item::CreateItem(real, 1, player);
        if (!item)
            continue;
        if (Bonus const* b = GetBonus(bonusId))
            AddBonusToItem(player, item, b, false);
        ItemPosCountVec dest;
        if (player->CanStoreItem(NULL_BAG, NULL_SLOT, dest, item, false) == EQUIP_ERR_OK)
        {
            Item* stored = player->StoreItem(dest, item, true);
            player->SendNewItem(stored, 1, true, false);
            Bonus const* b = GetBonus(bonusId);
            ChatHandler(player->GetSession()).PSendSysMessage("Test kit: {} -> {}", ItemName(stored), b ? DescribeBonus(b, player) : std::string("no bonus"));
        }
        else
        {
            ClearItemBonuses(nullptr, item);
            delete item;
            ChatHandler(player->GetSession()).SendSysMessage("Test kit: bags full.");
            return;
        }
    } while (r->NextRow());
}

// ------------------------------------------------------------------------------------------------
// upgrade levels (stat ladders) and the Keystone Keeper upgrade
// ------------------------------------------------------------------------------------------------
uint32 Mgr::EffectiveEnchant(ItemBonus const& ib) const
{
    if (ib.enchantId)
        return ib.enchantId;
    Bonus const* b = GetBonus(ib.bonusId);
    return b && b->type == BONUS_STAT_ENCHANT ? b->enchantId : 0;
}

std::string Mgr::DescribeItemBonus(ItemBonus const& ib, Player* forPlayer) const
{
    Bonus const* b = GetBonus(ib.bonusId);
    if (!b)
        return "unknown bonus #" + std::to_string(ib.bonusId);
    if (b->type != BONUS_STAT_ENCHANT)
        return DescribeBonus(b, forPlayer);

    std::string text;
    bool custom = false;
    uint32 enchantId = EffectiveEnchant(ib);
    SpellItemEnchantmentEntry const* e = enchantId ? sSpellItemEnchantmentStore.LookupEntry(enchantId) : nullptr;
    if (b->IsLadder() && ib.upgradeLevel)
        if (UpgradeStat const* us = GetUpgradeStat(b->upgradeStat))
        {
            if (e)
                text = "+" + std::to_string(e->amount[0]) + " " + us->name;
            UpgradeStep const& s = us->steps[std::min<uint8>(ib.upgradeLevel, UPGRADE_LEVELS) - 1];
            custom = s.enchantId == enchantId && s.custom;
        }
    if (text.empty() && e && e->description[0] && *e->description[0])
        text = e->description[0];
    if (text.empty())
        text = b->name;

    std::ostringstream o;
    o << "|cff1eff00" << text << "|r";
    if (ib.upgradeLevel)
        o << " (upgrade level " << uint32(ib.upgradeLevel) << "/" << uint32(UPGRADE_LEVELS) << ")";
    if (ib.source == SOURCE_KEEPER)
        o << " [Keystone Keeper]";
    if (custom)
        o << " |cff808080(server-side enchant: may not show on the item tooltip)|r";
    return o.str();
}

UpgradeStat const* Mgr::GetUpgradeStat(uint8 stat) const
{
    auto it = _upgradeStats.find(stat);
    return it == _upgradeStats.end() ? nullptr : &it->second;
}

UpgradeStep const* Mgr::GetUpgradeStep(uint8 stat, uint8 level) const
{
    if (level < 1 || level > UPGRADE_LEVELS)
        return nullptr;
    UpgradeStat const* us = GetUpgradeStat(stat);
    if (!us || !us->steps[level - 1].enchantId)
        return nullptr;
    return &us->steps[level - 1];
}

uint8 Mgr::UpgradeTierForLevel(uint8 keyOrRaidLevel) const
{
    // same bands as the reward tiers (mythic_plus_loot_tiers): +2-4 tier 1, 5-7 tier 2, 8-10 tier 3, 11-14 tier 4,
    // 15-30 tier 5, 31-35 tier 6, 36-40 tier 7, 41-45 tier 8, 46-50 tier 9; below +2 (or no key) tier 0
    LootTier const* t = keyOrRaidLevel >= 2 ? GetTierForLevel(keyOrRaidLevel) : nullptr;
    return t ? std::min<uint8>(t->tier, UPGRADE_MAX_TIER) : 0;
}

uint8 Mgr::RollUpgradeLevel(uint8 tier) const
{
    return PickUpgradeLevel(_upgradeBase, tier, float(rand_norm()));
}

uint8 Mgr::PlayerUpgradeLevelSource(Player* player)
{
    if (!player)
        return 0;
    Keystone k = GetKeystone(player);
    uint8 keyLevel = k.Valid() ? k.level : 0;
    uint8 raidBest = _raidEnabled ? GetRaidLevel(player).best : 0;
    return UpgradeTierForLevel(raidBest) > UpgradeTierForLevel(keyLevel) ? raidBest : keyLevel;
}

bool Mgr::GetKeeperBonus(Item* item, ItemBonus& out)
{
    if (!item)
        return false;
    for (ItemBonus const& ib : GetItemBonuses(item->GetGUID().GetCounter()))
        if (ib.source == SOURCE_KEEPER)
        {
            out = ib;
            return true;
        }
    return false;
}

bool Mgr::IsKeeperEligible(Player* player, Item* item, std::string* why)
{
    auto no = [why](char const* reason) { if (why) *why = reason; return false; };
    if (!player || !item || item->GetOwnerGUID() != player->GetGUID())
        return no("That item is not yours.");
    ItemTemplate const* proto = item->GetTemplate();
    if (!proto || (proto->Class != ITEM_CLASS_WEAPON && proto->Class != ITEM_CLASS_ARMOR))
        return no("Only weapons and armor can be upgraded.");
    if (proto->InventoryType == INVTYPE_NON_EQUIP || proto->InventoryType == INVTYPE_BODY || proto->InventoryType == INVTYPE_TABARD)
        return no("Only weapons and armor can be upgraded (no shirts or tabards).");
    if (!Player::IsEquipmentPos(item->GetPos()) && !Player::IsInventoryPos(item->GetPos()))
        return no("The item has to be equipped or in your bags (not in the bank).");
    if (item->IsBroken())
        return no("Repair the item first.");
    bool keeper = false;
    for (ItemBonus const& ib : GetItemBonuses(item->GetGUID().GetCounter()))
    {
        if (ib.source != SOURCE_KEEPER)
            return no("This item already rolled a Mythic+ bonus when it dropped, so it cannot take a Keeper upgrade.");
        keeper = true;
    }
    if (!keeper && FindFreeStatSlot(item) == 255)
        return no("This item has no free enchant slot for an upgrade (random-stat item with a socket bonus).");
    return true;
}

bool Mgr::KeeperUpgrade(Player* player, Item* item, std::string& message)
{
    if (!_enabled || !_bonusEnabled || !_upgradeKeeperEnabled || !player || IsBot(player))
    {
        message = "Keystone Keeper upgrades are disabled.";
        return false;
    }
    if (!IsKeeperEligible(player, item, &message))
        return false;
    if (!player->HasItemCount(ITEM_UPGRADE_SHARD, 1, false))
    {
        message = "You need a Mythic Upgrade Shard. Every finished Mythic+ dungeon or raid gives one to each player inside.";
        return false;
    }

    ItemTemplate const* proto = item->GetTemplate();
    uint8 sourceLevel = PlayerUpgradeLevelSource(player);
    uint8 tier = UpgradeTierForLevel(sourceLevel);
    uint8 reqLevel = uint8(std::min<uint32>(proto->RequiredLevel ? proto->RequiredLevel : player->GetLevel(), 255));

    std::vector<Bonus const*> candidates;
    uint32 total = 0;
    for (auto const& [id, b] : _bonuses)
    {
        if (!b.IsLadder() || !b.enabled || b.weight == 0 || !b.itemEntries.empty() || sourceLevel < b.minKeyLevel)
            continue;
        if ((b.minReqLevel && reqLevel < b.minReqLevel) || (b.maxReqLevel && reqLevel > b.maxReqLevel))
            continue;
        if (b.itemClass >= 0 && uint32(b.itemClass) != proto->Class)
            continue;
        if (b.subclassMask && !(b.subclassMask & (1u << proto->SubClass)))
            continue;
        if (b.invTypeMask && !(b.invTypeMask & (1u << proto->InventoryType)))
            continue;
        candidates.push_back(&b);
        total += b.weight;
    }
    if (candidates.empty() || !total)
    {
        message = "No upgrade stat fits this item type. Your shard was not used.";
        return false;
    }
    uint32 r = urand(1, total);
    Bonus const* pick = candidates.back();
    for (Bonus const* b : candidates)
    {
        if (r <= b->weight)
        {
            pick = b;
            break;
        }
        r -= b->weight;
    }

    // resolve the level the item would really get (levels with an invalid enchant fall back to the next lower one)
    uint8 level = RollUpgradeLevel(tier);
    UpgradeStep const* step = nullptr;
    for (uint8 l = level; l >= 1 && !step; --l)
        if ((step = GetUpgradeStep(pick->upgradeStat, l)))
            level = l;
    if (!step)
    {
        message = "The upgrade ladder for that stat is not loaded (check mythic_plus_upgrade_ladder). Your shard was not used.";
        return false;
    }

    // pay: the shard is used even if the roll is not higher than the current upgrade
    player->DestroyItemCount(ITEM_UPGRADE_SHARD, 1, true);

    UpgradeStat const* us = GetUpgradeStat(pick->upgradeStat);
    std::string rolled = "+" + std::to_string(step->amount) + " " + (us ? us->name : pick->name) + " (upgrade level " + std::to_string(level) + "/10)";

    ItemBonus old;
    bool hasOld = GetKeeperBonus(item, old);
    if (hasOld && level <= old.upgradeLevel)
    {
        message = "The shard rolled " + rolled + ", which is not higher than the current upgrade " + DescribeItemBonus(old, player) +
            ". The item keeps its upgrade; the shard is used up.";
        return true;
    }
    if (hasOld)
        RemoveItemBonus(player, item, old.bonusId);
    if (!AddBonusToItem(player, item, pick, false, level, SOURCE_KEEPER))
    {
        // should not happen (eligibility checked a free slot); put things back and refund the shard
        if (hasOld)
            if (Bonus const* ob = GetBonus(old.bonusId))
                AddBonusToItem(player, item, ob, false, old.upgradeLevel, SOURCE_KEEPER);
        ItemPosCountVec dest;
        if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_UPGRADE_SHARD, 1) == EQUIP_ERR_OK)
            if (Item* s = player->StoreNewItem(dest, ITEM_UPGRADE_SHARD, true))
                player->SendNewItem(s, 1, true, false);
        message = "The upgrade could not be applied (no free enchant slot). Your shard was returned.";
        return false;
    }

    // the upgrade is not refundable at a vendor; binding is left alone, so an unbound item can still be passed on
    if (item->IsRefundable())
        item->SetNotRefundable(player);

    ItemBonus now;
    GetKeeperBonus(item, now);
    message = ItemName(item) + " upgraded: " + DescribeItemBonus(now, player) + (hasOld ? " (replaces upgrade level " + std::to_string(old.upgradeLevel) + ")." : ".");
    return true;
}

void Mgr::GiveUpgradeShards(Map* map, Run* run)
{
    if (!map || !run || !_upgradeKeeperEnabled)
        return;
    uint32 count = run->raid ? _shardsPerRaid : _shardsPerDungeon;
    if (!count)
        return;
    if (!sObjectMgr->GetItemTemplate(ITEM_UPGRADE_SHARD))
    {
        LOG_ERROR("module", "[MythicPlus] item {} (Mythic Upgrade Shard) is missing - import sql/world/43_mythic_plus_npcs_items.sql and restart", ITEM_UPGRADE_SHARD);
        return;
    }
    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!p || IsBot(p) || !p->GetSession())
            continue; // bots never get shards
        ItemPosCountVec dest;
        if (p->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_UPGRADE_SHARD, count) == EQUIP_ERR_OK)
        {
            if (Item* it = p->StoreNewItem(dest, ITEM_UPGRADE_SHARD, true))
                p->SendNewItem(it, count, true, false);
        }
        else if (_mailIfBagsFull)
        {
            if (Item* it = Item::CreateItem(ITEM_UPGRADE_SHARD, count, p))
            {
                CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
                it->SaveToDB(trans);
                MailDraft("Mythic Upgrade Shard", "Your bags were full, so your Mythic Upgrade Shard was sent by mail.")
                    .AddItem(it)
                    .SendMailTo(trans, MailReceiver(p, p->GetGUID().GetCounter()), MailSender(MAIL_NORMAL, 0, MAIL_STATIONERY_GM), MAIL_CHECK_MASK_COPIED);
                CharacterDatabase.CommitTransaction(trans);
                ChatHandler(p->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r Bags full - your Mythic Upgrade Shard was mailed to you.");
            }
            continue;
        }
        else
        {
            ChatHandler(p->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r Bags full - no Mythic Upgrade Shard for this run.");
            continue;
        }
        ChatHandler(p->GetSession()).PSendSysMessage("|cffff8000[Mythic+]|r You receive {} Mythic Upgrade Shard{}. Spend it at the Keystone Keeper to upgrade a weapon or armor piece.",
            count, count == 1 ? "" : "s");
    }
}

// ------------------------------------------------------------------------------------------------
// procs
// ------------------------------------------------------------------------------------------------
uint32 Mgr::ComputeBpValue(Player* player, Bonus const* b, uint32 itemLevel) const
{
    float stat = 0.f;
    float ap = player->GetTotalAttackPowerValue(BASE_ATTACK);
    float sp = 0.f;
    if (b->scaling == SCALE_SP || b->scaling == SCALE_BEST)
    {
        SpellSchoolMask mask = SPELL_SCHOOL_MASK_MAGIC;
        if (SpellInfo const* si = sSpellMgr->GetSpellInfo(b->spellId))
            mask = si->GetSchoolMask();
        sp = float(player->SpellBaseDamageBonusDone(mask));
    }
    switch (b->scaling)
    {
        case SCALE_AP:   stat = ap; break;
        case SCALE_SP:   stat = sp; break;
        case SCALE_BEST: stat = std::max(ap, sp); break;
        case SCALE_RAP:  stat = player->GetTotalAttackPowerValue(RANGED_ATTACK); break;
        default: break;
    }
    float flat = float(b->flatValue);
    if (b->ilvlScaling && itemLevel)
        flat *= std::clamp(float(itemLevel) / _procRefIlvl, 1.f, _procScaleMax);
    float v = flat + b->coefficient * stat;
    return v < 1.f ? 0 : uint32(v);
}

bool Mgr::CheckIcd(Player* player, Bonus const* b)
{
    if (!b->icdMs)
        return true;
    uint64 key = (uint64(player->GetGUID().GetCounter()) << 32) | b->id;
    uint32 now = uint32(GameTime::GetGameTimeMS().count());
    std::lock_guard<std::mutex> g(_icdLock);
    auto it = _icd.find(key);
    if (it != _icd.end() && int32(it->second - now) > 0)
        return false;
    _icd[key] = now + b->icdMs;
    return true;
}

std::vector<std::pair<Bonus const*, uint32>> Mgr::ActiveProcs(Player* player, uint8 type, bool weaponsOnly)
{
    std::vector<std::pair<Bonus const*, uint32>> out;
    {
        std::shared_lock<std::shared_mutex> g(_bonusLock);
        if (_itemBonuses.empty())
            return out;
    }
    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        if (weaponsOnly && slot != EQUIPMENT_SLOT_MAINHAND && slot != EQUIPMENT_SLOT_OFFHAND && slot != EQUIPMENT_SLOT_RANGED)
            continue;
        Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        if (!item || item->IsBroken())
            continue;
        for (ItemBonus const& ib : GetItemBonuses(item->GetGUID().GetCounter()))
            if (Bonus const* b = GetBonus(ib.bonusId))
                if (b->enabled && b->type == type)
                    out.emplace_back(b, item->GetTemplate()->ItemLevel);
    }
    return out;
}

static void CastProc(Player* player, Unit* target, Bonus const* b, uint32 value)
{
    ObjectGuid tg = target ? target->GetGUID() : player->GetGUID();
    uint32 spellId = b->spellId;
    uint8 eff = b->bpEffect;
    int32 bp = int32(value);
    // deferred by one tick so we never cast from inside the core's damage calculation
    player->m_Events.AddEventAtOffset([player, tg, spellId, eff, bp]()
    {
        if (!player->IsInWorld() || !player->IsAlive())
            return;
        Unit* t = tg == player->GetGUID() ? static_cast<Unit*>(player) : ObjectAccessor::GetUnit(*player, tg);
        if (!t || !t->IsAlive())
            return;
        if (bp > 0)
        {
            int32 v = bp;
            player->CastCustomSpell(t, spellId, eff == 0 ? &v : nullptr, eff == 1 ? &v : nullptr, eff == 2 ? &v : nullptr, true);
        }
        else
            player->CastSpell(t, spellId, true);
    }, 1ms);
}

void Mgr::HandleProcHitTaken(Player* victim, Unit* attacker, uint32 damage)
{
    if (!damage || !attacker || attacker == victim || !victim->IsAlive() || !victim->IsHostileTo(attacker))
        return;
    for (auto const& [b, ilvl] : ActiveProcs(victim, BONUS_PROC_ON_HIT_TAKEN, false))
    {
        if (!roll_chance_f(b->chance) || !CheckIcd(victim, b))
            continue;
        CastProc(victim, b->target ? attacker : nullptr, b, ComputeBpValue(victim, b, ilvl));
        if (_announceProcs && !IsBot(victim))
            ChatHandler(victim->GetSession()).PSendSysMessage("|cff1eff00{}|r!", b->name);
    }
}

void Mgr::HandleProcSpellCast(Player* caster, Unit* target, SpellInfo const* si)
{
    if (!si || !target || target == caster || IsProcSpell(si->Id) || si->IsPositive() || si->DmgClass != SPELL_DAMAGE_CLASS_MAGIC)
        return;
    if (!caster->IsValidAttackTarget(target))
        return;
    for (auto const& [b, ilvl] : ActiveProcs(caster, BONUS_PROC_ON_SPELL_CAST, false))
    {
        if (!roll_chance_f(b->chance) || !CheckIcd(caster, b))
            continue;
        CastProc(caster, b->target ? target : nullptr, b, ComputeBpValue(caster, b, ilvl));
        if (_announceProcs && !IsBot(caster))
            ChatHandler(caster->GetSession()).PSendSysMessage("|cff1eff00{}|r!", b->name);
    }
}

void Mgr::HandleProcMeleeHit(Player* attacker, Unit* victim, uint32 damage)
{
    if (!damage || !victim || victim == attacker)
        return;
    for (auto const& [b, ilvl] : ActiveProcs(attacker, BONUS_PROC_EXTRA_SWING, true))
    {
        if (!roll_chance_f(b->chance) || !CheckIcd(attacker, b))
            continue;
        attacker->AddExtraAttacks(1); // executed by Unit::Update on the next tick, exactly like Hand of Justice
        if (_announceProcs && !IsBot(attacker))
            ChatHandler(attacker->GetSession()).PSendSysMessage("|cff1eff00{}|r!", b->name);
    }
    for (auto const& [b, ilvl] : ActiveProcs(attacker, BONUS_PROC_ON_MELEE_HIT, true))
    {
        if (!roll_chance_f(b->chance) || !CheckIcd(attacker, b))
            continue;
        CastProc(attacker, b->target ? victim : nullptr, b, ComputeBpValue(attacker, b, ilvl));
    }
}

void Mgr::HandleProcSpecial(Player* attacker, Unit* victim, int32& damage, SpellInfo const* si)
{
    if (damage <= 0 || !si || !victim || victim == attacker || IsProcSpell(si->Id))
        return;
    if (si->DmgClass != SPELL_DAMAGE_CLASS_MELEE && si->DmgClass != SPELL_DAMAGE_CLASS_RANGED)
        return;
    for (auto const& [b, ilvl] : ActiveProcs(attacker, BONUS_PROC_DOUBLE_SPECIAL, true))
    {
        if (!roll_chance_f(b->chance) || !CheckIcd(attacker, b))
            continue;
        float extra = b->coefficient > 0.f ? b->coefficient : 1.f;
        damage = int32(float(damage) * (1.f + extra));
        if (_announceProcs && !IsBot(attacker))
            ChatHandler(attacker->GetSession()).PSendSysMessage("|cff1eff00{}|r!", b->name);
        break; // never stack two doublers on one hit
    }
}
