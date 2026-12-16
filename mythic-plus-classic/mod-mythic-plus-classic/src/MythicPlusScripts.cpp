/*
 * mod-mythic-plus-classic : script hooks, NPC, keystone item and chat commands
 */
#include "MythicPlus.h"

#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "Item.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "WorldSession.h"
#include <sstream>

using namespace MythicPlus;
using namespace Acore::ChatCommands;

std::vector<uint32> MythicPlusParseIdList(std::string const& text);
std::string MythicPlusFormatTime(uint32 ms);

namespace
{
    void Say(Player* p, std::string const& msg)
    {
        if (p && p->GetSession())
            ChatHandler(p->GetSession()).SendSysMessage("|cffff8000[Mythic+]|r " + msg);
    }

    void ShowAffixes(Player* p)
    {
        std::vector<uint32> ids = sMythicPlus->GetAffixesForLevel(99);
        Say(p, "This week's affixes (by key level):");
        for (uint32 id : ids)
            if (Affix const* a = sMythicPlus->GetAffix(id))
                Say(p, "  +" + std::to_string(a->minLevel) + " |cffffd100" + a->name + "|r: " + a->description);
    }

    void ShowBonuses(ChatHandler* handler, Player* p)
    {
        uint32 n = 0;
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        {
            Item* item = p->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
            if (!item)
                continue;
            for (ItemBonus const& ib : sMythicPlus->GetItemBonuses(item->GetGUID().GetCounter()))
                if (Bonus const* b = sMythicPlus->GetBonus(ib.bonusId))
                {
                    handler->PSendSysMessage("[slot {}] {} : #{} {}", slot, item->GetTemplate()->Name1, b->id, sMythicPlus->DescribeBonus(b, p));
                    ++n;
                }
        }
        if (!n)
            handler->SendSysMessage("No Mythic+ bonuses on your equipped items or backpack.");
    }

    bool TryStart(Player* player)
    {
        std::string err;
        if (!sMythicPlus->RequestStart(player, err))
        {
            Say(player, "|cffff2020" + err + "|r");
            return false;
        }
        return true;
    }
}

// ================================================================================================
class MythicPlus_WorldScript : public WorldScript
{
public:
    MythicPlus_WorldScript() : WorldScript("MythicPlus_WorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override { sMythicPlus->LoadConfig(); }

    void OnStartup() override
    {
        sMythicPlus->LoadData();
        sMythicPlus->LoadItemBonuses();
    }
};

// ================================================================================================
class MythicPlus_PlayerScript : public PlayerScript
{
public:
    MythicPlus_PlayerScript() : PlayerScript("MythicPlus_PlayerScript", {
        PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_ON_DELETE, PLAYERHOOK_ON_SPELL_CAST,
        PLAYERHOOK_ON_LOOT_ITEM, PLAYERHOOK_ON_CREATE_ITEM, PLAYERHOOK_ON_QUEST_REWARD_ITEM }) { }

    void OnPlayerLogin(Player* player) override
    {
        if (!sMythicPlus->Enabled() || Mgr::IsBot(player))
            return;
        Keystone k = sMythicPlus->GetKeystone(player);
        if (sMythicPlus->_announceLogin)
            Say(player, "Mythic+ is active. Your keystone: " + sMythicPlus->KeystoneText(k) + ". Type .mplus help");
        if (k.Valid())
            sMythicPlus->EnsureKeystoneToken(player);
    }

    void OnPlayerLogout(Player* player) override { sMythicPlus->ClearKeystoneCache(player->GetGUID()); }

    void OnPlayerDelete(ObjectGuid guid, uint32 /*accountId*/) override
    {
        Keystone none;
        sMythicPlus->SetKeystone(guid, none);
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        if (!spell || spell->IsTriggered())
            return;
        sMythicPlus->HandleProcSpellCast(player, spell->m_targets.GetUnitTarget(), spell->GetSpellInfo());
    }

    void OnPlayerLootItem(Player* player, Item* item, uint32 /*count*/, ObjectGuid /*lootguid*/) override { sMythicPlus->OnItemObtained(player, item); }
    void OnPlayerCreateItem(Player* player, Item* item, uint32 /*count*/) override { sMythicPlus->OnItemObtained(player, item); }
    void OnPlayerQuestRewardItem(Player* player, Item* item, uint32 /*count*/) override { sMythicPlus->OnItemObtained(player, item); }
};

// ================================================================================================
class MythicPlus_UnitScript : public UnitScript
{
public:
    MythicPlus_UnitScript() : UnitScript("MythicPlus_UnitScript", true, {
        UNITHOOK_ON_DAMAGE, UNITHOOK_MODIFY_MELEE_DAMAGE, UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN,
        UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK, UNITHOOK_ON_UNIT_DEATH }) { }

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        if (victim && victim->GetTypeId() == TYPEID_PLAYER && attacker)
            sMythicPlus->HandleProcHitTaken(victim->ToPlayer(), attacker, damage);
    }

