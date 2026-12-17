-- bot-learning: inspect the learned table (playerbots database)

-- 1. Every row, readable
SELECT situation,
       CASE enemy_bucket WHEN 0 THEN '2' WHEN 1 THEN '3-4' ELSE '5+' END AS enemies,
       IF(ranged, 'ranged/caster', 'melee')                              AS role,
       IF(target_alive, 'alive', 'dead/none')                            AS current_target,
       ELT(policy + 1, 'default', 'lowest-health', 'threat-gap', 'nearest') AS policy,
       uses,
       ROUND(avg_score, 2) AS avg_score,
       updated_at
FROM playerbots_learning_target
ORDER BY situation, avg_score DESC;

-- 2. What a frozen bot would pick per situation (best average among policies
--    with at least 5 uses; set the 5 to your Playerbots.Learning.MinSamples).
--    Situations missing here use the default rule.
SELECT t.situation,
       CASE t.enemy_bucket WHEN 0 THEN '2' WHEN 1 THEN '3-4' ELSE '5+' END AS enemies,
       IF(t.ranged, 'ranged/caster', 'melee') AS role,
       IF(t.target_alive, 'alive', 'dead/none') AS current_target,
       ELT(t.policy + 1, 'default', 'lowest-health', 'threat-gap', 'nearest') AS best_policy,
       t.uses, ROUND(t.avg_score, 2) AS avg_score
FROM playerbots_learning_target t
WHERE t.uses >= 5
  AND t.avg_score = (SELECT MAX(x.avg_score) FROM playerbots_learning_target x
                     WHERE x.situation = t.situation AND x.uses >= 5)
ORDER BY t.situation;

-- 3. Totals per policy
SELECT ELT(policy + 1, 'default', 'lowest-health', 'threat-gap', 'nearest') AS policy,
       SUM(uses) AS uses,
       ROUND(SUM(uses * avg_score) / NULLIF(SUM(uses), 0), 2) AS weighted_avg_score
FROM playerbots_learning_target
GROUP BY policy
ORDER BY policy;
