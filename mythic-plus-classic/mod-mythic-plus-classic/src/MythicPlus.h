/*
 * mod-mythic-plus-classic - Mythic+ keystones, affixes, scaled loot and random proc bonuses
 * for Classic, Burning Crusade and Wrath dungeons and raids on AzerothCore 3.3.5a (Playerbot fork, mod-playerbots, mod-individual-progression).
 *
 * Threading model (important if you edit this):
 *  - All creature / player game-state changes for a run happen in the run's own map thread
 *    (AllMapScript::OnMapUpdate, UnitScript hooks and OnUnitDeath all run there).
 *  - Chat commands, gossip and item use only *request* things (start / abandon); the map thread does the work.
 *  - MythicPlusMgr::Lock() is a recursive mutex guarding the run registry and run fields.
 */
#ifndef MOD_MYTHIC_PLUS_CLASSIC_H
#define MOD_MYTHIC_PLUS_CLASSIC_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "MythicUpgradeMath.h"
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class Creature;
class Item;
class Map;
class Player;
class Unit;
class SpellInfo;
struct ItemTemplate;

namespace MythicPlus
{
    // ---- fixed IDs (change them here AND in the SQL if they collide with something on your server) ----
    constexpr uint32 ITEM_KEYSTONE        = 99000;   // "Mythic Keystone" token (the real key data lives in characters.mythic_plus_keystone)
    constexpr uint32 ITEM_UPGRADE_SHARD   = 99001;   // "Mythic Upgrade Shard", soulbound, paid to the Keystone Keeper for one item upgrade
    constexpr uint32 NPC_KEYSTONE_KEEPER  = 900010;  // gossip NPC
    constexpr uint32 NPC_SANGUINE_ICHOR   = 900011;  // Sanguine affix pool marker
    constexpr uint32 NPC_EXPLOSIVE_ORB    = 900012;  // Explosive affix orb
    constexpr uint32 NPC_TEXT_KEEPER      = 900010;
    constexpr uint32 TIER_ITEM_BASE       = 1000000; // tier copy entry = 1000000 + base_entry * 10 + tier
    constexpr uint32 SPELL_DUMMY_VISUAL   = 36177;   // harmless "Dummy" spell referenced by the keystone item (never cast)

    enum AffixId : uint32
    {
        AFFIX_FORTIFIED  = 1,
        AFFIX_TYRANNICAL = 2,
        AFFIX_BOLSTERING = 3,
        AFFIX_RAGING     = 4,
        AFFIX_SANGUINE   = 5,
        AFFIX_BURSTING   = 6,
        AFFIX_EXPLOSIVE  = 7,
        AFFIX_GRIEVOUS   = 8,
        AFFIX_QUAKING    = 9,
    };

    enum BonusType : uint8
    {
        BONUS_STAT_ENCHANT        = 1, // a real SpellItemEnchantment id written into a free enchant slot (tooltip works natively)
        BONUS_PROC_ON_HIT_TAKEN   = 2, // when the wearer is damaged: cast spell_id (target 0 = on self/around self, 1 = on the attacker)
        BONUS_PROC_ON_SPELL_CAST  = 3, // when the wearer finishes casting a harmful spell on a unit: cast spell_id at that target
        BONUS_PROC_EXTRA_SWING    = 4, // melee auto-attack hit: one extra auto-attack (like Hand of Justice / Sword Specialization)
        BONUS_PROC_DOUBLE_SPECIAL = 5, // melee special attack (Mortal Strike, Sinister Strike...): damage * (1 + coefficient)
        BONUS_PROC_ON_MELEE_HIT   = 6, // melee auto-attack hit: cast spell_id (target 0 = self, 1 = the victim)
        BONUS_TYPE_MAX
    };

    enum ScalingStat : uint8
    {
        SCALE_NONE = 0,
        SCALE_AP   = 1, // melee attack power
        SCALE_SP   = 2, // spell power (school of the proc spell)
        SCALE_BEST = 3, // max(AP, SP)
        SCALE_RAP  = 4, // ranged attack power
    };

