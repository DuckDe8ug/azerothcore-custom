// Offline unit test for the bot-learning table, buckets, score and epsilon-greedy choice.
// Build: g++ -std=c++17 -O2 -Wall -Wextra -I../files/src/Ai/Learning test_learning_table.cpp -o test_learning_table
#include "TargetLearningTable.h"

#include <cmath>
#include <cstdio>
#include <random>

using namespace BotLearning;

static int failures = 0;
static int checks = 0;
#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        ++checks;                                                            \
        if (!(cond))                                                         \
        {                                                                    \
            ++failures;                                                      \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                    \
    } while (0)

static bool Near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static void TestBuckets()
{
    CHECK(EnemyBucketFor(0) == -1);
    CHECK(EnemyBucketFor(1) == -1);
    CHECK(EnemyBucketFor(2) == 0);
    CHECK(EnemyBucketFor(3) == 1);
    CHECK(EnemyBucketFor(4) == 1);
    CHECK(EnemyBucketFor(5) == 2);
    CHECK(EnemyBucketFor(40) == 2);

    Situation s;
    CHECK(!Situation::Make(1, true, true, s));  // fewer than 2 enemies: learner does not act

    // every combination maps to a unique id in [0, 12) and round-trips
    bool seen[SITUATION_COUNT] = {};
    uint32_t counts[] = {2, 3, 5};
    for (uint32_t c : counts)
        for (int r = 0; r < 2; ++r)
            for (int a = 0; a < 2; ++a)
            {
                CHECK(Situation::Make(c, r, a, s));
                uint8_t id = s.Id();
                CHECK(id < SITUATION_COUNT);
                CHECK(!seen[id]);
                seen[id] = true;
                Situation back = Situation::FromId(id);
                CHECK(back.enemyBucket == s.enemyBucket && back.ranged == s.ranged && back.targetAlive == s.targetAlive);
            }
    CHECK(SITUATION_COUNT == 12);
}

static void TestUpdateAverage()
{
    TargetLearningTable t;
    CHECK(!t.IsDirty());
    t.Update(3, POLICY_NEAREST, -10.0);
    t.Update(3, POLICY_NEAREST, -20.0);
    t.Update(3, POLICY_NEAREST, -30.0);
    CHECK(t.Get(3, POLICY_NEAREST).uses == 3);
    CHECK(Near(t.Get(3, POLICY_NEAREST).avgScore, -20.0));
    CHECK(t.IsDirty());
    t.ClearDirty();
    CHECK(!t.IsDirty());

    // out of range is ignored, table size fixed
    t.Update(SITUATION_COUNT, 0, 1.0);
    t.Update(0, POLICY_COUNT, 1.0);
    CHECK(!t.IsDirty());
    CHECK(t.Snapshot().size() == 1);

    // many updates do not grow the table
    for (int i = 0; i < 100000; ++i)
        t.Update(uint8_t(i % SITUATION_COUNT), uint8_t(i % POLICY_COUNT), -1.0);
    CHECK(t.Snapshot().size() <= size_t(SITUATION_COUNT) * POLICY_COUNT);
}

static void TestBestPolicy()
{
    TargetLearningTable t;
    // no data -> default rule
    CHECK(t.BestPolicy(0, 5) == POLICY_DEFAULT);

    // lowest-health better but under-sampled -> still default
    t.Set(0, POLICY_LOWEST_HEALTH, 4, -5.0);
    CHECK(t.BestPolicy(0, 5) == POLICY_DEFAULT);
    t.Set(0, POLICY_LOWEST_HEALTH, 5, -5.0);
    CHECK(t.BestPolicy(0, 5) == POLICY_LOWEST_HEALTH);

    // default sampled and better -> default
    t.Set(0, POLICY_DEFAULT, 10, -1.0);
    CHECK(t.BestPolicy(0, 5) == POLICY_DEFAULT);

    // tie keeps the lower number
    t.Set(0, POLICY_NEAREST, 10, -1.0);
    CHECK(t.BestPolicy(0, 5) == POLICY_DEFAULT);

    // situations are independent
    CHECK(t.BestPolicy(1, 5) == POLICY_DEFAULT);
    t.Set(1, POLICY_THREAT_GAP, 6, -2.0);
    t.Set(1, POLICY_DEFAULT, 6, -3.0);
    CHECK(t.BestPolicy(1, 5) == POLICY_THREAT_GAP);
}

