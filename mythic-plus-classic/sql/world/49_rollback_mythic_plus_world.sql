-- ROLLBACK (acore_world). Removes everything mod-mythic-plus-classic added to the world DB.
-- Characters still holding tier items / keystones will lose them on next login (item no longer exists) - delete them first if you care.
DELETE FROM `item_dbc`      WHERE `ID` IN (SELECT `entry` FROM `item_template` WHERE `entry` BETWEEN 1000000 AND 1999999 AND `description` LIKE 'Mythic+ Tier _ - item level %');
DELETE FROM `item_template` WHERE `entry` BETWEEN 1000000 AND 1999999 AND `description` LIKE 'Mythic+ Tier _ - item level %';
DELETE FROM `item_dbc`      WHERE `ID` IN (99000, 99001);
DELETE FROM `item_template` WHERE `entry` IN (99000, 99001);
DELETE FROM `spellitemenchantment_dbc` WHERE `ID` BETWEEN 4000 AND 4179;
DELETE FROM `creature`                WHERE `id1` IN (900010, 900011, 900012);
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (900010, 900011, 900012);
DELETE FROM `creature_template`       WHERE `entry` IN (900010, 900011, 900012);
DELETE FROM `npc_text` WHERE `ID` = 900010;
DROP TABLE IF EXISTS `mythic_plus_dungeons`, `mythic_plus_loot_pool`, `mythic_plus_affixes`, `mythic_plus_affix_rotation`, `mythic_plus_loot_tiers`, `mythic_plus_bonus_pool`, `mythic_plus_testkit`, `mythic_plus_upgrade_ladder`;