    struct Dungeon
    {
        uint32 id = 0;
        std::string name;
        uint32 mapId = 0;
        uint32 endBossEntry = 0;
        uint32 timerSec = 1800;
        std::set<uint32> bosses;
        std::vector<uint32> lootPool; // base item entries
        bool enabled = true;
        uint8 kind = 0;            // 0 dungeon (keystone), 1 raid (raid level)
        uint8 difficultyMask = 0;  // bit (1 << map difficulty); 0 = any
        uint8 bracket = 60;        // keystone bracket = top of its level band: 19 / 29 / 39 / 49 (Classic leveling), 60 / 70 / 80
        uint8 reqIpState = 0;      // mod-individual-progression state needed
        uint8 minLevel = 0;        // character level needed
        uint8 scaleLevel = 0;      // raise lower level enemies to this level (0 = keep)
        float hpMult = 1.f;
        float dmgMult = 1.f;
        bool IsRaid() const { return kind == 1; }
        bool MatchesDifficulty(uint32 difficulty) const { return !difficultyMask || (difficultyMask & (1u << difficulty)); }
    };

    struct Affix
    {
        uint32 id = 0;
        std::string name;
        std::string description;
        uint8 minLevel = 2;
        bool enabled = true;
        float p1 = 0.f, p2 = 0.f, p3 = 0.f;
        uint32 spellId = 0;
    };

    struct LootTier
    {
        uint8 tier = 0;
        uint8 minKey = 0;
        int32 ilvlAdd = 0;
        float statMult = 1.f;
    };

    struct Bonus
    {
        uint32 id = 0;
        std::string name;
        std::string description;
        uint8 type = 0;
        uint32 spellId = 0;
        uint32 enchantId = 0;
        float chance = 0.f;      // percent
        uint32 icdMs = 0;
        uint8 scaling = SCALE_NONE;
        float coefficient = 0.f;
        int32 flatValue = 0;
        uint8 bpEffect = 0;      // which spell effect gets the computed value (0..2)
        uint8 target = 0;        // 0 self, 1 enemy
        int32 itemClass = -1;    // -1 any
        uint32 subclassMask = 0; // 0 any, else bit (1 << subclass)
        uint32 invTypeMask = 0;  // 0 any, else bit (1 << InventoryType)
        std::set<uint32> itemEntries; // non-empty: ONLY these base entries (and their tier copies) can roll it
        uint8 minKeyLevel = 0;
        uint32 weight = 100;
        bool enabled = true;
        uint8 minReqLevel = 0;   // item RequiredLevel band (0 = no bound)
        uint8 maxReqLevel = 0;
        bool ilvlScaling = false; // flat value * item level / reference item level
        uint8 upgradeStat = 0;    // type 1 only: > 0 = the amount comes from mythic_plus_upgrade_ladder (stat id), rolled as upgrade level 1..10

        bool IsLadder() const { return type == BONUS_STAT_ENCHANT && upgradeStat != 0; }
        bool IsProc() const { return type >= BONUS_PROC_ON_HIT_TAKEN && type < BONUS_TYPE_MAX; }
    };

    enum BonusSource : uint8
    {
        SOURCE_DROP   = 0, // rolled on a Mythic+ reward / loot
        SOURCE_KEEPER = 1, // bought from the Keystone Keeper with a Mythic Upgrade Shard
    };

    struct ItemBonus
    {
        uint32 bonusId = 0;
        uint8 enchantSlot = 255; // 255 = no enchant slot used (proc-only)
        uint32 enchantId = 0;    // enchant actually written into the slot (0 = old row: use the bonus row's enchant_id)
        uint8 upgradeLevel = 0;  // 1..10 for upgrade-ladder stat bonuses, 0 otherwise
        uint8 source = SOURCE_DROP;
    };

    // one step of a stat's upgrade ladder (world.mythic_plus_upgrade_ladder)
    struct UpgradeStep
    {
        uint32 amount = 0;
        uint32 enchantId = 0;
        bool custom = false;     // enchant row exists only in the server's spellitemenchantment_dbc (client shows no tooltip line)
    };

