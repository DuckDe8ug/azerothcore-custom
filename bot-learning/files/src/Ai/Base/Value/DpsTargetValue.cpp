/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DpsTargetValue.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Strategy.h"
#include "BotTargetLearning.h"  // bot-learning

class FindMaxThreatGapTargetStrategy : public FindTargetStrategy
{
public:
    FindMaxThreatGapTargetStrategy(PlayerbotAI* botAI) : FindTargetStrategy(botAI), minThreat(0) {}

    void CheckAttacker(Unit* attacker, ThreatManager* threatMgr) override
    {
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        if (!result || CalcThreatGap(attacker, threatMgr) > CalcThreatGap(result, &result->GetThreatMgr()))
            result = attacker;
    }
    float CalcThreatGap(Unit* attacker, ThreatManager* threatMgr)
    {
        Unit* victim = attacker->GetVictim();
        return threatMgr->GetThreat(victim) - threatMgr->GetThreat(attacker);
    }

protected:
    float minThreat;
};

// caster
class CasterFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    CasterFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
        result = nullptr;
    }

    void CheckAttacker(Unit* attacker, ThreatManager* /*threatMgr*/) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        // [5-30] > (5-0] > (20-inf)
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
            return new_level > old_level;

        int32_t level = new_level;
        if (level % 10 == 2 || level % 10 == 0)
            return new_time < old_time;
        // dont switch targets when all of them with low health
        Unit* currentTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (currentTarget == new_unit)
            return true;

        if (currentTarget == old_unit)
            return false;

        return new_time > old_time;
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float time = unit->GetHealth() / dps_;
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        if (time >= 5 && time <= 30)
            return level + 2;

        if (time > 30)
            return level;

        return level + 1;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

// General
class GeneralFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    GeneralFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
    }

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
        {
            return new_level > old_level;
        }
        // attack enemy in range and with lowest health
        int level = new_level;
        if (level == 10)
            return new_time < old_time;

        // all targets are far away, choose the closest one
        return botAI->GetBot()->GetDistance(new_unit) < botAI->GetBot()->GetDistance(old_unit);
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        return level;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

// combo
class ComboFindTargetSmartStrategy : public FindTargetStrategy
{
public:
    ComboFindTargetSmartStrategy(PlayerbotAI* botAI, float dps)
        : FindTargetStrategy(botAI), dps_(dps), targetExpectedLifeTime(1000000)
    {
    }

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }
        float expectedLifeTime = attacker->GetHealth() / dps_;
        // Unit* victim = attacker->GetVictim();
        if (!result || IsBetter(attacker, result))
        {
            targetExpectedLifeTime = expectedLifeTime;
            result = attacker;
        }
    }
    bool IsBetter(Unit* new_unit, Unit* old_unit)
    {
        float new_time = new_unit->GetHealth() / dps_;
        float old_time = old_unit->GetHealth() / dps_;
        // [5-20] > (5-0] > (20-inf)
        int new_level = GetIntervalLevel(new_unit);
        int old_level = GetIntervalLevel(old_unit);
        if (new_level != old_level)
            return new_level > old_level;

        // attack enemy in range and with lowest health
        int level = new_level;
        Player* bot = botAI->GetBot();
        if (level == 10)
        {
            Unit* combo_unit = bot->GetComboTarget();
            if (new_unit == combo_unit)
                return true;

            return new_time < old_time;
        }
        // all targets are far away, choose the closest one
        return bot->GetDistance(new_unit) < bot->GetDistance(old_unit);
    }
    int32_t GetIntervalLevel(Unit* unit)
    {
        float dis = unit->GetDistance(botAI->GetBot());
        float attackRange = PlayerbotAI::IsRanged(botAI->GetBot()) ? sPlayerbotAIConfig.SpellDistance
                                                                   : sPlayerbotAIConfig.MeleeDistance;
        attackRange += 5.0f;
        int level = dis < attackRange ? 10 : 0;
        return level;
    }

protected:
    float dps_;
    float targetExpectedLifeTime;
};

// ---------------------------------------------------------------------------
// bot-learning: alternative DPS target policies the learner can choose from.
// They keep the same guards as the existing strategies: dead units are
// skipped, the moon-marked (crowd control) target is skipped, and a
// high-priority target (skull icon or "prioritized targets") always wins.
// ---------------------------------------------------------------------------
class LearnedPolicyTargetStrategy : public FindTargetStrategy
{
public:
    LearnedPolicyTargetStrategy(PlayerbotAI* botAI) : FindTargetStrategy(botAI) {}

    void CheckAttacker(Unit* attacker, ThreatManager* /*threatMgr*/) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }
        if (!attacker->IsAlive())
            return;

        if (foundHighPriority)
            return;

        if (IsHighPriority(attacker))
        {
            result = attacker;
            foundHighPriority = true;
            return;
        }

        if (!result || IsBetter(attacker, result))
            result = attacker;
    }

protected:
    virtual bool IsBetter(Unit* newUnit, Unit* oldUnit) = 0;

    bool Closer(Unit* newUnit, Unit* oldUnit)
    {
        Player* bot = botAI->GetBot();
        return bot->GetDistance(newUnit) < bot->GetDistance(oldUnit);
    }
};

// Policy 1: lowest current health (fastest kill). Ties go to the nearer enemy.
class LearnedLowestHealthTargetStrategy : public LearnedPolicyTargetStrategy
{
public:
    LearnedLowestHealthTargetStrategy(PlayerbotAI* botAI) : LearnedPolicyTargetStrategy(botAI) {}

protected:
    bool IsBetter(Unit* newUnit, Unit* oldUnit) override
    {
        if (newUnit->GetHealth() != oldUnit->GetHealth())
            return newUnit->GetHealth() < oldUnit->GetHealth();
        return Closer(newUnit, oldUnit);
    }
};

