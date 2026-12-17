/*
 * bot-learning: self-learning DPS target choice for mod-playerbots.
 * Released under GNU GPL v2 (or later), same as mod-playerbots.
 */

#include "BotTargetLearning.h"

#include "Config.h"
#include "GameTime.h"
#include "Group.h"
#include "Log.h"
#include "Player.h"
#include "PlayerScript.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PlayerbotsDatabase.h"
#include "ScriptMgr.h"
#include "WorldScript.h"

#include <algorithm>
#include <sstream>

using namespace BotLearning;

namespace
{
char const* const TABLE_NAME = "playerbots_learning_target";

uint64 NowMs() { return static_cast<uint64>(GameTime::GetGameTimeMS().count()); }

bool GroupHasOtherLivingTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot))
            continue;
        if (PlayerbotAI::IsTank(member))
            return true;
    }
    return false;
}
}  // namespace

BotTargetLearning& BotTargetLearning::instance()
{
    static BotTargetLearning inst;
    return inst;
}

BotTargetLearning::BotTargetLearning() : rng_(std::random_device{}()) {}

void BotTargetLearning::LoadConfig()
{
    std::lock_guard<std::mutex> lock(mutex_);
    bool enabled = sConfigMgr->GetOption<bool>("Playerbots.Learning.Enable", false, false);
    bool frozen = sConfigMgr->GetOption<bool>("Playerbots.Learning.Freeze", false, false);
    epsilon_ = std::clamp(sConfigMgr->GetOption<float>("Playerbots.Learning.Epsilon", 0.10f, false), 0.0f, 1.0f);
    minSamples_ = std::max<uint32>(1, sConfigMgr->GetOption<uint32>("Playerbots.Learning.MinSamples", 5, false));
    weights_.timeWeight = sConfigMgr->GetOption<float>("Playerbots.Learning.TimeWeight", 1.0f, false);
    weights_.deathWeight = sConfigMgr->GetOption<float>("Playerbots.Learning.DeathWeight", 30.0f, false);
    weights_.threatPullWeight = sConfigMgr->GetOption<float>("Playerbots.Learning.ThreatPullWeight", 5.0f, false);
    saveIntervalMs_ =
        std::max<uint32>(30, sConfigMgr->GetOption<uint32>("Playerbots.Learning.SaveIntervalSeconds", 300, false)) *
        1000;
    groupOnly_ = sConfigMgr->GetOption<bool>("Playerbots.Learning.GroupOnly", true, false);
    minFightMs_ = sConfigMgr->GetOption<uint32>("Playerbots.Learning.MinFightSeconds", 3, false) * 1000;
    maxFightMs_ = sConfigMgr->GetOption<uint32>("Playerbots.Learning.MaxFightSeconds", 300, false) * 1000;
    combatGraceMs_ = sConfigMgr->GetOption<uint32>("Playerbots.Learning.CombatGraceMs", 2000, false);
    logDecisions_ = sConfigMgr->GetOption<bool>("Playerbots.Learning.LogDecisions", false, false);

    if (!enabled)
        fights_.clear();  // drop half-recorded fights; nothing is learned while off

    enabled_.store(enabled, std::memory_order_relaxed);
    frozen_.store(frozen, std::memory_order_relaxed);

    LOG_INFO("server.loading", "bot-learning: target learning {}{} (epsilon {:.2f}, min samples {})",
             enabled ? "ON" : "OFF", enabled && frozen ? ", FROZEN" : "", epsilon_, minSamples_);
}

bool BotTargetLearning::IsEligible(PlayerbotAI* botAI, Player* bot) const
{
    if (!botAI || !bot || IsRealPlayer(bot))
        return false;
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
        return false;
    if (bot->InBattleground() || bot->InArena())
        return false;
    if (groupOnly_ && !bot->GetGroup())
        return false;
    return true;
}

uint64 BotTargetLearning::DeathKeyFor(Player* player)
{
    if (Group* group = player->GetGroup())
        return (uint64(1) << 63) | group->GetGUID().GetCounter();
    return player->GetGUID().GetRawValue();
}

BotTargetLearning::Fight& BotTargetLearning::StartFightLocked(Player* bot, uint64 now)
{
    Fight& fight = fights_[bot->GetGUID().GetRawValue()];
    fight = Fight();
    fight.startMs = now;
    fight.deathKey = DeathKeyFor(bot);
    fight.deathBase = deaths_[fight.deathKey];
    fight.ranged = PlayerbotAI::IsRanged(bot);
    return fight;
}