    struct UpgradeStat
    {
        uint8 id = 0;
        std::string name;        // "Strength"
        uint32 itemMod = 0;      // ItemModType the enchant must apply
        std::array<UpgradeStep, UPGRADE_LEVELS> steps{};
    };

    struct Keystone
    {
        uint32 dungeonId = 0;
        uint8 level = 0;
        bool Valid() const { return dungeonId != 0 && level >= 2; }
    };

    enum RunStatus : uint8
    {
        RUN_COUNTDOWN = 0,
        RUN_ACTIVE    = 1,
        RUN_FINISHED  = 2,
    };

    enum RunResult : uint8
    {
        RESULT_NONE      = 0,
        RESULT_TIMED     = 1,
        RESULT_OVERTIME  = 2,
        RESULT_ABANDONED = 3,
    };

    struct CreatureState
    {
        uint32 baseHealth = 0;   // max health before any Mythic+ scaling
        float hpMult = 1.f;
        float dmgMult = 1.f;
        uint8 bolster = 0;
        bool enraged = false;
        bool boss = false;
    };

    struct TimedObject
    {
        ObjectGuid guid;
        int32 timerMs = 0;   // fuse (orb) or tick timer (ichor)
        int32 lifeMs = 0;
        Position pos;
    };

    struct Run
    {
        uint32 instanceId = 0;
        uint32 mapId = 0;
        Dungeon const* dungeon = nullptr;
        uint8 level = 2;
        std::vector<uint32> affixes;
        ObjectGuid ownerGuid;
        std::string ownerName;
        RunStatus status = RUN_COUNTDOWN;
        int32 countdownMs = 10000;
        uint32 elapsedMs = 0;
        uint32 penaltyMs = 0;
        uint32 deaths = 0;
        uint32 timeLimitMs = 0;
        uint32 bossesKilled = 0;
        bool overtimeAnnounced = false;
        bool abandonRequested = false;
        bool forceComplete = false;
        uint32 emptyMs = 0;
        uint32 announceMs = 0;
        uint32 grievousMs = 0;
        uint32 quakeMs = 0;
        uint32 explosiveMs = 0;
        uint32 lastCountdownShown = 0;
        uint64 startUnix = 0;
        float hpMult = 1.f;
        float dmgMult = 1.f;
        std::unordered_map<ObjectGuid, CreatureState> creatures;
        std::vector<ObjectGuid> pendingScale;
        std::vector<TimedObject> orbs;
        std::vector<TimedObject> pools;
        std::unordered_map<ObjectGuid, uint8> grievousStacks;

        bool HasAffix(uint32 a) const;
        bool raid = false;
        uint32 TotalElapsedMs() const { return elapsedMs + penaltyMs; }
        bool InTime() const { return !timeLimitMs || TotalElapsedMs() <= timeLimitMs; }
    };

    class Mgr
    {
    public:
        static Mgr* instance();

        // ---------- config / data ----------
        void LoadConfig();
        void LoadData();               // world tables (dungeons, affixes, rotation, tiers, loot pool, bonus pool)
        void LoadItemBonuses();        // characters.mythic_item_bonus -> memory
        bool Enabled() const { return _enabled; }

        // ---------- lookups ----------
        Dungeon const* GetDungeon(uint32 id) const;
        std::vector<Dungeon const*> GetDungeonsForMap(uint32 mapId) const;
        bool IsMythicMap(uint32 mapId) const;
        Affix const* GetAffix(uint32 id) const;
        Bonus const* GetBonus(uint32 id) const;
        std::vector<uint32> GetAffixesForLevel(uint8 level) const;
        std::string AffixNames(std::vector<uint32> const& ids) const;
        LootTier const* GetTierForLevel(uint8 level) const;
        static uint32 TierEntry(uint32 baseEntry, uint8 tier) { return TIER_ITEM_BASE + baseEntry * 10 + tier; }
        static uint32 BaseEntryOf(uint32 entry);
        float HealthMultiplier(uint8 level) const;
        float DamageMultiplier(uint8 level) const;

