/*
 * mod-mythic-plus-classic : random item bonuses (stat enchants + custom procs scaled by AP / SP)
 */
#include "MythicPlus.h"

#include "Chat.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Item.h"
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

bool Mgr::AddBonusToItem(Player* owner, Item* item, Bonus const* bonus, bool announce)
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
    if (bonus->type == BONUS_STAT_ENCHANT)
    {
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
            nb.enchantSlot = slot;
            break;
        }
        if (nb.enchantSlot == 255)
            return false; // no free slot
        bool equipped = owner && item->IsEquipped() && item->GetOwnerGUID() == owner->GetGUID();
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(nb.enchantSlot), false);
        item->SetEnchantment(EnchantmentSlot(nb.enchantSlot), bonus->enchantId, 0, 0);
        if (equipped)
            owner->ApplyEnchantment(item, EnchantmentSlot(nb.enchantSlot), true);
        if (owner && item->IsInWorld())
            item->SetState(ITEM_CHANGED, owner);
    }

    {
        std::unique_lock<std::shared_mutex> g(_bonusLock);
        _itemBonuses[low].push_back(nb);
    }
    CharacterDatabase.Execute("REPLACE INTO `mythic_item_bonus` (`item_guid`, `bonus_id`, `enchant_slot`, `item_entry`, `created`) VALUES ({}, {}, {}, {}, UNIX_TIMESTAMP())",
        low, bonus->id, nb.enchantSlot, item->GetEntry());

    if (announce && owner && !IsBot(owner))
        ChatHandler(owner->GetSession()).PSendSysMessage("|cffff8000[Mythic+]|r {} rolled a bonus: {}", ItemName(item), DescribeBonus(bonus, owner));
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
        Bonus const* b = GetBonus(ib.bonusId);
        if (b && item->GetEnchantmentId(EnchantmentSlot(ib.enchantSlot)) != b->enchantId)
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
        if (AddBonusToItem(owner, item, pick, true))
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
