/*
 * mod-world-quests : daily World Quests, weekly Emissary bounties and the Black Market Fence.
 * Designed to sit next to legendary-ranks (Lua/ALE), blackmarket (Lua/ALE) and mod-mythic-plus-classic.
 *
 * ID map (see README.md):
 *   quests 911100-911399 (vanilla 911100-911199, Outland 911200-911249, Northrend 911250-911299, emissaries 911300-911309)
 *   creatures 900020 (Bounty Board Clerk), 900021 (Black Market Fence), 900050-900059 (emissary credit dummies)
 *   gameobject 900020 (Bounty Board), item 99100 (Black Market Mark), npc_text 900020-900022
 */
#ifndef MOD_WORLD_QUESTS_H
#define MOD_WORLD_QUESTS_H

#include "Define.h"
#include "ObjectGuid.h"
#include <ctime>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Creature;
class Map;
class Player;
class Quest;

namespace WorldQuests
{
    constexpr uint32 NPC_BOARD_CLERK  = 900020;
    constexpr uint32 NPC_FENCE        = 900021;
    constexpr uint32 GO_BOARD         = 900020;
    constexpr uint32 ITEM_MARK        = 99100;
    constexpr uint32 TEXT_BOARD       = 900020;
    constexpr uint32 TEXT_FENCE       = 900021;
    constexpr uint32 TEXT_FENCE_EMPTY = 900022;
    constexpr uint32 QUEST_FIRST      = 911100;
    constexpr uint32 QUEST_LAST       = 911399;
    constexpr uint8  MAX_ERA          = 3;      // 0 vanilla, 1 Outland, 2 Northrend
    constexpr uint32 IP_QUEST_BASE    = 66000;  // mod-individual-progression: state N reached when quest 66000+N is rewarded
    constexpr uint8  IP_MAX_STATE     = 18;

    enum QuestKind : uint8
    {
        KIND_KILL    = 1,
        KIND_CAMP    = 2,
        KIND_COLLECT = 3,
        KIND_DEFEND  = 4
    };

    struct PoolQuest
    {
        uint32 questId = 0;
        uint8 era = 0;
        uint32 zoneId = 0;
        std::string zoneName;
        std::string zoneGroup;
        std::string title;
        QuestKind kind = KIND_KILL;
        std::vector<uint32> targets;
        uint32 eventId = 0;
        uint32 rewardGroup = 1;
        float keystoneChance = 0.0f;
        uint32 weight = 100;
    };

    struct Emissary
    {
        uint32 questId = 0;
        uint8 era = 0;
        std::string zoneGroup;
        std::string title;
        uint32 creditEntry = 0;
        uint32 rewardGroup = 2;
        float keystoneChance = 100.0f;
    };

    struct RewardRow
    {
        uint32 group = 1;
        uint8 minState = 0;
        uint8 maxState = 18;
        uint32 item = 0;
        uint32 countMin = 1;
        uint32 countMax = 1;
        float chance = 100.0f;
    };

    struct DefendEvent
    {
        uint32 id = 0;
        std::string name;
        uint32 mapId = 0;
        float x = 0, y = 0, z = 0;
        float radius = 45.0f;
        float spawnRadius = 55.0f;
        uint32 waves = 3;
        uint32 mobsPerWave = 5;
        uint32 waveIntervalSec = 90;
        uint32 timeLimitSec = 600;
        uint32 cooldownSec = 300;
        std::vector<uint32> mobs;
    };

    struct DefendState
    {
        bool running = false;
        bool forceStart = false;
        time_t startedAt = 0;
        time_t nextWaveAt = 0;
        time_t emptySince = 0;
        time_t cooldownUntil = 0;
        time_t nextCheck = 0;
        uint32 wave = 0;
        std::vector<ObjectGuid> summons;
    };

    struct FenceOffer
    {
        uint32 item = 0;
        char tier = 'C';
        uint32 marks = 1;
    };

    // Everything read from the world DB. Immutable once built; .wq reload swaps in a new snapshot.
    struct Data
    {
        std::unordered_map<uint32, PoolQuest> pool;
        std::unordered_map<uint32, Emissary> emissaries;
        std::vector<RewardRow> rewards;
        std::unordered_map<uint32, DefendEvent> events;
        std::unordered_map<uint32, std::vector<uint32>> eventQuests;            // event id -> quest ids
        std::unordered_multimap<uint32, uint32> campByEntry;                     // creature entry -> camp quest id
        std::unordered_map<uint32, std::vector<std::pair<uint16, uint32>>> rareSpawns; // target entry -> (map, spawnId)
        std::unordered_map<uint32, uint8> matMinState;                           // legendary material -> lowest req_ip_state
        std::set<uint32> eventMaps;
        bool ipQuestsPresent = false;
        bool bmPoolPresent = false;
        bool bmAuctionPresent = false;
    };