        // ---------- keystones ----------
        Keystone GetKeystone(Player* player);
        void SetKeystone(Player* player, Keystone const& key);
        void SetKeystone(ObjectGuid guid, Keystone const& key);
        void ClearKeystoneCache(ObjectGuid guid);
        Keystone CreateNewKeystone(uint8 level, uint32 excludeDungeon = 0) const; // no player: same bracket as excludeDungeon
        // era aware: a dungeon of 'bracket' (0 = the player's highest unlocked bracket) the player may run
        Keystone CreateNewKeystone(Player* player, uint8 level, uint32 excludeDungeon = 0, uint8 bracket = 0) const;
        // gating (mod-individual-progression state and/or character level)
        bool UseIpGating() const;
        static uint8 GetIpState(Player* player);
        bool CanUseDungeon(Player* player, Dungeon const* d) const;
        std::vector<uint8> AvailableBrackets(Player* player) const; // ascending
        uint8 HomeBracket(Player* player) const; // lowest unlocked bracket that covers the character's level, else the highest unlocked
        static char const* BracketName(uint8 bracket);
        std::vector<Dungeon const*> AllDungeons() const; // sorted by id
        Dungeon const* FindRaidForMap(Map* map) const;
        // raid level (Mythic+ raids)
        struct RaidLevel { uint8 level = 2; uint8 best = 0; };
        RaidLevel GetRaidLevel(Player* player);
        void SetRaidLevel(ObjectGuid guid, RaidLevel const& rl);
        uint8 MaxSelectableRaidLevel(Player* player);
        bool RequestRaidStart(Player* player, std::string& error);
        float RaidHealthMultiplier(uint8 level) const;
        float RaidDamageMultiplier(uint8 level) const;
        void OnEncounterDone(Map* map, uint32 dungeonCompleted); // map thread
        void EnsureKeystoneToken(Player* player);
        std::string KeystoneText(Keystone const& key) const;

        // ---------- runs ----------
        std::recursive_mutex& Lock() { return _runLock; }
        Run* GetRun(uint32 instanceId);           // caller must hold Lock() unless in the run's map thread
        Run* GetRunForUnit(Unit const* unit);
        bool RequestStart(Player* player, std::string& error);
        bool RequestAbandon(Player* player, std::string& error);
        bool ForceComplete(Player* player);
        void MarkTainted(uint32 instanceId) { std::lock_guard<std::recursive_mutex> g(_runLock); _tainted.insert(instanceId); }
        bool IsTainted(uint32 instanceId) { std::lock_guard<std::recursive_mutex> g(_runLock); return _tainted.count(instanceId) != 0; }
        void ClearTaint(uint32 instanceId) { std::lock_guard<std::recursive_mutex> g(_runLock); _tainted.erase(instanceId); }

        void UpdateMap(Map* map, uint32 diff);    // map thread
        void OnMapDestroyed(Map* map);            // map thread
        void OnCreatureAdded(Creature* creature); // map thread
        void OnUnitDied(Unit* unit, Unit* killer);// map thread
        void ModifyDamageDealt(Unit* target, Unit* attacker, uint32& damage);
        void SetForcedAffixes(std::vector<uint32> const& ids) { _forcedAffixes = ids; }

        // ---------- bonuses ----------
        std::vector<ItemBonus> GetItemBonuses(uint32 itemGuidLow);
        // upgradeLevel: ladder bonuses only, 1..10 (0 = roll at tier 0). source: SOURCE_DROP / SOURCE_KEEPER
        bool AddBonusToItem(Player* owner, Item* item, Bonus const* bonus, bool announce, uint8 upgradeLevel = 0, uint8 source = SOURCE_DROP);
        void ClearItemBonuses(Player* owner, Item* item);
        enum RollMode : uint8 { ROLL_MYTHIC = 0, ROLL_EXPLICIT = 1, ROLL_ANY_LOOT = 2 };
        uint32 RollBonuses(Player* owner, Item* item, uint8 keyLevel, RollMode mode);
        void OnItemObtained(Player* player, Item* item);
        void GiveTestKit(Player* player);
        std::string DescribeBonus(Bonus const* bonus, Player* forPlayer) const;
        std::string DescribeItemBonus(ItemBonus const& ib, Player* forPlayer) const; // what is on this item copy (amount, upgrade level, source)
        uint32 EffectiveEnchant(ItemBonus const& ib) const;

