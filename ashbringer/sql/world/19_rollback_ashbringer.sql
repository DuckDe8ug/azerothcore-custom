-- =============================================================================
-- Rollback for the Ashbringer package. Idempotent.
-- Restores item 13262 to stock AzerothCore 3.3.5a values (VerifiedBuild 12340).
-- Removes quest 910001 and its conditions / starter / ender rows.
-- Does NOT clear npcflag 2 on Tirion — he already had the questgiver bit.
-- Does NOT touch character quest status (see README if a test character is stuck).
-- =============================================================================

SET @QUEST_ID := 910001;

DELETE FROM `quest_template`        WHERE `ID`    = @QUEST_ID;
DELETE FROM `quest_template_addon`  WHERE `ID`    = @QUEST_ID;
DELETE FROM `quest_request_items`   WHERE `ID`    = @QUEST_ID;
DELETE FROM `quest_offer_reward`    WHERE `ID`    = @QUEST_ID;
DELETE FROM `quest_details`         WHERE `ID`    = @QUEST_ID;
DELETE FROM `conditions`            WHERE `SourceTypeOrReferenceId` = 19 AND `SourceEntry` = @QUEST_ID;
DELETE FROM `creature_queststarter` WHERE `quest` = @QUEST_ID;
DELETE FROM `creature_questender`   WHERE `quest` = @QUEST_ID;

-- Stock 3.3.5a Ashbringer (13262) from AzerothCore item_template, VerifiedBuild 12340.
-- If you use mod-individual-progression, re-import its vanilla_item_changes.sql
-- afterwards (it only sets BuyPrice=1307038, SellPrice=261407 on 13262;
-- stock AC prices are BuyPrice=732658, SellPrice=146531, restored below).
UPDATE `item_template` SET
  `ItemLevel`      = 76,
  `RequiredLevel`  = 60,
  `Quality`        = 5,
  `Flags`          = 0,
  `FlagsExtra`     = 0,
  `BuyPrice`       = 732658,
  `SellPrice`      = 146531,
  `AllowableClass` = -1,
  `delay`          = 3000,
  `dmg_min1`       = 201,
  `dmg_max1`       = 247,
  `dmg_type1`      = 0,
  `dmg_min2`       = 30,
  `dmg_max2`       = 50,
  `dmg_type2`      = 1,          -- Holy
  `stat_type1`     = 0,  `stat_value1` = 0,
  `stat_type2`     = 0,  `stat_value2` = 0,
  `stat_type3`     = 0,  `stat_value3` = 0,
  `stat_type4`     = 0,  `stat_value4` = 0,
  `stat_type5`     = 0,  `stat_value5` = 0,
  `stat_type6`     = 0,  `stat_value6` = 0,
  `stat_type7`     = 0,  `stat_value7` = 0,
  `stat_type8`     = 0,  `stat_value8` = 0,
  `stat_type9`     = 0,  `stat_value9` = 0,
  `stat_type10`    = 0,  `stat_value10`= 0,
  `socketColor_1`  = 0,  `socketContent_1` = 0,
  `socketColor_2`  = 0,  `socketContent_2` = 0,
  `socketColor_3`  = 0,  `socketContent_3` = 0,
  `socketBonus`    = 0,
  `spellid_1`      = 18112,
  `spelltrigger_1` = 2,
  `spellcharges_1` = 0,
  `spellppmRate_1` = 1,
  `spellcooldown_1`= -1,
  `spellcategory_1`= 0,
  `spellcategorycooldown_1` = -1,
  `spellid_2`      = 0, `spelltrigger_2` = 0, `spellppmRate_2` = 0,
  `spellid_3`      = 0, `spelltrigger_3` = 0,
  `spellid_4`      = 0, `spelltrigger_4` = 0,
  `spellid_5`      = 0, `spelltrigger_5` = 0,
  `MaxDurability`  = 145,
  `RequiredDisenchantSkill` = -1,
  `DisenchantID`   = 0,
  `displayid`      = 23875,
  `description`    = 'Blade of the Scarlet Highlord',
  `bonding`        = 1,
  `maxcount`       = 1
WHERE `entry` = 13262;