TargetPolicy BotTargetLearning::ChoosePolicy(PlayerbotAI* botAI, Player* bot, GuidSet const& exclusions)
{
    if (!IsEnabled() || !IsEligible(botAI, bot))
        return POLICY_DEFAULT;

    AiObjectContext* context = botAI->GetAiObjectContext();
    GuidVector const attackers = context->GetValue<GuidVector>("attackers")->Get();

    uint32 enemies = 0;
    std::vector<uint64> onBot;
    for (ObjectGuid const guid : attackers)
    {
        if (exclusions.find(guid) != exclusions.end())
            continue;
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;
        ++enemies;
        if (unit->GetVictim() == bot)
            onBot.push_back(guid.GetRawValue());
    }

    bool tankAlive = !onBot.empty() && GroupHasOtherLivingTank(bot);
    Unit* currentTarget = context->GetValue<Unit*>("current target")->Get();
    bool targetAlive = currentTarget && currentTarget->IsAlive();

    uint64 now = NowMs();
    std::lock_guard<std::mutex> lock(mutex_);

    auto itr = fights_.find(bot->GetGUID().GetRawValue());
    Fight& fight = (itr == fights_.end()) ? StartFightLocked(bot, now) : itr->second;
    if (fight.endMs)
        fight.endMs = 0;  // back in combat within the grace window: same fight

    fight.maxEnemies = std::max(fight.maxEnemies, enemies);
    if (tankAlive)
        fight.pulled.insert(onBot.begin(), onBot.end());

    Situation situation;
    if (!Situation::Make(enemies, fight.ranged, targetAlive, situation))
        return POLICY_DEFAULT;

    uint8 id = situation.Id();
    if (fight.choice[id] < 0)
    {
        bool explore = !frozen_.load(std::memory_order_relaxed);
        uint8 policy = table_.Choose(id, epsilon_, minSamples_, explore, rng_);
        fight.choice[id] = static_cast<int8>(policy);
        if (logDecisions_)
            LOG_INFO("playerbots", "bot-learning: {} situation {} (enemies bucket {}, {}, target {}) -> {}",
                     bot->GetName(), id, situation.enemyBucket, situation.ranged ? "ranged" : "melee",
                     situation.targetAlive ? "alive" : "dead", PolicyName(policy));
    }
    return static_cast<TargetPolicy>(fight.choice[id]);
}

void BotTargetLearning::OnEnterCombat(Player* player)
{
    if (!IsEnabled())
        return;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
    if (!IsEligible(botAI, player))
        return;

    uint64 now = NowMs();
    std::lock_guard<std::mutex> lock(mutex_);
    auto itr = fights_.find(player->GetGUID().GetRawValue());
    if (itr != fights_.end())
    {
        if (itr->second.endMs && now - itr->second.endMs <= combatGraceMs_)
        {
            itr->second.endMs = 0;  // chain pull: keep it as one fight
            return;
        }
        if (!itr->second.endMs)
            return;  // already running
        FinishFightLocked(itr->first, itr->second);
        fights_.erase(itr);
    }
    StartFightLocked(player, now);
}

void BotTargetLearning::OnLeaveCombat(Player* player)
{
    if (!IsEnabled())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto itr = fights_.find(player->GetGUID().GetRawValue());
    if (itr != fights_.end() && !itr->second.endMs)
        itr->second.endMs = NowMs();
}

void BotTargetLearning::OnPlayerDied(Player* player)
{
    if (!IsEnabled())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    ++deaths_[DeathKeyFor(player)];
}

void BotTargetLearning::FinishFightLocked(uint64 botGuid, Fight const& fight)
{
    bool anyChoice = std::any_of(fight.choice.begin(), fight.choice.end(), [](int8 c) { return c >= 0; });
    if (!anyChoice || !fight.endMs || fight.endMs < fight.startMs)
        return;

    uint64 durationMs = fight.endMs - fight.startMs;
    if (durationMs < minFightMs_ || durationMs > maxFightMs_)
        return;

    uint32 deaths = 0;
    auto d = deaths_.find(fight.deathKey);
    if (d != deaths_.end() && d->second >= fight.deathBase)
        deaths = d->second - fight.deathBase;

    double score = FightScore(durationMs / 1000.0, fight.maxEnemies, deaths, uint32(fight.pulled.size()), weights_);

    bool learn = !frozen_.load(std::memory_order_relaxed);
    if (learn)
        for (uint8 s = 0; s < SITUATION_COUNT; ++s)
            if (fight.choice[s] >= 0)
                table_.Update(s, uint8(fight.choice[s]), score);

    if (logDecisions_)
        LOG_INFO("playerbots", "bot-learning: fight end bot {} {:.1f}s enemies {} deaths {} pulls {} score {:.2f}{}",
                 botGuid, durationMs / 1000.0, fight.maxEnemies, deaths, fight.pulled.size(), score,
                 learn ? "" : " (frozen, not learned)");
}

