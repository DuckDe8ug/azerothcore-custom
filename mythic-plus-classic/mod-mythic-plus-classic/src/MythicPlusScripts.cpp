/*
 * mod-mythic-plus-classic : script hooks, NPC, keystone item and chat commands
 */
#include "MythicPlus.h"

#include "Chat.h"
#include "CommandScript.h"
#include "GlobalScript.h"
#include "Creature.h"
#include "Bag.h"
#include "Item.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "WorldSession.h"
#include <cmath>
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
                    handler->PSendSysMessage("[slot {}] {} : #{} {}", slot, item->GetTemplate()->Name1, b->id, sMythicPlus->DescribeItemBonus(ib, p));
                    ++n;
                }
        }
        if (!n)
            handler->SendSysMessage("No Mythic+ bonuses on your equipped items or backpack.");
    }

    // weapons and armor the Keystone Keeper can upgrade: equipped first, then backpack, then bags
    std::vector<Item*> KeeperEligibleItems(Player* p)
    {
        std::vector<Item*> out;
        auto consider = [&](Item* it) { if (it && sMythicPlus->IsKeeperEligible(p, it)) out.push_back(it); };
        for (uint8 s = EQUIPMENT_SLOT_START; s < EQUIPMENT_SLOT_END; ++s)
            consider(p->GetItemByPos(INVENTORY_SLOT_BAG_0, s));
        for (uint8 s = INVENTORY_SLOT_ITEM_START; s < INVENTORY_SLOT_ITEM_END; ++s)
            consider(p->GetItemByPos(INVENTORY_SLOT_BAG_0, s));
        for (uint8 b = INVENTORY_SLOT_BAG_START; b < INVENTORY_SLOT_BAG_END; ++b)
            if (Bag* bag = p->GetBagByPos(b))
                for (uint32 s = 0; s < bag->GetBagSize(); ++s)
                    consider(bag->GetItemByPos(uint8(s)));
        return out;
    }

    void ShowUpgradeHelp(Player* player)
    {
        uint8 src = sMythicPlus->PlayerUpgradeLevelSource(player);
        uint8 tier = sMythicPlus->UpgradeTierForLevel(src);
        std::ostringstream row;
        for (uint8 l = 1; l <= UPGRADE_LEVELS; ++l)
            row << (l > 1 ? "  " : "") << uint32(l) << ":" << (std::round(sMythicPlus->UpgradeChance(l, tier) * 10.f) / 10.f) << "%";
        Say(player, "A shard gives the item one random stat upgrade (level 1-10). Each finished Mythic+ dungeon or raid gives one shard to every player inside.");
        Say(player, "The level is rolled from your tier: your keystone level, or your best timed raid level if that gives a higher tier. You: level " +
            std::to_string(src) + " = tier " + std::to_string(tier) + ".");
        Say(player, "Chances: " + row.str());
        Say(player, "One upgrade per item. A new shard only replaces it if the new upgrade level is higher; the shard is used either way. Upgraded items can no longer be refunded to a vendor.");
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

// completion for rows with end_boss_entry = 0 (scripted endings) - the core's "last encounter of the dungeon" event
class MythicPlus_GlobalScript : public GlobalScript
{
public:
    MythicPlus_GlobalScript() : GlobalScript("MythicPlus_GlobalScript", { GLOBALHOOK_ON_AFTER_UPDATE_ENCOUNTER_STATE }) { }

    void OnAfterUpdateEncounterState(Map* map, EncounterCreditType /*type*/, uint32 /*creditEntry*/, Unit* /*source*/, Difficulty /*difficulty*/,
        std::list<DungeonEncounter const*> const* /*encounters*/, uint32 dungeonCompleted, bool /*updated*/) override
    {
        sMythicPlus->OnEncounterDone(map, dungeonCompleted);
    }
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
    ACTION_RAID_MENU,
    ACTION_RAID_START,
    ACTION_UPGRADE_MENU,
    ACTION_UPGRADE_HELP,
    ACTION_GET_KEY_BRACKET = 100,  // + bracket (19 / 29 / 39 / 49 / 60 / 70 / 80)
    ACTION_MOVE_BRACKET    = 200,  // + bracket
    ACTION_RAID_LEVEL      = 1000, // + level
};

// gossip senders for the upgrade menu (the normal menu uses GOSSIP_SENDER_MAIN = 1)
enum KeeperSenders
{
    SENDER_UPGRADE_PAGE = 50, // action = page number
    SENDER_UPGRADE_ITEM = 51, // action = item guid (low part)
};
constexpr uint32 UPGRADE_ITEMS_PER_PAGE = 15;

class npc_mythic_keystone_keeper : public CreatureScript
{
public:
    npc_mythic_keystone_keeper() : CreatureScript("npc_mythic_keystone_keeper") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ClearGossipMenuFor(player);
        Keystone k = sMythicPlus->GetKeystone(player);
        std::vector<uint8> brackets = sMythicPlus->AvailableBrackets(player);
        if (!k.Valid())
        {
            if (brackets.size() <= 1)
                AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, "I need a Mythic Keystone.", GOSSIP_SENDER_MAIN, ACTION_GET_KEY);
            else
                for (auto it = brackets.rbegin(); it != brackets.rend(); ++it)
                    AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, std::string("I need a Mythic Keystone for ") + Mgr::BracketName(*it) + " dungeons.",
                        GOSSIP_SENDER_MAIN, ACTION_GET_KEY_BRACKET + *it);
        }
        else
        {
            Dungeon const* kd = sMythicPlus->GetDungeon(k.dungeonId);
            for (uint8 b : brackets)
                if (!kd || b != kd->bracket)
                    AddGossipItemFor(player, GOSSIP_ICON_TALK, std::string("Point my keystone at ") + Mgr::BracketName(b) + " dungeons (same level).",
                        GOSSIP_SENDER_MAIN, ACTION_MOVE_BRACKET + b);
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
        if (sMythicPlus->_raidEnabled)
        {
            Mgr::RaidLevel rl = sMythicPlus->GetRaidLevel(player);
            if (sMythicPlus->FindRaidForMap(player->GetMap()))
                AddGossipItemFor(player, GOSSIP_ICON_BATTLE, "Start Mythic+ in this raid at raid level " + std::to_string(rl.level) + ".", GOSSIP_SENDER_MAIN, ACTION_RAID_START);
            AddGossipItemFor(player, GOSSIP_ICON_TRAINER, "Mythic+ raids: change my raid level (now " + std::to_string(rl.level) + ", best " + std::to_string(rl.best) + ").",
                GOSSIP_SENDER_MAIN, ACTION_RAID_MENU);
        }
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Which affixes are active this week?", GOSSIP_SENDER_MAIN, ACTION_AFFIXES);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Show the Mythic+ bonuses on my gear.", GOSSIP_SENDER_MAIN, ACTION_BONUSES);
        if (sMythicPlus->_bonusEnabled && sMythicPlus->_upgradeKeeperEnabled)
            AddGossipItemFor(player, GOSSIP_ICON_MONEY_BAG, "Upgrade a weapon or armor piece with a Mythic Upgrade Shard (you have " +
                std::to_string(player->GetItemCount(ITEM_UPGRADE_SHARD, false)) + ").", GOSSIP_SENDER_MAIN, ACTION_UPGRADE_MENU);
        SendGossipMenuFor(player, NPC_TEXT_KEEPER, creature->GetGUID());
        return true;
    }

    void ShowUpgradePage(Player* player, Creature* creature, uint32 page)
    {
        ClearGossipMenuFor(player);
        std::vector<Item*> items = KeeperEligibleItems(player);
        uint32 pages = std::max<uint32>(1, (uint32(items.size()) + UPGRADE_ITEMS_PER_PAGE - 1) / UPGRADE_ITEMS_PER_PAGE);
        page = std::min(page, pages - 1);
        uint32 shards = player->GetItemCount(ITEM_UPGRADE_SHARD, false);
        if (items.empty())
            Say(player, "None of your equipped or carried weapons and armor can take a Keeper upgrade (items that rolled a Mythic+ bonus on drop cannot).");
        for (uint32 i = page * UPGRADE_ITEMS_PER_PAGE; i < items.size() && i < (page + 1) * UPGRADE_ITEMS_PER_PAGE; ++i)
        {
            Item* it = items[i];
            std::string label = std::string(it->IsEquipped() ? "[Equipped] " : "") + it->GetTemplate()->Name1;
            ItemBonus kb;
            if (sMythicPlus->GetKeeperBonus(it, kb))
                label += " - now upgrade level " + std::to_string(kb.upgradeLevel);
            std::string popup = "Spend 1 Mythic Upgrade Shard on " + it->GetTemplate()->Name1 + "? " +
                (kb.bonusId ? "The new roll only replaces the current upgrade if its upgrade level is higher; the shard is used either way."
                            : "It gets one random stat upgrade and can no longer be refunded to a vendor.");
            AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, label, SENDER_UPGRADE_ITEM, it->GetGUID().GetCounter(), popup, 0, false);
        }
        if (page + 1 < pages)
            AddGossipItemFor(player, GOSSIP_ICON_TALK, "Next page (" + std::to_string(page + 2) + "/" + std::to_string(pages) + ")", SENDER_UPGRADE_PAGE, page + 1);
        if (page > 0)
            AddGossipItemFor(player, GOSSIP_ICON_TALK, "Previous page", SENDER_UPGRADE_PAGE, page - 1);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "How do upgrades work? (you have " + std::to_string(shards) + " shard" + (shards == 1 ? "" : "s") + ")",
            GOSSIP_SENDER_MAIN, ACTION_UPGRADE_HELP);
        SendGossipMenuFor(player, NPC_TEXT_KEEPER, creature->GetGUID());
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        if (sender == SENDER_UPGRADE_PAGE || (sender == GOSSIP_SENDER_MAIN && action == ACTION_UPGRADE_MENU))
        {
            ShowUpgradePage(player, creature, sender == SENDER_UPGRADE_PAGE ? action : 0);
            return true;
        }
        if (sender == SENDER_UPGRADE_ITEM)
        {
            CloseGossipMenuFor(player);
            Item* item = player->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(action));
            std::string msg;
            if (!item)
                msg = "That item is no longer in your bags.";
            else
                sMythicPlus->KeeperUpgrade(player, item, msg);
            Say(player, msg);
            return true;
        }
        if (sender == GOSSIP_SENDER_MAIN && action == ACTION_UPGRADE_HELP)
        {
            CloseGossipMenuFor(player);
            ShowUpgradeHelp(player);
            return true;
        }
        if (action == ACTION_RAID_MENU)
        {
            ClearGossipMenuFor(player);
            uint8 maxLvl = sMythicPlus->MaxSelectableRaidLevel(player);
            uint8 from = uint8(std::max<int32>(2, int32(maxLvl) - 11));
            for (uint8 l = maxLvl; l >= from && l >= 2; --l)
                AddGossipItemFor(player, GOSSIP_ICON_TRAINER, "Raid level " + std::to_string(l) + (l == maxLvl ? " (highest you can choose)" : ""), GOSSIP_SENDER_MAIN, ACTION_RAID_LEVEL + l);
            SendGossipMenuFor(player, NPC_TEXT_KEEPER, creature->GetGUID());
            return true;
        }
        CloseGossipMenuFor(player);
        Keystone k = sMythicPlus->GetKeystone(player);
        if (action > ACTION_RAID_LEVEL && action <= ACTION_RAID_LEVEL + 99)
        {
            Mgr::RaidLevel rl = sMythicPlus->GetRaidLevel(player);
            rl.level = uint8(std::min<uint32>(action - ACTION_RAID_LEVEL, sMythicPlus->MaxSelectableRaidLevel(player)));
            sMythicPlus->SetRaidLevel(player->GetGUID(), rl);
            Say(player, "Your Mythic+ raid level is now " + std::to_string(rl.level) + ". It applies to raids you start as raid leader.");
            return true;
        }
        if (action > ACTION_GET_KEY_BRACKET && action < ACTION_GET_KEY_BRACKET + 100)
        {
            if (!k.Valid())
            {
                k = sMythicPlus->CreateNewKeystone(player, sMythicPlus->_startLevel, 0, uint8(action - ACTION_GET_KEY_BRACKET));
                sMythicPlus->SetKeystone(player, k);
            }
            Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k));
            return true;
        }
        if (action > ACTION_MOVE_BRACKET && action < ACTION_MOVE_BRACKET + 100)
        {
            if (k.Valid())
            {
                Keystone nk = sMythicPlus->CreateNewKeystone(player, k.level, 0, uint8(action - ACTION_MOVE_BRACKET));
                if (nk.Valid())
                {
                    sMythicPlus->SetKeystone(player, nk);
                    k = nk;
                }
            }
            Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k));
            return true;
        }
        switch (action)
        {
            case ACTION_GET_KEY:
                if (!k.Valid())
                {
                    k = sMythicPlus->CreateNewKeystone(player, sMythicPlus->_startLevel);
                    sMythicPlus->SetKeystone(player, k);
                }
                Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k));
                break;
            case ACTION_SHOW_KEY:
                Say(player, "Your keystone: " + sMythicPlus->KeystoneText(k) + ". Affixes at this level: " +
                    sMythicPlus->AffixNames(sMythicPlus->GetAffixesForLevel(k.level)));
                break;
            case ACTION_START:
            case ACTION_RAID_START:
                TryStart(player);
                break;
            case ACTION_REROLL:
                if (k.Valid() && k.level > 2)
                {
                    Dungeon const* kd = sMythicPlus->GetDungeon(k.dungeonId);
                    Keystone nk = sMythicPlus->CreateNewKeystone(player, uint8(k.level - 1), k.dungeonId, kd ? kd->bracket : 0);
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
        if (sMythicPlus->FindRaidForMap(player->GetMap()))
        {
            TryStart(player); // Mythic+ raid at the player's raid level
            return true;
        }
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
        static ChatCommandTable raidTable =
        {
            { "level",  HandleRaidLevel,  SEC_PLAYER,     Console::No },
            { "start",  HandleStart,      SEC_PLAYER,     Console::No },
            { "info",   HandleRaidInfo,   SEC_PLAYER,     Console::No },
            { "setbest", HandleRaidSetBest, SEC_GAMEMASTER, Console::No },
        };
        static ChatCommandTable mplusTable =
        {
            { "raid",       raidTable },
            { "bracket",    HandleBracket,    SEC_PLAYER,     Console::No },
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
            { "upgrade",    HandleUpgradeInfo, SEC_PLAYER,    Console::No },
            { "giveshard",  HandleGiveShard,  SEC_GAMEMASTER, Console::No },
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
        handler->SendSysMessage("Mythic+ commands: .mplus key | start | status | abandon | affixes | bonus | upgrade | dungeons [19|29|39|49|60|70|80|raid] | bracket <19|29|39|49|60|70|80>");
        handler->SendSysMessage("Raids: .mplus raid info | raid level <n> | raid start (raid leader, fresh raid instance; .mplus start works too)");
        handler->SendSysMessage("GM: .mplus raid setbest <best> (selected player) | givekey <dungeonId> <level> | complete | setaffixes <1,3,8|off> | testkit | addbonus <bonusId> [slot] [upgradeLevel] | clearbonus [slot] | rollbonus <keyLevel> [slot] | tieritem <baseEntry> <tier> | giveshard [count] | reload");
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

    static bool HandleDungeons(ChatHandler* handler, Optional<std::string> filter)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string f = filter ? *filter : "";
        uint32 shown = 0;
        for (Dungeon const* d : sMythicPlus->AllDungeons())
        {
            if (f == "raid" && !d->IsRaid())
                continue;
            if (!f.empty() && f != "raid" && (d->IsRaid() || std::to_string(d->bracket) != f))
                continue;
            if (f.empty() && d->IsRaid())
                continue;
            handler->PSendSysMessage("{}: {} [{} {}] map {}, {}, {} pool items, level {}+, IP state {}{}{}", d->id, d->name, Mgr::BracketName(d->bracket),
                d->IsRaid() ? "raid" : "dungeon", d->mapId, d->timerSec ? "timer " + MythicPlusFormatTime(d->timerSec * 1000) : std::string("no timer"),
                d->lootPool.size(), d->minLevel, d->reqIpState, d->enabled ? "" : " [disabled]",
                p && !sMythicPlus->CanUseDungeon(p, d) ? " [locked for you]" : "");
            ++shown;
        }
        if (f.empty())
            handler->SendSysMessage("(raids: .mplus dungeons raid, one bracket: .mplus dungeons 19|29|39|49|60|70|80)");
        if (!shown)
            handler->SendSysMessage("Nothing matches.");
        return true;
    }

    static bool HandleBracket(ChatHandler* handler, uint8 bracket)
    {
        Player* p = handler->GetSession()->GetPlayer();
        Keystone k = sMythicPlus->GetKeystone(p);
        std::vector<uint8> av = sMythicPlus->AvailableBrackets(p);
        if (std::find(av.begin(), av.end(), bracket) == av.end())
        {
            handler->SendSysMessage("That bracket is not unlocked for you (19/29/39/49 Classic leveling 10-19/20-29/30-39/40-49, 60 Classic, 70 Outland, 80 Northrend).");
            return true;
        }
        Keystone nk = sMythicPlus->CreateNewKeystone(p, k.Valid() ? k.level : sMythicPlus->_startLevel, 0, bracket);
        if (nk.Valid())
            sMythicPlus->SetKeystone(p, nk);
        handler->PSendSysMessage("Your keystone: {}", sMythicPlus->KeystoneText(nk));
        if (nk.Valid())
            sMythicPlus->EnsureKeystoneToken(p);
        return true;
    }

    static bool HandleRaidLevel(ChatHandler* handler, uint8 level)
    {
        Player* p = handler->GetSession()->GetPlayer();
        Mgr::RaidLevel rl = sMythicPlus->GetRaidLevel(p);
        uint8 maxLvl = handler->GetSession()->GetSecurity() >= SEC_GAMEMASTER ? sMythicPlus->_raidMaxLevel : sMythicPlus->MaxSelectableRaidLevel(p);
        rl.level = std::clamp<uint8>(level, 2, maxLvl);
        sMythicPlus->SetRaidLevel(p->GetGUID(), rl);
        handler->PSendSysMessage("Mythic+ raid level set to {} (highest you can pick: {}).", rl.level, maxLvl);
        return true;
    }

    static bool HandleRaidInfo(ChatHandler* handler)
    {
        Player* p = handler->GetSession()->GetPlayer();
        Mgr::RaidLevel rl = sMythicPlus->GetRaidLevel(p);
        handler->PSendSysMessage("Mythic+ raids: your raid level {}, best timed {}, you may pick up to {}. Affixes allowed in raids follow MythicPlus.Raid.Affixes.",
            rl.level, rl.best, sMythicPlus->MaxSelectableRaidLevel(p));
        if (Dungeon const* d = sMythicPlus->FindRaidForMap(p->GetMap()))
            handler->PSendSysMessage("This instance is {} - the raid leader starts it with .mplus raid start before any boss is pulled.", d->name);
        return true;
    }

    static bool HandleRaidSetBest(ChatHandler* handler, uint8 best)
    {
        Player* t = handler->getSelectedPlayerOrSelf();
        if (!t)
            return false;
        Mgr::RaidLevel rl = sMythicPlus->GetRaidLevel(t);
        rl.best = best;
        sMythicPlus->SetRaidLevel(t->GetGUID(), rl);
        handler->PSendSysMessage("{}: best raid level {}.", t->GetName(), best);
        return true;
    }

    static bool HandleGiveKey(ChatHandler* handler, uint32 dungeonId, uint32 level)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!target)
            return false;
        Dungeon const* d = sMythicPlus->GetDungeon(dungeonId);
        if (!d || d->IsRaid() || level < 2 || level > sMythicPlus->_maxLevel)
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

    static bool HandleAddBonus(ChatHandler* handler, uint32 bonusId, Optional<uint8> slot, Optional<uint8> level)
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
        uint8 lvl = uint8(std::min<uint32>(level.value_or(0), UPGRADE_LEVELS));
        if (sMythicPlus->AddBonusToItem(target, item, b, false, lvl))
        {
            std::string text = sMythicPlus->DescribeBonus(b, target);
            for (ItemBonus const& ib : sMythicPlus->GetItemBonuses(item->GetGUID().GetCounter()))
                if (ib.bonusId == b->id)
                    text = sMythicPlus->DescribeItemBonus(ib, target);
            handler->PSendSysMessage("Added to {}: {}", item->GetTemplate()->Name1, text);
        }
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

    static bool HandleUpgradeInfo(ChatHandler* handler)
    {
        ShowUpgradeHelp(handler->GetSession()->GetPlayer());
        return true;
    }

    static bool HandleGiveShard(ChatHandler* handler, Optional<uint32> count)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        uint32 n = std::clamp<uint32>(count.value_or(1), 1, 200);
        ItemPosCountVec dest;
        if (!target || target->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_UPGRADE_SHARD, n) != EQUIP_ERR_OK)
        {
            handler->SendSysMessage("Cannot store the shards (bags full, or item 99001 missing - import 43_mythic_plus_npcs_items.sql and restart).");
            return true;
        }
        if (Item* it = target->StoreNewItem(dest, ITEM_UPGRADE_SHARD, true))
            target->SendNewItem(it, n, true, false);
        handler->PSendSysMessage("Gave {} Mythic Upgrade Shard(s) to {}.", n, target->GetName());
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
    new MythicPlus_GlobalScript();
    new npc_mythic_keystone_keeper();
    new item_mythic_keystone();
    new MythicPlus_CommandScript();
}