        // ---------- upgrade levels / Keystone Keeper upgrades ----------
        UpgradeStep const* GetUpgradeStep(uint8 stat, uint8 level) const;
        UpgradeStat const* GetUpgradeStat(uint8 stat) const;
        uint8 UpgradeTierForLevel(uint8 keyOrRaidLevel) const;   // 0..9 (same bands as mythic_plus_loot_tiers)
        uint8 RollUpgradeLevel(uint8 tier) const;                // 1..10 from the tier's chance row
        float UpgradeChance(uint8 level, uint8 tier) const { return UpgradeLevelChance(_upgradeBase, level, tier); }
        uint8 PlayerUpgradeLevelSource(Player* player);          // max(current keystone level, best timed raid level)
        bool IsKeeperEligible(Player* player, Item* item, std::string* why = nullptr);
        bool GetKeeperBonus(Item* item, ItemBonus& out);         // true = the item carries a Keystone Keeper upgrade
        uint8 FindFreeStatSlot(Item* item) const;                // enchant slot a stat bonus would use, 255 = none free
        bool KeeperUpgrade(Player* player, Item* item, std::string& message); // consumes 1 shard when it gets to the roll
        void GiveUpgradeShards(Map* map, Run* run);
        bool RemoveItemBonus(Player* owner, Item* item, uint32 bonusId);
        void HandleProcHitTaken(Player* victim, Unit* attacker, uint32 damage);
        void HandleProcSpellCast(Player* caster, Unit* target, SpellInfo const* spellInfo);
        void HandleProcMeleeHit(Player* attacker, Unit* victim, uint32 damage);
        void HandleProcSpecial(Player* attacker, Unit* victim, int32& damage, SpellInfo const* spellInfo);
        bool IsProcSpell(uint32 spellId) const { return _procSpells.count(spellId) != 0; }

        // ---------- rewards ----------
        Item* GiveTierItem(Player* player, uint32 baseEntry, uint8 tier, uint8 keyLevel, bool rollBonus);

        static bool IsBot(Player const* player);
        static void Announce(Map* map, std::string const& text, bool center);