// Policy 2: the enemy closest to killing someone. Enemies hitting a player who
// is not a tank come first, the one whose victim has the lowest health percent
// winning. When no enemy is on a non-tank, it falls back to the threat gap
// calculated by FindMaxThreatGapTargetStrategy above (largest gap wins).
class LearnedThreatGapTargetStrategy : public LearnedPolicyTargetStrategy
{
public:
    LearnedThreatGapTargetStrategy(PlayerbotAI* botAI) : LearnedPolicyTargetStrategy(botAI), gap(botAI) {}

protected:
    bool IsBetter(Unit* newUnit, Unit* oldUnit) override
    {
        float newVictimPct = VictimDangerPct(newUnit);
        float oldVictimPct = VictimDangerPct(oldUnit);
        if (newVictimPct != oldVictimPct)
            return newVictimPct < oldVictimPct;

        return gap.CalcThreatGap(newUnit, &newUnit->GetThreatMgr()) >
               gap.CalcThreatGap(oldUnit, &oldUnit->GetThreatMgr());
    }

    // Health percent of the victim when it is a non-tank player, otherwise 1000 (not dangerous).
    float VictimDangerPct(Unit* enemy)
    {
        Unit* victim = enemy->GetVictim();
        if (!victim || !victim->IsAlive())
            return 1000.0f;
        Player* victimPlayer = victim->ToPlayer();
        if (!victimPlayer || PlayerbotAI::IsTank(victimPlayer))
            return 1000.0f;
        return victim->GetHealthPct();
    }

private:
    FindMaxThreatGapTargetStrategy gap;
};

// Policy 3: nearest enemy.
class LearnedNearestTargetStrategy : public LearnedPolicyTargetStrategy
{
public:
    LearnedNearestTargetStrategy(PlayerbotAI* botAI) : LearnedPolicyTargetStrategy(botAI) {}

protected:
    bool IsBetter(Unit* newUnit, Unit* oldUnit) override { return Closer(newUnit, oldUnit); }
};
// --------------------------------------------------------------- end bot-learning

Unit* DpsTargetValue::Calculate()
{
    GuidSet const exclusions = GatherStrategyTargetExclusions(botAI, TargetValueExclusionType::DpsTarget);
    Unit* rti = RtiTargetValue::Calculate();
    if (rti && exclusions.find(rti->GetGUID()) == exclusions.end())
        return rti;

    float dps = AI_VALUE(float, "estimated group dps");

    // bot-learning: with 2+ enemies an eligible DPS bot may use a learned policy.
    // POLICY_DEFAULT (or the feature being off) falls through to the rules below.
    if (BotTargetLearning::instance().IsEnabled())
    {
        Unit* learned = nullptr;
        switch (BotTargetLearning::instance().ChoosePolicy(botAI, bot, exclusions))
        {
            case BotLearning::POLICY_LOWEST_HEALTH:
            {
                LearnedLowestHealthTargetStrategy strategy(botAI);
                learned = TargetValue::FindTarget(&strategy, exclusions);
                break;
            }
            case BotLearning::POLICY_THREAT_GAP:
            {
                LearnedThreatGapTargetStrategy strategy(botAI);
                learned = TargetValue::FindTarget(&strategy, exclusions);
                break;
            }
            case BotLearning::POLICY_NEAREST:
            {
                LearnedNearestTargetStrategy strategy(botAI);
                learned = TargetValue::FindTarget(&strategy, exclusions);
                break;
            }
            default:
                break;
        }
        if (learned)
            return learned;
    }

    if (botAI->GetNearGroupMemberCount() > 3)
    {
        if (PlayerbotAI::IsCaster(bot))
        {
            // Caster find target strategy avoids casting spells on enemies
            // with too low health to ensure the effectiveness of casting
            CasterFindTargetSmartStrategy strategy(botAI, dps);
            return TargetValue::FindTarget(&strategy, exclusions);
        }
        else if (PlayerbotAI::IsCombo(bot))
        {
            ComboFindTargetSmartStrategy strategy(botAI, dps);
            return TargetValue::FindTarget(&strategy, exclusions);
        }
    }
    GeneralFindTargetSmartStrategy strategy(botAI, dps);
    return TargetValue::FindTarget(&strategy, exclusions);
}

class FindMaxHpTargetStrategy : public FindTargetStrategy
{
public:
    FindMaxHpTargetStrategy(PlayerbotAI* botAI) : FindTargetStrategy(botAI), maxHealth(0) {}

    void CheckAttacker(Unit* attacker, ThreatManager*) override
    {
        if (Group* group = botAI->GetBot()->GetGroup())
        {
            ObjectGuid guid = group->GetTargetIcon(4);
            if (guid && attacker->GetGUID() == guid)
                return;
        }

        if (!result || result->GetHealth() < attacker->GetHealth())
            result = attacker;
    }

protected:
    float maxHealth;
};

Unit* DpsAoeTargetValue::Calculate()
{
    GuidSet const exclusions = GatherStrategyTargetExclusions(botAI, TargetValueExclusionType::DpsTarget);
    Unit* rti = RtiTargetValue::Calculate();
    if (rti && exclusions.find(rti->GetGUID()) == exclusions.end())
        return rti;

    FindMaxHpTargetStrategy strategy(botAI);
    return TargetValue::FindTarget(&strategy, exclusions);
}