    void ModifyMeleeDamage(Unit* target, Unit* attacker, uint32& damage) override
    {
        sMythicPlus->ModifyDamageDealt(target, attacker, damage);
        if (attacker && attacker->GetTypeId() == TYPEID_PLAYER)
            sMythicPlus->HandleProcMeleeHit(attacker->ToPlayer(), target, damage);
    }

    void ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override
    {
        if (damage > 0)
        {
            uint32 d = uint32(damage);
            sMythicPlus->ModifyDamageDealt(target, attacker, d);
            damage = int32(std::min<uint32>(d, uint32(INT32_MAX)));
        }
        if (attacker && attacker->GetTypeId() == TYPEID_PLAYER)
            sMythicPlus->HandleProcSpecial(attacker->ToPlayer(), target, damage, spellInfo);
    }

    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* /*spellInfo*/) override
    {
        sMythicPlus->ModifyDamageDealt(target, attacker, damage);
    }

    void OnUnitDeath(Unit* unit, Unit* killer) override { sMythicPlus->OnUnitDied(unit, killer); }
};

// ================================================================================================
class MythicPlus_AllMapScript : public AllMapScript
{
public:
    MythicPlus_AllMapScript() : AllMapScript("MythicPlus_AllMapScript", { ALLMAPHOOK_ON_MAP_UPDATE, ALLMAPHOOK_ON_DESTROY_MAP }) { }

    void OnMapUpdate(Map* map, uint32 diff) override { sMythicPlus->UpdateMap(map, diff); }
    void OnDestroyMap(Map* map) override { sMythicPlus->OnMapDestroyed(map); }
};

class MythicPlus_AllCreatureScript : public AllCreatureScript
{
public:
    MythicPlus_AllCreatureScript() : AllCreatureScript("MythicPlus_AllCreatureScript") { }

    void OnCreatureAddWorld(Creature* creature) override { sMythicPlus->OnCreatureAdded(creature); }
};

// ================================================================================================
// NPC 900010 "Keystone Keeper"
// ================================================================================================
enum KeeperActions
{
    ACTION_SHOW_KEY = 1,
    ACTION_GET_KEY,
    ACTION_START,
    ACTION_AFFIXES,
    ACTION_REROLL,
    ACTION_BONUSES,
    ACTION_TOKEN,
};

class npc_mythic_keystone_keeper : public CreatureScript
{
public:
    npc_mythic_keystone_keeper() : CreatureScript("npc_mythic_keystone_keeper") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ClearGossipMenuFor(player);
        Keystone k = sMythicPlus->GetKeystone(player);
        if (!k.Valid())
            AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "I need a Mythic Keystone.", GOSSIP_SENDER_MAIN, ACTION_GET_KEY);
        else
        {
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "What does my keystone say?", GOSSIP_SENDER_MAIN, ACTION_SHOW_KEY);
            Dungeon const* d = sMythicPlus->GetDungeon(k.dungeonId);
            if (d && player->GetMapId() == d->mapId && player->GetMap()->IsDungeon())
                AddGossipItemFor(player, GOSSIP_ICON_BATTLE, "Activate my keystone here (" + d->name + " +" + std::to_string(k.level) + ").", GOSSIP_SENDER_MAIN, ACTION_START);
            if (sMythicPlus->_allowReroll && k.level > 2)
                AddGossipItemFor(player, GOSSIP_ICON_TALK, "Send my keystone to a different dungeon.", GOSSIP_SENDER_MAIN, ACTION_REROLL,
                    "Your keystone will point to a random other dungeon and drop one level. Continue?", 0, false);
            if (!player->HasItemCount(ITEM_KEYSTONE, 1, true))
                AddGossipItemFor(player, GOSSIP_ICON_VENDOR, "I lost my keystone token.", GOSSIP_SENDER_MAIN, ACTION_TOKEN);
        }
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Which affixes are active this week?", GOSSIP_SENDER_MAIN, ACTION_AFFIXES);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Show the Mythic+ bonuses on my gear.", GOSSIP_SENDER_MAIN, ACTION_BONUSES);
        SendGossipMenuFor(player, NPC_TEXT_KEEPER, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);
        Keystone k = sMythicPlus->GetKeystone(player);
        switch (action)
        {
            case ACTION_GET_KEY:
                if (!k.Valid())
                {
                    k = sMythicPlus->CreateNewKeystone(sMythicPlus->_startLevel);
                    sMythicPlus->SetKeystone(player, k);
                }
                Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k));
                break;
            case ACTION_SHOW_KEY:
                Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k) + ". Affixes at this level: " +
                    sMythicPlus->AffixNames(sMythicPlus->GetAffixesForLevel(k.level)));
                break;
            case ACTION_START:
                TryStart(player);
                break;
            case ACTION_REROLL:
                if (k.Valid() && k.level > 2)
                {
                    Keystone nk = sMythicPlus->CreateNewKeystone(uint8(k.level - 1), k.dungeonId);
                    sMythicPlus->SetKeystone(player, nk);
                    Say(player, "Your keystone now points to " + sMythicPlus->KeystoneText(nk));
                }
                break;
            case ACTION_AFFIXES:
                ShowAffixes(player);
                break;
            case ACTION_BONUSES:
            {
                ChatHandler h(player->GetSession());
                ShowBonuses(&h, player);
                break;
            }
            case ACTION_TOKEN:
                sMythicPlus->EnsureKeystoneToken(player);
                break;
            default:
                break;
        }
        (void)creature;
        return true;
    }
};

