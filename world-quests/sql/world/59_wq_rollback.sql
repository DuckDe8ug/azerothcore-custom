-- 59_wq_rollback.sql (world DB). Removes everything mod-world-quests added to the world DB.
DELETE FROM creature   WHERE id1 IN (900020, 900021);
DELETE FROM gameobject WHERE id = 900020;
DELETE FROM creature_queststarter   WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM creature_questender     WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM gameobject_queststarter WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM gameobject_questender   WHERE quest BETWEEN 911100 AND 911399 OR id = 900020;
DELETE FROM quest_template          WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_template_addon    WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_offer_reward      WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM quest_request_items     WHERE ID BETWEEN 911100 AND 911399;
DELETE FROM creature_template       WHERE entry IN (900020, 900021) OR entry BETWEEN 900050 AND 900059;
DELETE FROM creature_template_model WHERE CreatureID IN (900020, 900021) OR CreatureID BETWEEN 900050 AND 900059;
DELETE FROM gameobject_template     WHERE entry = 900020;
DELETE FROM npc_text                WHERE ID BETWEEN 900020 AND 900022;
DELETE FROM item_template           WHERE entry = 99100;
DELETE FROM item_dbc                WHERE ID = 99100;
DROP TABLE IF EXISTS wq_quest_pool, wq_emissary, wq_reward_pool, wq_defend_event;
