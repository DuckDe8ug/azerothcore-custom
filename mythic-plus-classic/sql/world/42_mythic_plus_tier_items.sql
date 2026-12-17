-- mod-mythic-plus-classic : generates the higher-item-level copies of every item in mythic_plus_loot_pool
-- Entry of a copy = 1000000 + base_entry * 10 + tier   (e.g. 18717 tier 3 -> 1187173)
-- Built from YOUR live item_template, so mod-individual-progression / your own edits are respected.
-- Re-run this file after changing mythic_plus_loot_pool, mythic_plus_loot_tiers or the base items.
-- Import into acore_world after 40_ and 41_. Requires the core to be restarted (item_template is cached).

DELETE FROM `item_dbc`      WHERE `ID`    BETWEEN 1000000 AND 1999999 AND `ID` <> 0 AND `ID` IN (SELECT `entry` FROM `item_template` WHERE `entry` BETWEEN 1000000 AND 1999999 AND `description` LIKE 'Mythic+ Tier _ - item level %');
DELETE FROM `item_template` WHERE `entry` BETWEEN 1000000 AND 1999999 AND `description` LIKE 'Mythic+ Tier _ - item level %';

DROP TEMPORARY TABLE IF EXISTS `tmp_mp_extra`;
CREATE TEMPORARY TABLE `tmp_mp_extra` AS
  SELECT `base_entry`, MAX(`extra1_type`) AS e1t, MAX(`extra1_value`) AS e1v, MAX(`extra2_type`) AS e2t, MAX(`extra2_value`) AS e2v
  FROM `mythic_plus_loot_pool` GROUP BY `base_entry`;

DROP TEMPORARY TABLE IF EXISTS `tmp_mp_items`;
CREATE TEMPORARY TABLE `tmp_mp_items` LIKE `item_template`;

