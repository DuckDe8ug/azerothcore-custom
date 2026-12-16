/*
 * mod-world-quests : script hooks, Bounty Board clerk, Black Market Fence and the .wq command
 */
#include "WorldQuests.h"

#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "Item.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "WorldSession.h"

using namespace WorldQuests;
using namespace Acore::ChatCommands;

class WorldQuests_WorldScript : public WorldScript
{
public:
    WorldQuests_WorldScript() : WorldScript("WorldQuests_WorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP, WORLDHOOK_ON_UPDATE }) { }

    void OnAfterConfigLoad(bool /*reload*/) override { sWorldQuests->LoadConfig(); }
    void OnStartup() override { sWorldQuests->LoadAll(); }

    void OnUpdate(uint32 diff) override
    {
        _timer += diff;
        if (_timer < 5000)
            return;
        _timer = 0;
        sWorldQuests->UpdateRotation(false);
    }

private:
    uint32 _timer = 0;
};

class WorldQuests_PlayerScript : public PlayerScript
{
public:
    WorldQuests_PlayerScript() : PlayerScript("WorldQuests_PlayerScript", {
        PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_PLAYER_COMPLETE_QUEST, PLAYERHOOK_ON_CREATURE_KILL_CREDIT,
        PLAYERHOOK_ON_GET_QUEST_MIN_LEVEL, PLAYERHOOK_ON_BEFORE_QUEST_COMPLETE, PLAYERHOOK_ON_PLAYER_QUEST_ACCEPT }) { }

    void OnPlayerLogin(Player* player) override
    {
        if (!sWorldQuests->Enabled() || !sWorldQuests->_announceLogin || player->GetLevel() < 55 || WorldQuests::Mgr::IsBot(player))
            return;
        uint32 n = 0;
        for (uint8 era = 0; era < MAX_ERA; ++era)
        {
            if (!sWorldQuests->EraUnlocked(player, era))
                continue;
            std::vector<uint32> today;
            uint32 em = 0;
            sWorldQuests->GetToday(era, today, em);
            n += today.size();
        }
        if (n)
            sWorldQuests->Say(player, std::to_string(n) + " world quests are posted today. Visit a Bounty Board in any capital, or type .wq status.");
    }

    void OnPlayerCompleteQuest(Player* player, Quest const* quest) override
    {
        sWorldQuests->OnQuestRewarded(player, quest);
    }

    void OnPlayerCreatureKillCredit(Player* player, Creature* killed) override
    {
        sWorldQuests->OnKillCredit(player, killed);
    }

    void OnPlayerGetQuestMinLevel(Player const* player, Quest const* quest, uint32& minLevel) override
    {
        if (quest && WorldQuests::Mgr::IsWorldQuest(quest->GetQuestId()) && !sWorldQuests->CanSee(player, quest->GetQuestId()))
            minLevel = 255;   // hides the quest from the board and from bots (CanTakeQuest -> SatisfyQuestLevel)
    }

    bool OnPlayerBeforeQuestComplete(Player* player, uint32 questId) override
    {
        sWorldQuests->OnBeforeComplete(player, questId);
        return true;
    }

    void OnPlayerQuestAccept(Player* player, Quest const* quest) override
    {
        sWorldQuests->OnQuestAccept(player, quest);
    }
};

class WorldQuests_AllMapScript : public AllMapScript
{
public:
    WorldQuests_AllMapScript() : AllMapScript("WorldQuests_AllMapScript", { ALLMAPHOOK_ON_MAP_UPDATE }) { }

    void OnMapUpdate(Map* map, uint32 /*diff*/) override
    {
        sWorldQuests->OnMapUpdate(map);
    }
};

// Bounty Board Clerk: native quest list (only today's quests are visible) plus two info options.
class npc_wq_bounty_clerk : public CreatureScript
{
public:
    npc_wq_bounty_clerk() : CreatureScript("npc_wq_bounty_clerk") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ClearGossipMenuFor(player);
        if (creature->IsQuestGiver())
            player->PrepareQuestMenu(creature->GetGUID());
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "What is posted today? (status in chat)", GOSSIP_SENDER_MAIN, 1);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "How do world quests work?", GOSSIP_SENDER_MAIN, 2);
        SendGossipMenuFor(player, TEXT_BOARD, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* /*creature*/, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);
        if (action == 1)
            sWorldQuests->PrintStatus(player);
        else
        {
            sWorldQuests->Say(player, "A new set of world quests is posted at every daily reset; each can be done once per day.");
            sWorldQuests->Say(player, "Objectives pay out in the field as soon as they are done (or turn them in at any board).");
            sWorldQuests->Say(player, "This week's Emissary asks for 4 world quests in one region and pays a bigger bounty, often a Mythic Keystone.");
            sWorldQuests->Say(player, "Rewards: gold, Black Market Marks (spend them at the Black Market Fence), legendary materials of your current era and a chance at a keystone.");
            sWorldQuests->Say(player, "Outland and Northrend bounties appear once your progression reaches those lands.");
        }
        return true;
    }
};

