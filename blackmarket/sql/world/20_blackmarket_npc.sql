-- 20_blackmarket_npc.sql  -> import into acore_world (idempotent)
-- NPC 900001 "Black Market Auctioneer" (goblin model borrowed from Baron Revilgaz, display 7167), gossip only.
-- Only columns that exist in every recent creature_template layout are used; everything else keeps its default.

DELETE FROM `creature_template`       WHERE `entry` = 900001;
DELETE FROM `creature_template_model` WHERE `CreatureID` = 900001;
INSERT INTO `creature_template`
  (`entry`, `name`, `subname`, `IconName`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`,
   `unit_class`, `unit_flags`, `type`, `flags_extra`, `RegenHealth`, `AIName`, `ScriptName`)
VALUES
  (900001, 'Black Market Auctioneer', 'Rare Mounts & Treasures', 'Speak', 80, 80, 35, 1, 1, 1.14286,
   1, 768, 7, 2, 1, '', '');
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
VALUES (900001, 0, 7167, 1, 1);

-- gossip header text
DELETE FROM `npc_text` WHERE `ID` = 900001;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`)
VALUES (900001,
  'Psst... over here, $n. Rare goods, no questions asked. The stock changes every day, and the highest bidder takes it home.',
  'Psst... over here, $n. Rare goods, no questions asked. The stock changes every day, and the highest bidder takes it home.', 1);

-- Candidate pool the Lua script draws from (edit freely: enabled / weight / min_bid_gold)
CREATE TABLE IF NOT EXISTS `custom_blackmarket_pool` (
  `item_entry`   INT UNSIGNED NOT NULL,
  `tier`         CHAR(1) NOT NULL DEFAULT 'B' COMMENT 'S Mythic, A Legendary, B Epic-rare, C Rare curio (cosmetic label)',
  `min_bid_gold` INT UNSIGNED NOT NULL COMMENT 'opening bid in gold',
  `weight`       INT UNSIGNED NOT NULL DEFAULT 1 COMMENT 'relative chance of being picked (0 = never)',
  `enabled`      TINYINT UNSIGNED NOT NULL DEFAULT 1,
  `comment`      VARCHAR(120) NOT NULL DEFAULT '',
  PRIMARY KEY (`item_entry`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Black Market item pool (lua_scripts/blackmarket.lua)';