        // config values (public for scripts)
        bool _enabled = true;
        bool _announceLogin = true;
        uint32 _countdownSec = 10;
        uint8 _startLevel = 2;
        uint8 _maxLevel = 50;
        uint32 _deathPenaltySec = 5;
        bool _requireFreshInstance = true;
        bool _requireGroupLeader = false;
        uint32 _abandonEmptySec = 300;
        bool _randomizeDungeon = true;
        int32 _downgradeOnOvertime = 1;
        int32 _downgradeOnAbandon = 1;
        uint32 _upgradeTwoPct = 80;   // finish within 80% of the timer -> +2
        uint32 _upgradeThreePct = 60; // within 60% -> +3
        bool _allowReroll = true;
        float _hpPerLevel = 0.08f, _hpPerLevelHigh = 0.10f;
        float _dmgPerLevel = 0.08f, _dmgPerLevelHigh = 0.10f;
        float _hpPerLevelTop = 0.05f, _dmgPerLevelTop = 0.05f; // per key level above +30
        float _hpBase = 1.f, _dmgBase = 1.f;
        float _maxMult = 40.f;
        uint32 _itemsPerPlayer = 1;
        uint32 _bonusItemsForPlus2 = 1;
        uint32 _overtimeItems = 1;
        bool _botsGetLoot = false;
        bool _mailIfBagsFull = true;
        bool _bonusEnabled = true;
        uint32 _bonusMaxPerItem = 2;
        uint32 _bonusMaxProcs = 1;
        float _bonusChanceBase = 35.f;
        float _bonusChancePerLevel = 3.f;
        bool _bonusOnAnyLoot = false;       // roll on every looted/crafted/quest item (like mod-random-enchants)
        float _bonusAnyLootChance = 10.f;
        bool _bonusExplicitAnywhere = true; // items listed in bonus_pool.item_entries roll even outside Mythic+
        float _bonusExplicitChance = 50.f;
        UpgradeRow _upgradeBase = DefaultUpgradeBaseRow(); // MythicPlus.Upgrade.BaseChances
        bool _upgradeKeeperEnabled = true;  // MythicPlus.Upgrade.Keeper.Enable
        uint32 _shardsPerDungeon = 1;       // MythicPlus.Upgrade.ShardsPerDungeon
        uint32 _shardsPerRaid = 1;          // MythicPlus.Upgrade.ShardsPerRaid
        bool _announceProcs = false;
        std::vector<uint8> _statSlots;      // enchant slots for stat bonuses
        uint32 _weekOffset = 0;
        uint8 _gating = 0;                  // 0 auto, 1 ip, 2 level
        bool _requireNoBossKilled = true;   // refuse to start in an instance with a saved boss kill
        bool _raidEnabled = true;
        uint8 _raidStartLevel = 2, _raidMaxLevel = 20;
        float _raidHpBase = 1.f, _raidDmgBase = 1.f, _raidHpPerLevel = 0.05f, _raidDmgPerLevel = 0.04f;
        std::vector<uint32> _raidAffixes;   // allowed affix ids in raids
        uint32 _raidItemsPerPlayer = 1, _raidOvertimeItems = 1, _raidDeathPenaltySec = 0;
        bool _raidUseTimer = true, _raidRequireLeader = true;
        float _procRefIlvl = 70.f, _procScaleMax = 5.f;

    private:
        void StartRun(Map* map, Run* run);
        void ScaleCreature(Run* run, Creature* creature);
        void FinishRun(Map* map, Run* run, RunResult result);
        void TickAffixes(Map* map, Run* run, uint32 diff);
        void ApplyBolster(Map* map, Run* run, Creature* dead);
        void SpawnSanguine(Run* run, Creature* dead);
        void ApplyBursting(Map* map, Run* run);
        void SpawnExplosiveOrb(Map* map, Run* run);
        void GiveRewards(Map* map, Run* run, RunResult result, int32 keyChange);
        bool CanStartIn(Player* player, Dungeon const* dungeon, std::string& error);
        uint32 ComputeBpValue(Player* player, Bonus const* bonus, uint32 itemLevel = 0) const;
        bool CheckIcd(Player* player, Bonus const* bonus);
        std::vector<std::pair<Bonus const*, uint32>> ActiveProcs(Player* player, uint8 type, bool weaponsOnly); // (bonus, item level)
        void SaveRunLog(Run* run, RunResult result, int32 keyChange, std::string const& members);

        std::unordered_map<uint32, Dungeon> _dungeons;
        std::unordered_map<uint32, Affix> _affixes;
        std::vector<std::vector<uint32>> _rotation;
        std::vector<LootTier> _tiers;
        std::unordered_map<uint32, Bonus> _bonuses;
        std::unordered_map<uint8, UpgradeStat> _upgradeStats; // stat id -> ladder
        std::set<uint32> _procSpells;
        std::vector<uint32> _forcedAffixes;

        std::recursive_mutex _runLock;
        std::unordered_map<uint32, std::unique_ptr<Run>> _runs;
        std::set<uint32> _tainted;

        std::mutex _keyLock;
        std::unordered_map<uint32, Keystone> _keys; // by character guid low
        std::unordered_map<uint32, RaidLevel> _raidLevels; // by character guid low (guarded by _keyLock)

        std::shared_mutex _bonusLock;
        std::unordered_map<uint32, std::vector<ItemBonus>> _itemBonuses; // by item guid low
        std::mutex _icdLock;
        std::unordered_map<uint64, uint32> _icd; // (player low << 32 | bonus id) -> game ms when ready
    };
}

#define sMythicPlus MythicPlus::Mgr::instance()

#endif