void BotTargetLearning::EnsureLoaded()
{
    if (loaded_)
        return;
    loaded_ = true;

    PlayerbotsDatabase.DirectExecute(
        "CREATE TABLE IF NOT EXISTS `playerbots_learning_target` ("
        "`situation` TINYINT UNSIGNED NOT NULL, "
        "`enemy_bucket` TINYINT UNSIGNED NOT NULL, "
        "`ranged` TINYINT UNSIGNED NOT NULL, "
        "`target_alive` TINYINT UNSIGNED NOT NULL, "
        "`policy` TINYINT UNSIGNED NOT NULL, "
        "`uses` INT UNSIGNED NOT NULL DEFAULT 0, "
        "`avg_score` DOUBLE NOT NULL DEFAULT 0, "
        "`updated_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP, "
        "PRIMARY KEY (`situation`, `policy`)) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

    uint32 rows = 0;
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT situation, policy, uses, avg_score FROM playerbots_learning_target"))
    {
        std::lock_guard<std::mutex> lock(mutex_);
        do
        {
            Field* f = result->Fetch();
            table_.Set(f[0].Get<uint8>(), f[1].Get<uint8>(), f[2].Get<uint32>(), f[3].Get<double>());
            ++rows;
        } while (result->NextRow());
        table_.ClearDirty();
    }
    LOG_INFO("playerbots", "bot-learning: loaded {} learned rows from {}", rows, TABLE_NAME);
}

void BotTargetLearning::Save(bool sync)
{
    std::vector<Row> rows;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!loaded_ || !table_.IsDirty())
            return;
        rows = table_.Snapshot();
        table_.ClearDirty();
    }
    if (rows.empty())
        return;

    std::ostringstream sql;
    sql.imbue(std::locale::classic());
    sql.precision(17);
    sql << "REPLACE INTO playerbots_learning_target "
           "(situation, enemy_bucket, ranged, target_alive, policy, uses, avg_score) VALUES ";
    for (size_t i = 0; i < rows.size(); ++i)
    {
        Situation s = Situation::FromId(rows[i].situation);
        sql << (i ? "," : "") << "(" << uint32(rows[i].situation) << "," << uint32(s.enemyBucket) << ","
            << uint32(s.ranged) << "," << uint32(s.targetAlive) << "," << uint32(rows[i].policy) << ","
            << rows[i].cell.uses << "," << rows[i].cell.avgScore << ")";
    }

    if (sync)
        PlayerbotsDatabase.DirectExecute(sql.str());
    else
        PlayerbotsDatabase.Execute(sql.str());
    LOG_DEBUG("playerbots", "bot-learning: saved {} rows", rows.size());
}

void BotTargetLearning::Update(uint32 diff)
{
    if (!IsEnabled())
        return;

    EnsureLoaded();

    sweepTimer_ += diff;
    if (sweepTimer_ >= 1000)
    {
        sweepTimer_ = 0;
        uint64 now = NowMs();
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto itr = fights_.begin(); itr != fights_.end();)
        {
            Fight const& fight = itr->second;
            if (fight.endMs && now - fight.endMs >= combatGraceMs_)
            {
                FinishFightLocked(itr->first, fight);
                itr = fights_.erase(itr);
            }
            else if (!fight.endMs && now - fight.startMs > uint64(maxFightMs_) * 2)
                itr = fights_.erase(itr);  // bot logged out or never left combat: drop, learn nothing
            else
                ++itr;
        }
    }

    saveTimer_ += diff;
    if (saveTimer_ >= saveIntervalMs_)
    {
        saveTimer_ = 0;
        Save(false);
    }
}

void BotTargetLearning::Shutdown() { Save(true); }

// ---------------------------------------------------------------------------
// Scripts
// ---------------------------------------------------------------------------

class BotLearningWorldScript : public WorldScript
{
public:
    BotLearningWorldScript()
        : WorldScript("BotLearningWorldScript",
                      {WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP, WORLDHOOK_ON_UPDATE, WORLDHOOK_ON_SHUTDOWN})
    {
    }

    void OnAfterConfigLoad(bool /*reload*/) override { BotTargetLearning::instance().LoadConfig(); }
    void OnStartup() override { BotTargetLearning::instance().LoadConfig(); }
    void OnUpdate(uint32 diff) override { BotTargetLearning::instance().Update(diff); }
    void OnShutdown() override { BotTargetLearning::instance().Shutdown(); }
};

class BotLearningPlayerScript : public PlayerScript
{
public:
    BotLearningPlayerScript()
        : PlayerScript("BotLearningPlayerScript", {PLAYERHOOK_ON_PLAYER_JUST_DIED, PLAYERHOOK_ON_PLAYER_ENTER_COMBAT,
                                                   PLAYERHOOK_ON_PLAYER_LEAVE_COMBAT})
    {
    }

    void OnPlayerJustDied(Player* player) override { BotTargetLearning::instance().OnPlayerDied(player); }
    void OnPlayerEnterCombat(Player* player, Unit* /*enemy*/) override
    {
        BotTargetLearning::instance().OnEnterCombat(player);
    }
    void OnPlayerLeaveCombat(Player* player) override { BotTargetLearning::instance().OnLeaveCombat(player); }
};

void AddBotLearningScripts()
{
    new BotLearningWorldScript();
    new BotLearningPlayerScript();
}