// ================================================================================================
// Item 99000 "Mythic Keystone" - right-click: show the key, or activate it when inside its dungeon
// ================================================================================================
class item_mythic_keystone : public ItemScript
{
public:
    item_mythic_keystone() : ItemScript("item_mythic_keystone") { }

    bool OnUse(Player* player, Item* /*item*/, SpellCastTargets const& /*targets*/) override
    {
        Keystone k = sMythicPlus->GetKeystone(player);
        if (!k.Valid())
        {
            Say(player, "This keystone is dormant. Talk to the Keystone Keeper.");
            return true;
        }
        Dungeon const* d = sMythicPlus->GetDungeon(k.dungeonId);
        if (d && player->GetMapId() == d->mapId && player->GetMap()->IsDungeon())
        {
            TryStart(player);
            return true;
        }
        Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k) + ". Affixes: " + sMythicPlus->AffixNames(sMythicPlus->GetAffixesForLevel(k.level)) +
            ". Use it inside the dungeon to start.");
        return true; // true = handled, the dummy spell is never cast
    }
};

// ================================================================================================
// .mplus commands
// ================================================================================================
class MythicPlus_CommandScript : public CommandScript
{
public:
    MythicPlus_CommandScript() : CommandScript("MythicPlus_CommandScript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable mplusTable =
        {
            { "help",       HandleHelp,       SEC_PLAYER,     Console::No },
            { "key",        HandleKey,        SEC_PLAYER,     Console::No },
            { "start",      HandleStart,      SEC_PLAYER,     Console::No },
            { "status",     HandleStatus,     SEC_PLAYER,     Console::No },
            { "abandon",    HandleAbandon,    SEC_PLAYER,     Console::No },
            { "affixes",    HandleAffixes,    SEC_PLAYER,     Console::No },
            { "bonus",      HandleBonus,      SEC_PLAYER,     Console::No },
            { "dungeons",   HandleDungeons,   SEC_PLAYER,     Console::No },
            { "givekey",    HandleGiveKey,    SEC_GAMEMASTER, Console::No },
            { "complete",   HandleComplete,   SEC_GAMEMASTER, Console::No },
            { "setaffixes", HandleSetAffixes, SEC_GAMEMASTER, Console::Yes },
            { "testkit",    HandleTestKit,    SEC_GAMEMASTER, Console::No },
            { "addbonus",   HandleAddBonus,   SEC_GAMEMASTER, Console::No },
            { "clearbonus", HandleClearBonus, SEC_GAMEMASTER, Console::No },
            { "rollbonus",  HandleRollBonus,  SEC_GAMEMASTER, Console::No },
            { "tieritem",   HandleTierItem,   SEC_GAMEMASTER, Console::No },
            { "reload",     HandleReload,     SEC_ADMINISTRATOR, Console::Yes },
        };
        static ChatCommandTable commandTable =
        {
            { "mplus", mplusTable },
        };
        return commandTable;
    }

