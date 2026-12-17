/*
 * bot-learning: self-learning DPS target choice for mod-playerbots.
 * Released under GNU GPL v2 (or later), same as mod-playerbots.
 *
 * This header is deliberately free of AzerothCore / playerbots includes so the
 * learning table, the bucket logic and the epsilon-greedy choice can be unit
 * tested offline (see bot-learning/tests/test_learning_table.cpp).
 */

#ifndef PLAYERBOTS_TARGETLEARNINGTABLE_H
#define PLAYERBOTS_TARGETLEARNINGTABLE_H

#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace BotLearning
{

// The target policies the learner chooses between. Values are stored in the
// database, so do not renumber them.
enum TargetPolicy : uint8_t
{
    POLICY_DEFAULT = 0,        // the existing hand-written playerbots rule, unchanged
    POLICY_LOWEST_HEALTH = 1,  // enemy with the lowest current health
    POLICY_THREAT_GAP = 2,     // enemy closest to killing someone (see DpsTargetValue.cpp)
    POLICY_NEAREST = 3,        // nearest enemy
    POLICY_COUNT = 4
};

inline char const* PolicyName(uint8_t policy)
{
    switch (policy)
    {
        case POLICY_DEFAULT:
            return "default";
        case POLICY_LOWEST_HEALTH:
            return "lowest-health";
        case POLICY_THREAT_GAP:
            return "threat-gap";
        case POLICY_NEAREST:
            return "nearest";
        default:
            return "unknown";
    }
}

// Coarse situation buckets: enemies (2, 3-4, 5+) x role (melee, ranged/caster)
// x current target alive (no, yes) = 12 situations.
constexpr uint8_t ENEMY_BUCKETS = 3;
constexpr uint8_t SITUATION_COUNT = ENEMY_BUCKETS * 2 * 2;

// Returns -1 when the learner must not act (fewer than 2 enemies).
inline int EnemyBucketFor(uint32_t enemies)
{
    if (enemies < 2)
        return -1;
    if (enemies == 2)
        return 0;
    if (enemies <= 4)
        return 1;
    return 2;
}

struct Situation
{
    uint8_t enemyBucket = 0;  // 0 = 2 enemies, 1 = 3-4, 2 = 5+
    uint8_t ranged = 0;       // 0 = melee, 1 = ranged/caster
    uint8_t targetAlive = 0;  // 0 = current target dead/none, 1 = alive

    uint8_t Id() const { return static_cast<uint8_t>(enemyBucket * 4 + ranged * 2 + targetAlive); }

    static Situation FromId(uint8_t id)
    {
        Situation s;
        s.enemyBucket = static_cast<uint8_t>(id / 4);
        s.ranged = static_cast<uint8_t>((id / 2) % 2);
        s.targetAlive = static_cast<uint8_t>(id % 2);
        return s;
    }

    // Returns false when there are fewer than 2 enemies.
    static bool Make(uint32_t enemies, bool ranged, bool targetAlive, Situation& out)
    {
        int bucket = EnemyBucketFor(enemies);
        if (bucket < 0)
            return false;
        out.enemyBucket = static_cast<uint8_t>(bucket);
        out.ranged = ranged ? 1 : 0;
        out.targetAlive = targetAlive ? 1 : 0;
        return true;
    }
};

struct Cell
{
    uint32_t uses = 0;
    double avgScore = 0.0;
};

struct Row
{
    uint8_t situation;
    uint8_t policy;
    Cell cell;
};

struct ScoreWeights
{
    double timeWeight = 1.0;        // per second of fight, divided by enemies in the fight
    double deathWeight = 30.0;      // per group death during the fight
    double threatPullWeight = 5.0;  // per enemy the bot pulled off the tank
};

// Higher is better. 0 is the best possible fight; everything else is negative.
inline double FightScore(double durationSeconds, uint32_t maxEnemies, uint32_t deaths, uint32_t threatPulls,
                         ScoreWeights const& w)
{
    double perEnemy = durationSeconds / static_cast<double>(maxEnemies ? maxEnemies : 1);
    return -(w.timeWeight * perEnemy) - (w.deathWeight * deaths) - (w.threatPullWeight * threatPulls);
}

class TargetLearningTable
{
public:
    Cell const& Get(uint8_t situation, uint8_t policy) const { return cells_[Index(situation, policy)]; }

    void Set(uint8_t situation, uint8_t policy, uint32_t uses, double avgScore)
    {
        if (situation >= SITUATION_COUNT || policy >= POLICY_COUNT)
            return;
        Cell& c = cells_[Index(situation, policy)];
        c.uses = uses;
        c.avgScore = avgScore;
    }

    // Incremental running average; the table never grows.
    void Update(uint8_t situation, uint8_t policy, double score)
    {
        if (situation >= SITUATION_COUNT || policy >= POLICY_COUNT)
            return;
        Cell& c = cells_[Index(situation, policy)];
        ++c.uses;
        c.avgScore += (score - c.avgScore) / static_cast<double>(c.uses);
        dirty_ = true;
    }

    // Best-scoring policy among those with at least minSamples uses. When no
    // policy has enough samples yet, the default rule is returned. Ties keep
    // the lower policy number, so the default rule wins ties.
    uint8_t BestPolicy(uint8_t situation, uint32_t minSamples) const
    {
        uint8_t best = POLICY_DEFAULT;
        bool found = false;
        double bestScore = 0.0;
        for (uint8_t p = 0; p < POLICY_COUNT; ++p)
        {
            Cell const& c = cells_[Index(situation, p)];
            if (c.uses < minSamples || c.uses == 0)
                continue;
            if (!found || c.avgScore > bestScore)
            {
                best = p;
                bestScore = c.avgScore;
                found = true;
            }
        }
        return best;
    }

    // Epsilon-greedy. When explore is false (frozen) this is pure greedy.
    template <class Rng>
    uint8_t Choose(uint8_t situation, double epsilon, uint32_t minSamples, bool explore, Rng& rng) const
    {
        uint8_t greedy = BestPolicy(situation, minSamples);
        if (!explore || epsilon <= 0.0)
            return greedy;

        std::uniform_real_distribution<double> roll(0.0, 1.0);
        if (roll(rng) >= epsilon)
            return greedy;

        // Try one of the other policies, uniformly.
        std::uniform_int_distribution<int> pick(0, POLICY_COUNT - 2);
        uint8_t other = static_cast<uint8_t>(pick(rng));
        if (other >= greedy)
            ++other;
        return other;
    }

    std::vector<Row> Snapshot() const
    {
        std::vector<Row> rows;
        for (uint8_t s = 0; s < SITUATION_COUNT; ++s)
            for (uint8_t p = 0; p < POLICY_COUNT; ++p)
            {
                Cell const& c = cells_[Index(s, p)];
                if (c.uses)
                    rows.push_back({s, p, c});
            }
        return rows;
    }

    bool IsDirty() const { return dirty_; }
    void ClearDirty() { dirty_ = false; }

private:
    static size_t Index(uint8_t situation, uint8_t policy) { return size_t(situation) * POLICY_COUNT + policy; }

    std::array<Cell, SITUATION_COUNT * POLICY_COUNT> cells_{};
    bool dirty_ = false;
};

}  // namespace BotLearning

#endif
