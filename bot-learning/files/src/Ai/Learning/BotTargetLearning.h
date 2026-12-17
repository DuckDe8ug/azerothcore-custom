/*
 * bot-learning: self-learning DPS target choice for mod-playerbots.
 * Released under GNU GPL v2 (or later), same as mod-playerbots.
 */

#ifndef PLAYERBOTS_BOTTARGETLEARNING_H
#define PLAYERBOTS_BOTTARGETLEARNING_H

#include "ObjectGuid.h"
#include "TargetLearningTable.h"

#include <atomic>
#include <mutex>
#include <random>
#include <set>
#include <unordered_map>

class Player;
class PlayerbotAI;
class Unit;

class BotTargetLearning
{
public:
    static BotTargetLearning& instance();

    // Reads Playerbots.Learning.* from the loaded config (startup and .reload config).
    void LoadConfig();

    // Playerbots.Learning.Enable. When false the normal rules run and the table is not read.
    bool IsEnabled() const { return enabled_.load(std::memory_order_relaxed); }

    // Called from DpsTargetValue::Calculate after the raid-icon (RTI) check.
    // Records threat pulls for the running fight and, when there are at least
    // two valid enemies and the bot is an eligible DPS bot, returns the policy
    // to use for this situation in this fight. Returns POLICY_DEFAULT otherwise.
    BotLearning::TargetPolicy ChoosePolicy(PlayerbotAI* botAI, Player* bot, GuidSet const& exclusions);

    // Script hooks
    void OnEnterCombat(Player* player);
    void OnLeaveCombat(Player* player);
    void OnPlayerDied(Player* player);
    void Update(uint32 diff);
    void Shutdown();

private:
    BotTargetLearning();

    struct Fight
    {
        uint64 startMs = 0;
        uint64 endMs = 0;              // 0 while the fight is running
        uint64 deathKey = 0;           // group (or solo player) key at fight start
        uint32 deathBase = 0;          // death counter for deathKey at fight start
        uint32 maxEnemies = 0;
        bool ranged = false;
        std::array<int8, BotLearning::SITUATION_COUNT> choice;  // -1 = not chosen yet this fight
        std::set<uint64> pulled;       // enemies that turned on the bot while a tank was alive

        Fight() { choice.fill(-1); }
    };

    bool IsEligible(PlayerbotAI* botAI, Player* bot) const;
    static uint64 DeathKeyFor(Player* player);
    Fight& StartFightLocked(Player* bot, uint64 now);
    void FinishFightLocked(uint64 botGuid, Fight const& fight);
    void EnsureLoaded();
    void Save(bool sync);

    // config
    std::atomic<bool> enabled_{false};
    std::atomic<bool> frozen_{false};
    double epsilon_ = 0.10;
    uint32 minSamples_ = 5;
    BotLearning::ScoreWeights weights_;
    uint32 saveIntervalMs_ = 300 * 1000;
    bool groupOnly_ = true;
    uint32 minFightMs_ = 3 * 1000;
    uint32 maxFightMs_ = 300 * 1000;
    uint32 combatGraceMs_ = 2000;
    bool logDecisions_ = false;

    // state, guarded by mutex_
    mutable std::mutex mutex_;
    BotLearning::TargetLearningTable table_;
    std::unordered_map<uint64, Fight> fights_;     // key: bot raw guid
    std::unordered_map<uint64, uint32> deaths_;    // key: DeathKeyFor()
    std::mt19937 rng_;
    bool loaded_ = false;
    uint32 saveTimer_ = 0;
    uint32 sweepTimer_ = 0;
};

#endif