    class Mgr
    {
    public:
        static Mgr* instance();

        void LoadConfig();
        void LoadAll();
        std::shared_ptr<Data const> Snap() const;

        bool Enabled() const { return _enabled; }
        static bool IsWorldQuest(uint32 id) { return id >= QUEST_FIRST && id <= QUEST_LAST; }
        static bool IsBot(Player const* p);
        void Say(Player* p, std::string const& msg) const;

        // rotation (daily set + weekly emissary group per era)
        void UpdateRotation(bool force);
        void ForceRotate();
        bool IsOffered(uint32 questId) const;
        void GetToday(uint8 era, std::vector<uint32>& out, uint32& emissary) const;
        uint64 DayKey() const;
        uint64 WeekKey() const;

        // gating
        bool IpPresent() const;
        int32 GetIpState(Player const* p) const;     // -1 when progression is level based
        uint8 RewardState(Player const* p) const;
        bool EraUnlocked(Player const* p, uint8 era) const;
        bool CanSee(Player const* p, uint32 questId) const;

        // hooks
        void OnQuestRewarded(Player* p, Quest const* q);
        void OnKillCredit(Player* killer, Creature* killed);
        void OnQuestAccept(Player* p, Quest const* q);
        void OnBeforeComplete(Player* p, uint32 questId);
        void OnMapUpdate(Map* map);

        // defend events
        bool ForceDefend(uint32 eventId, std::string& err);
        std::string DefendStatus(uint32 eventId);

        // Black Market Fence
        std::vector<FenceOffer> GetFenceStock();
        bool BuyFromFence(Player* p, uint32 index, std::string& msg);

        // helpers
        bool GiveItem(Player* p, uint32 item, uint32 count, std::string const& why);
        void PrintStatus(Player* p);

        // config
        bool _enabled = true;
        bool _autoTurnIn = true;
        bool _botRewards = false;
        bool _hideLowerEras = false;
        bool _announceLogin = true;
        bool _respawnOnAccept = true;
        uint32 _respawnCooldown = 300;
        std::string _gatingMode = "auto";
        uint32 _outlandState = 8;
        uint32 _northrendState = 13;
        uint32 _outlandLevel = 60;
        uint32 _northrendLevel = 68;
        uint32 _dailyCount[MAX_ERA] = { 6, 5, 5 };
        uint32 _emissaryMinPerDay = 2;
        uint32 _maxPerZone = 2;
        bool _creditGroup = true;
        float _creditRange = 74.0f;
        bool _keystoneEnabled = true;
        float _keystoneMult = 1.0f;
        uint32 _keystoneMaxBump = 10;
        uint32 _keystoneMinLevel = 60;
        std::vector<std::pair<uint32, uint8>> _noIpStateByLevel;
        bool _materialGuard = true;
        bool _fenceEnabled = true;
        std::string _fenceTiers = "C,B";
        uint32 _markGoldValue = 100;
        uint32 _fenceItems = 6;
        uint32 _fencePerWeek = 2;
        bool _fenceSkipActiveAuctions = true;

    private:
        void ComputeRotation(Data const& d, uint64 dayKey, uint64 weekKey, uint32 salt);
        void UpdateDefend(Map* map, Data const& d, DefendEvent const& ev, DefendState& st, time_t now);
        void SpawnWave(Map* map, DefendEvent const& ev, DefendState& st);
        void EndDefend(Map* map, Data const& d, DefendEvent const& ev, DefendState& st, bool success, std::vector<Player*> const& inside, char const* reason);
        void GrantExtras(Player* p, uint8 era, uint32 group, float keystoneChance, uint32 questId);

        mutable std::mutex _snapLock;
        std::shared_ptr<Data const> _data;

        mutable std::mutex _rotLock;
        std::unordered_set<uint32> _offered;
        std::vector<uint32> _today[MAX_ERA];
        uint32 _emissary[MAX_ERA] = { 0, 0, 0 };
        uint64 _dayKey = 0;
        uint64 _weekKey = 0;
        uint32 _salt = 0;
        bool _rotated = false;

        std::mutex _respawnLock;
        std::unordered_map<uint32, std::vector<uint32>> _respawnQueue;   // map id -> spawn ids
        std::unordered_map<uint32, time_t> _respawnCd;                  // quest id -> next allowed

        std::mutex _defendLock;
        std::unordered_map<uint32, DefendState> _defend;

        std::mutex _fenceLock;
        uint64 _fenceWeek = 0;
        std::vector<FenceOffer> _fence;
    };
}

#define sWorldQuests WorldQuests::Mgr::instance()

#endif