-- ---------------- tier 1 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 1);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 1 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 1
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 1
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 1
  SET i.`description` = CONCAT('Mythic+ Tier ', 1, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 1 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 2 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 2);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 2 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 2
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 2
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 2
  SET i.`description` = CONCAT('Mythic+ Tier ', 2, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 2 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 3 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 3);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 3 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 3
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 3
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 3
  SET i.`description` = CONCAT('Mythic+ Tier ', 3, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 3 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 4 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 4);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 4 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 4
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 4
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 4
  SET i.`description` = CONCAT('Mythic+ Tier ', 4, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 4 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 5 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 5);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 5 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 5
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 5
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 5
  SET i.`description` = CONCAT('Mythic+ Tier ', 5, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 5 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 6 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 6);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 6 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 6
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 6
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 6
  SET i.`description` = CONCAT('Mythic+ Tier ', 6, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 6 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 7 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 7);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 7 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 7
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 7
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 7
  SET i.`description` = CONCAT('Mythic+ Tier ', 7, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 7 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 8 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 8);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 8 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 8
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 8
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 8
  SET i.`description` = CONCAT('Mythic+ Tier ', 8, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 8 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- ---------------- tier 9 ----------------
DELETE FROM `tmp_mp_items`;
INSERT INTO `tmp_mp_items` SELECT it.* FROM `item_template` it JOIN `tmp_mp_extra` x ON x.`base_entry` = it.`entry`
  WHERE EXISTS (SELECT 1 FROM `mythic_plus_loot_tiers` WHERE `tier` = 9);
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 9 SET
  i.`stat_value1` = ROUND(i.`stat_value1` * t.`stat_mult`), i.`stat_value2` = ROUND(i.`stat_value2` * t.`stat_mult`),
  i.`stat_value3` = ROUND(i.`stat_value3` * t.`stat_mult`), i.`stat_value4` = ROUND(i.`stat_value4` * t.`stat_mult`),
  i.`stat_value5` = ROUND(i.`stat_value5` * t.`stat_mult`), i.`stat_value6` = ROUND(i.`stat_value6` * t.`stat_mult`),
  i.`stat_value7` = ROUND(i.`stat_value7` * t.`stat_mult`), i.`stat_value8` = ROUND(i.`stat_value8` * t.`stat_mult`),
  i.`stat_value9` = ROUND(i.`stat_value9` * t.`stat_mult`), i.`stat_value10` = ROUND(i.`stat_value10` * t.`stat_mult`),
  i.`armor` = ROUND(i.`armor` * t.`stat_mult`), i.`block` = ROUND(i.`block` * t.`stat_mult`),
  i.`dmg_min1` = ROUND(i.`dmg_min1` * t.`stat_mult`), i.`dmg_max1` = ROUND(i.`dmg_max1` * t.`stat_mult`),
  i.`dmg_min2` = ROUND(i.`dmg_min2` * t.`stat_mult`), i.`dmg_max2` = ROUND(i.`dmg_max2` * t.`stat_mult`),
  i.`holy_res` = ROUND(i.`holy_res` * t.`stat_mult`), i.`fire_res` = ROUND(i.`fire_res` * t.`stat_mult`),
  i.`nature_res` = ROUND(i.`nature_res` * t.`stat_mult`), i.`frost_res` = ROUND(i.`frost_res` * t.`stat_mult`),
  i.`shadow_res` = ROUND(i.`shadow_res` * t.`stat_mult`), i.`arcane_res` = ROUND(i.`arcane_res` * t.`stat_mult`),
  i.`SellPrice` = ROUND(i.`SellPrice` * t.`stat_mult`), i.`BuyPrice` = ROUND(i.`BuyPrice` * t.`stat_mult`),
  i.`ItemLevel` = i.`ItemLevel` + t.`ilvl_add`;
-- equip-spell bonuses (spell power, attack power, hit...) cannot be scaled in place: the growth is added as a real stat in free slots 10 / 9
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 9
  SET i.`stat_type10` = x.e1t, i.`stat_value10` = ROUND(x.e1v * (t.`stat_mult` - 1))
  WHERE x.e1t > 0 AND i.`stat_type10` = 0 AND i.`stat_value10` = 0 AND ROUND(x.e1v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `tmp_mp_extra` x ON x.`base_entry` = i.`entry` JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 9
  SET i.`stat_type9` = x.e2t, i.`stat_value9` = ROUND(x.e2v * (t.`stat_mult` - 1))
  WHERE x.e2t > 0 AND i.`stat_type9` = 0 AND i.`stat_value9` = 0 AND ROUND(x.e2v * (t.`stat_mult` - 1)) > 0;
UPDATE `tmp_mp_items` i JOIN `mythic_plus_loot_tiers` t ON t.`tier` = 9
  SET i.`description` = CONCAT('Mythic+ Tier ', 9, ' - item level ', i.`ItemLevel`);
UPDATE `tmp_mp_items` SET `entry` = 1000000 + `entry` * 10 + 9 WHERE `entry` < 100000;
INSERT INTO `item_template` SELECT * FROM `tmp_mp_items` WHERE `entry` BETWEEN 1000000 AND 1999999;

-- client-side item data (icon / model / slot) so the copies show correctly without a client patch
INSERT INTO `item_dbc` (`ID`, `ClassID`, `SubclassID`, `Sound_Override_Subclassid`, `Material`, `DisplayInfoID`, `InventoryType`, `SheatheType`)
  SELECT `entry`, `class`, `subclass`, `SoundOverrideSubclass`, `Material`, `displayid`, `InventoryType`, `sheath`
  FROM `item_template` WHERE `entry` BETWEEN 1000000 AND 1999999 AND `description` LIKE 'Mythic+ Tier _ - item level %';

DROP TEMPORARY TABLE IF EXISTS `tmp_mp_items`;
DROP TEMPORARY TABLE IF EXISTS `tmp_mp_extra`;

-- quick check:  SELECT entry, name, ItemLevel, description FROM item_template WHERE entry IN (1187171, 1187173, 1187175);