    static bool HandleHelp(ChatHandler* handler)
    {
        handler->SendSysMessage("Mythic+ commands: .mplus key | start | status | abandon | affixes | bonus | dungeons");
        handler->SendSysMessage("GM: .mplus givekey <dungeonId> <level> | complete | setaffixes <1,3,8|off> | testkit | addbonus <bonusId> [slot] | clearbonus [slot] | rollbonus <keyLevel> [slot] | tieritem <baseEntry> <tier> | reload");
        handler->SendSysMessage("Equipment slots: 0 head, 2 shoulders, 4 chest, 9 hands, 15 main hand, 16 off hand, 17 ranged (default 15).");
        return true;
    }

    static bool HandleKey(ChatHandler* handler)
    {
        Player* p = handler->GetSession()->GetPlayer();
        Keystone k = sMythicPlus->GetKeystone(p);
        handler->PSendSysMessage("Your keystone: {}. Affixes at that level: {}", sMythicPlus->KeystoneText(k), sMythicPlus->AffixNames(sMythicPlus->GetAffixesForLevel(k.level)));
        if (k.Valid())
            sMythicPlus->EnsureKeystoneToken(p);
        return true;
    }

    static bool HandleStart(ChatHandler* handler)
    {
        TryStart(handler->GetSession()->GetPlayer());
        return true;
    }

    static bool HandleStatus(ChatHandler* handler)
    {
        Player* p = handler->GetSession()->GetPlayer();
        std::lock_guard<std::recursive_mutex> g(sMythicPlus->Lock());
        Run* run = sMythicPlus->GetRunForUnit(p);
        if (!run)
        {
            handler->SendSysMessage("No keystone is active in this instance.");
            return true;
        }
        uint32 total = run->TotalElapsedMs();
        handler->PSendSysMessage("{} +{} ({}) - {}: {} / {} (deaths {}, penalty {} s), bosses {}, affixes: {}",
            run->dungeon->name, run->level, run->ownerName, run->status == RUN_COUNTDOWN ? "starting" : "running",
            MythicPlusFormatTime(total), MythicPlusFormatTime(run->timeLimitMs), run->deaths, run->penaltyMs / 1000, run->bossesKilled,
            sMythicPlus->AffixNames(run->affixes));
        return true;
    }

    static bool HandleAbandon(ChatHandler* handler)
    {
        std::string err;
        if (!sMythicPlus->RequestAbandon(handler->GetSession()->GetPlayer(), err))
            handler->SendSysMessage(err);
        else
            handler->SendSysMessage("Abandoning the keystone...");
        return true;
    }

    static bool HandleAffixes(ChatHandler* handler)
    {
        ShowAffixes(handler->GetSession()->GetPlayer());
        return true;
    }

    static bool HandleBonus(ChatHandler* handler)
    {
        ShowBonuses(handler, handler->GetSession()->GetPlayer());
        return true;
    }

    static bool HandleDungeons(ChatHandler* handler)
    {
        for (uint32 id = 1; id < 100; ++id)
            if (Dungeon const* d = sMythicPlus->GetDungeon(id))
                handler->PSendSysMessage("{}: {} (map {}, end boss {}, timer {}, {} pool items){}", d->id, d->name, d->mapId, d->endBossEntry,
                    MythicPlusFormatTime(d->timerSec * 1000), d->lootPool.size(), d->enabled ? "" : " [disabled]");
        return true;
    }