static void TestEpsilonChoice()
{
    TargetLearningTable t;
    t.Set(2, POLICY_DEFAULT, 50, -10.0);
    t.Set(2, POLICY_LOWEST_HEALTH, 50, -4.0);  // greedy
    t.Set(2, POLICY_THREAT_GAP, 50, -8.0);
    t.Set(2, POLICY_NEAREST, 50, -9.0);

    std::mt19937 rng(12345);
    const int N = 200000;
    int counts[POLICY_COUNT] = {};
    for (int i = 0; i < N; ++i)
        ++counts[t.Choose(2, 0.10, 5, true, rng)];

    double greedyShare = double(counts[POLICY_LOWEST_HEALTH]) / N;
    std::printf("  epsilon 0.10 shares: default %.3f lowest %.3f threat %.3f nearest %.3f\n", double(counts[0]) / N,
                greedyShare, double(counts[2]) / N, double(counts[3]) / N);
    CHECK(greedyShare > 0.89 && greedyShare < 0.91);  // 1 - epsilon
    for (int p = 0; p < POLICY_COUNT; ++p)
        if (p != POLICY_LOWEST_HEALTH)
            CHECK(double(counts[p]) / N > 0.028 && double(counts[p]) / N < 0.039);  // epsilon / 3

    // frozen: never explores
    for (int i = 0; i < 10000; ++i)
        CHECK(t.Choose(2, 0.10, 5, false, rng) == POLICY_LOWEST_HEALTH);

    // epsilon 0: never explores
    for (int i = 0; i < 10000; ++i)
        CHECK(t.Choose(2, 0.0, 5, true, rng) == POLICY_LOWEST_HEALTH);

    // epsilon 1: always one of the others, never the greedy one
    for (int i = 0; i < 10000; ++i)
        CHECK(t.Choose(2, 1.0, 5, true, rng) != POLICY_LOWEST_HEALTH);
}

static void TestScore()
{
    ScoreWeights w;  // 1.0 / 30.0 / 5.0
    CHECK(Near(FightScore(20.0, 4, 0, 0, w), -5.0));
    CHECK(Near(FightScore(20.0, 4, 1, 0, w), -35.0));
    CHECK(Near(FightScore(20.0, 4, 0, 2, w), -15.0));
    CHECK(Near(FightScore(20.0, 0, 0, 0, w), -20.0));  // 0 enemies treated as 1
    CHECK(FightScore(10.0, 2, 0, 0, w) > FightScore(20.0, 2, 0, 0, w));  // faster is better
    CHECK(FightScore(10.0, 2, 0, 0, w) > FightScore(10.0, 2, 1, 0, w));  // fewer deaths better
    CHECK(FightScore(10.0, 2, 0, 0, w) > FightScore(10.0, 2, 0, 1, w));  // no pulls better
}

// End-to-end on a toy problem: the learner should find the policy whose fights
// score best, and the frozen table should then pick it every time.
static void TestLearnsToyProblem()
{
    TargetLearningTable t;
    std::mt19937 rng(7);
    double meanScore[POLICY_COUNT] = {-12.0, -9.0, -15.0, -11.0};  // lowest-health is truly best
    std::normal_distribution<double> noise(0.0, 3.0);
    uint8_t situation = 5;

    // seed every policy a few times (as exploration would over time)
    for (int round = 0; round < 3000; ++round)
    {
        uint8_t p = t.Choose(situation, 0.10, 5, true, rng);
        t.Update(situation, p, meanScore[p] + noise(rng));
    }
    std::printf("  toy problem uses: %u %u %u %u, best=%s\n", t.Get(situation, 0).uses, t.Get(situation, 1).uses,
                t.Get(situation, 2).uses, t.Get(situation, 3).uses, PolicyName(t.BestPolicy(situation, 5)));
    CHECK(t.BestPolicy(situation, 5) == POLICY_LOWEST_HEALTH);
    CHECK(t.Choose(situation, 0.10, 5, false, rng) == POLICY_LOWEST_HEALTH);
}

int main()
{
    TestBuckets();
    TestUpdateAverage();
    TestBestPolicy();
    TestEpsilonChoice();
    TestScore();
    TestLearnsToyProblem();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
