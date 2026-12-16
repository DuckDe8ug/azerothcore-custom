-- 53_wq_generate_quests.sql (world DB). Builds the real quest_template rows from wq_quest_pool + wq_emissary.
-- Re-run after every edit of the pool, then restart the worldserver (quest_template is read at startup).
-- Touches ONLY quest IDs 911100-911399 and the Bounty Board relations (creature 900020 / gameobject 900020).

DELETE FROM quest_template          WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_template_addon    WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_offer_reward      WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_request_items     WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM creature_queststarter   WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM creature_questender     WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM gameobject_queststarter WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM gameobject_questender   WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;

-- Flags: 4096 DAILY + 8 SHARABLE. Emissaries: 32768 WEEKLY + 8 SHARABLE.
INSERT INTO quest_template (ID, QuestType, QuestLevel, MinLevel, QuestSortID, QuestInfoID, SuggestedGroupNum, RewardXPDifficulty, RewardMoney, Flags,
  RewardItem1, RewardAmount1, AllowableRaces, LogTitle, LogDescription, QuestDescription, AreaDescription, QuestCompletionLog,
  RequiredNpcOrGo1, RequiredNpcOrGoCount1, RequiredItemId1, RequiredItemCount1, ObjectiveText1, VerifiedBuild)
SELECT p.quest_id, 2,
  CASE p.era WHEN 0 THEN 60 WHEN 1 THEN 70 ELSE 80 END,
  p.min_level, p.zone_id, 0, p.suggested_group, 5, p.reward_gold * 10000, 4096 | 8,
  IF(p.reward_marks > 0, 99100, 0), p.reward_marks, 0,
  CONCAT('World Quest: ', p.title),
  COALESCE(NULLIF(p.objective, ''), p.title),
  COALESCE(NULLIF(p.details, ''), CONCAT('A bounty has been posted for ', p.zone_name, '.')),
  '',
  'The bounty is paid as soon as the objective is done. You can also turn it in at any Bounty Board.',
  CASE p.type WHEN 'kill' THEN CAST(SUBSTRING_INDEX(p.target_entries, ',', 1) AS UNSIGNED)
              WHEN 'camp' THEN CAST(SUBSTRING_INDEX(p.target_entries, ',', 1) AS UNSIGNED) ELSE 0 END,
  CASE p.type WHEN 'kill' THEN 1 WHEN 'camp' THEN GREATEST(p.target_count, 1) ELSE 0 END,
  IF(p.type = 'collect', p.item_entry, 0),
  IF(p.type = 'collect', GREATEST(p.item_count, 1), 0),
  IF(p.type = 'camp', p.objective_label, ''),
  12340
FROM wq_quest_pool p
WHERE p.enabled = 1 AND p.quest_id BETWEEN 911100 AND 911299;

INSERT INTO quest_template (ID, QuestType, QuestLevel, MinLevel, QuestSortID, QuestInfoID, SuggestedGroupNum, RewardXPDifficulty, RewardMoney, Flags,
  RewardItem1, RewardAmount1, AllowableRaces, LogTitle, LogDescription, QuestDescription, AreaDescription, QuestCompletionLog,
  RequiredNpcOrGo1, RequiredNpcOrGoCount1, RequiredItemId1, RequiredItemCount1, ObjectiveText1, VerifiedBuild)
SELECT e.quest_id, 2,
  CASE e.era WHEN 0 THEN 60 WHEN 1 THEN 70 ELSE 80 END,
  e.min_level, 0, 0, 0, 7, e.reward_gold * 10000, 32768 | 8,
  IF(e.reward_marks > 0, 99100, 0), e.reward_marks, 0,
  e.title,
  CONCAT('Complete ', e.required, ' world quests in ', e.zones_text, ' this week.'),
  CONCAT('This week the Emissary is paying for work in ', e.zones_text, ', $n. Finish ', e.required, ' world quests there and the reward is yours - usually with a Mythic Keystone on top.'),
  '',
  'Paid automatically when the fourth bounty is done, or at any Bounty Board.',
  e.credit_entry, GREATEST(e.required, 1), 0, 0,
  CONCAT('World quests completed'),
  12340
FROM wq_emissary e
WHERE e.enabled = 1 AND e.quest_id BETWEEN 911300 AND 911309;

-- SpecialFlags: 1 repeatable, +2 "exploration/event" (defend quests are completed by the module)
INSERT INTO quest_template_addon (ID, SpecialFlags)
SELECT p.quest_id, IF(p.type = 'defend', 3, 1) FROM wq_quest_pool p WHERE p.enabled = 1 AND p.quest_id BETWEEN 911100 AND 911299
UNION ALL
SELECT e.quest_id, 1 FROM wq_emissary e WHERE e.enabled = 1 AND e.quest_id BETWEEN 911300 AND 911309;

INSERT INTO quest_request_items (ID, EmoteOnComplete, EmoteOnIncomplete, CompletionText, VerifiedBuild)
SELECT ID, 1, 1, 'Is the job done?', 12340 FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
INSERT INTO quest_offer_reward (ID, Emote1, RewardText, VerifiedBuild)
SELECT ID, 4, 'Good work, $n. The bounty is yours.', 12340 FROM quest_template WHERE ID BETWEEN 911100 AND 911399;

-- Every pool quest hangs on every board; the module hides everything that is not on today's list.
INSERT INTO creature_queststarter (id, quest)   SELECT 900020, ID FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
INSERT INTO creature_questender (id, quest)     SELECT 900020, ID FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
INSERT INTO gameobject_queststarter (id, quest) SELECT 900020, ID FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
INSERT INTO gameobject_questender (id, quest)   SELECT 900020, ID FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