    static bool HandleGiveKey(ChatHandler* handler, uint32 dungeonId, uint32 level)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!target)
            return false;
        Dungeon const* d = sMythicPlus->GetDungeon(dungeonId);
        if (!d || level < 2 || level > sMythicPlus->_maxLevel)
        {
            handler->SendSysMessage("Unknown dungeon id (see .mplus dungeons) or level outside 2..MaxLevel.");
            return true;
        }
        Keystone k;
        k.dungeonId = dungeonId;
        k.level = uint8(level);
        sMythicPlus->SetKeystone(target, k);
        handler->PSendSysMessage("{} now holds {}", target->GetName(), sMythicPlus->KeystoneText(k));
        return true;
    }

    static bool HandleComplete(ChatHandler* handler)
    {
        if (!sMythicPlus->ForceComplete(handler->GetSession()->GetPlayer()))
            handler->SendSysMessage("No running keystone in this instance.");
        return true;
    }

    static bool HandleSetAffixes(ChatHandler* handler, Tail list)
    {
        std::string s(list);
        if (s.empty() || s == "off")
        {
            sMythicPlus->SetForcedAffixes({});
            handler->SendSysMessage("Affix override removed - weekly rotation is used (affects keys started from now on).");
            return true;
        }
        std::vector<uint32> ids = MythicPlusParseIdList(s);
        sMythicPlus->SetForcedAffixes(ids);
        handler->PSendSysMessage("Affix override: {} (affects keys started from now on, until restart)", sMythicPlus->AffixNames(ids));
        return true;
    }

    static bool HandleTestKit(ChatHandler* handler)
    {
        sMythicPlus->GiveTestKit(handler->getSelectedPlayerOrSelf());
        return true;
    }

    static Item* SlotItem(ChatHandler* handler, Optional<uint8> slot)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        uint8 s = slot.value_or(EQUIPMENT_SLOT_MAINHAND);
        Item* item = target ? target->GetItemByPos(INVENTORY_SLOT_BAG_0, s) : nullptr;
        if (!item)
            handler->PSendSysMessage("Nothing equipped in slot {} (0 head, 2 shoulders, 4 chest, 15 main hand, 16 off hand, 17 ranged; 23-38 = backpack).", s);
        return item;
    }

    static bool HandleAddBonus(ChatHandler* handler, uint32 bonusId, Optional<uint8> slot)
    {
        Bonus const* b = sMythicPlus->GetBonus(bonusId);
        if (!b)
        {
            handler->SendSysMessage("Unknown bonus id (see world.mythic_plus_bonus_pool).");
            return true;
        }
        Item* item = SlotItem(handler, slot);
        if (!item)
            return true;
        Player* target = handler->getSelectedPlayerOrSelf();
        if (sMythicPlus->AddBonusToItem(target, item, b, false))
            handler->PSendSysMessage("Added to {}: {}", item->GetTemplate()->Name1, sMythicPlus->DescribeBonus(b, target));
        else
            handler->SendSysMessage("Could not add: already present, or no free enchant slot for a stat bonus.");
        return true;
    }

    static bool HandleClearBonus(ChatHandler* handler, Optional<uint8> slot)
    {
        Item* item = SlotItem(handler, slot);
        if (!item)
            return true;
        sMythicPlus->ClearItemBonuses(handler->getSelectedPlayerOrSelf(), item);
        handler->PSendSysMessage("Cleared Mythic+ bonuses from {}.", item->GetTemplate()->Name1);
        return true;
    }

    static bool HandleRollBonus(ChatHandler* handler, uint32 keyLevel, Optional<uint8> slot)
    {
        Item* item = SlotItem(handler, slot);
        if (!item)
            return true;
        uint32 n = sMythicPlus->RollBonuses(handler->getSelectedPlayerOrSelf(), item, uint8(std::min<uint32>(keyLevel, 99)), Mgr::ROLL_MYTHIC);
        handler->PSendSysMessage("Rolled {} new bonus(es) on {}.", n, item->GetTemplate()->Name1);
        return true;
    }

    static bool HandleTierItem(ChatHandler* handler, uint32 baseEntry, uint8 tier)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!target)
            return false;
        LootTier const* lt = nullptr;
        for (uint8 lvl = 2; lvl < 100; ++lvl)
            if (LootTier const* t = sMythicPlus->GetTierForLevel(lvl); t && t->tier == tier)
            {
                lt = t;
                break;
            }
        uint8 keyLevel = lt ? lt->minKey : 2;
        if (!sMythicPlus->GiveTierItem(target, baseEntry, tier, keyLevel, true))
            handler->PSendSysMessage("Item {} does not exist. Import sql/world/42_mythic_plus_tier_items.sql (and add the base item to mythic_plus_loot_pool) and restart.", Mgr::TierEntry(baseEntry, tier));
        return true;
    }

    static bool HandleReload(ChatHandler* handler)
    {
        sMythicPlus->LoadData();
        handler->SendSysMessage("Mythic+ tables reloaded (dungeons, affixes, rotation, tiers, loot pool, bonus pool). New item_template rows still need a restart.");
        return true;
    }
};

void AddMythicPlusScripts()
{
    new MythicPlus_WorldScript();
    new MythicPlus_PlayerScript();
    new MythicPlus_UnitScript();
    new MythicPlus_AllMapScript();
    new MythicPlus_AllCreatureScript();
    new npc_mythic_keystone_keeper();
    new item_mythic_keystone();
    new MythicPlus_CommandScript();
}