// Black Market Fence: sells a weekly selection of the Black Market pool for Black Market Marks.
class npc_wq_blackmarket_fence : public CreatureScript
{
public:
    npc_wq_blackmarket_fence() : CreatureScript("npc_wq_blackmarket_fence") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        ClearGossipMenuFor(player);
        std::vector<FenceOffer> stock = sWorldQuests->GetFenceStock();
        uint32 have = player->GetItemCount(ITEM_MARK);
        for (size_t i = 0; i < stock.size(); ++i)
        {
            ItemTemplate const* t = sObjectMgr->GetItemTemplate(stock[i].item);
            if (!t)
                continue;
            std::string label = std::string("[") + stock[i].tier + "] " + t->Name1 + " - " + std::to_string(stock[i].marks) + " Marks";
            AddGossipItemFor(player, GOSSIP_ICON_VENDOR, label, GOSSIP_SENDER_MAIN, 100 + uint32(i),
                "Buy " + t->Name1 + " for " + std::to_string(stock[i].marks) + " Black Market Marks? It arrives by mail.", 0, false);
        }
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, "You carry " + std::to_string(have) + " Black Market Marks. Where do I get more?", GOSSIP_SENDER_MAIN, 1);
        SendGossipMenuFor(player, stock.empty() ? TEXT_FENCE_EMPTY : TEXT_FENCE, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
    {
        if (action == 1)
        {
            CloseGossipMenuFor(player);
            sWorldQuests->Say(player, "Black Market Marks come from world quests and Emissary bounties (see any Bounty Board). The Fence restocks at the weekly reset.");
            return true;
        }
        std::string msg;
        sWorldQuests->BuyFromFence(player, action - 100, msg);
        sWorldQuests->Say(player, msg);
        OnGossipHello(player, creature);
        return true;
    }
};

class WorldQuests_CommandScript : public CommandScript
{
public:
    WorldQuests_CommandScript() : CommandScript("WorldQuests_CommandScript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable wqTable =
        {
            { "status", HandleStatus, SEC_PLAYER,        Console::No },
            { "list",   HandleStatus, SEC_PLAYER,        Console::No },
            { "rotate", HandleRotate, SEC_GAMEMASTER,    Console::Yes },
            { "defend", HandleDefend, SEC_GAMEMASTER,    Console::Yes },
            { "marks",  HandleMarks,  SEC_GAMEMASTER,    Console::No },
            { "fence",  HandleFence,  SEC_GAMEMASTER,    Console::Yes },
            { "reload", HandleReload, SEC_ADMINISTRATOR, Console::Yes },
        };
        static ChatCommandTable commandTable =
        {
            { "wq", wqTable },
        };
        return commandTable;
    }

    static bool HandleStatus(ChatHandler* handler)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;
        if (!sWorldQuests->Enabled())
        {
            handler->SendSysMessage("World quests are disabled (WorldQuests.Enable = 0).");
            return true;
        }
        sWorldQuests->PrintStatus(p);
        return true;
    }

    static bool HandleRotate(ChatHandler* handler)
    {
        sWorldQuests->ForceRotate();
        handler->SendSysMessage("World quests rerolled (new rotation salt saved in characters.wq_state).");
        return true;
    }

    static bool HandleDefend(ChatHandler* handler, uint32 eventId)
    {
        std::string err;
        if (sWorldQuests->ForceDefend(eventId, err))
            handler->PSendSysMessage("Defend event {} will start on its map's next update (a player must be near it for it to last).", eventId);
        else
            handler->PSendSysMessage("Defend event {}: {} (state: {}).", eventId, err, sWorldQuests->DefendStatus(eventId));
        return true;
    }

    static bool HandleMarks(ChatHandler* handler, Optional<uint32> count)
    {
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!target)
            return false;
        uint32 n = count.value_or(50);
        sWorldQuests->GiveItem(target, ITEM_MARK, n, "GM grant");
        handler->PSendSysMessage("Gave {} Black Market Marks to {}.", n, target->GetName());
        return true;
    }

    static bool HandleFence(ChatHandler* handler)
    {
        std::vector<FenceOffer> stock = sWorldQuests->GetFenceStock();
        if (stock.empty())
        {
            handler->SendSysMessage("The Fence has no stock (custom_blackmarket_pool missing/empty, or WorldQuests.Fence.Enable = 0).");
            return true;
        }
        for (FenceOffer const& o : stock)
        {
            ItemTemplate const* t = sObjectMgr->GetItemTemplate(o.item);
            handler->PSendSysMessage("[{}] {} ({}) - {} Marks", o.tier, t ? t->Name1 : "?", o.item, o.marks);
        }
        return true;
    }

    static bool HandleReload(ChatHandler* handler)
    {
        sWorldQuests->LoadConfig();
        sWorldQuests->LoadAll();
        handler->SendSysMessage("mod-world-quests tables reloaded. After editing wq_quest_pool, re-run sql/world/53_wq_generate_quests.sql and restart (quest_template is only read at startup).");
        return true;
    }
};

void AddWorldQuestsScripts()
{
    new WorldQuests_WorldScript();
    new WorldQuests_PlayerScript();
    new WorldQuests_AllMapScript();
    new npc_wq_bounty_clerk();
    new npc_wq_blackmarket_fence();
    new WorldQuests_CommandScript();
}
