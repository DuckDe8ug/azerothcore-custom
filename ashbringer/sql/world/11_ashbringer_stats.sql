-- =============================================================================
-- OPTIONAL suggested stats for item 13262 (the orange Ashbringer).
-- These are a suggestion, not canon. The 3.3.5a client still has the vanilla
-- leftover: ilvl 76, no stats, 201-247 + 30-50 Holy, 88 DPS, req 60.
-- Import this only if you want it to play like a level-80 late-Wrath legendary.
-- Re-run is safe (idempotent UPDATE). Rollback is in 19_rollback_ashbringer.sql.
-- =============================================================================
-- Compared to stock 3.3.5a 2H weapons (AzerothCore item_template, VerifiedBuild
-- 11159/12340):
--   Shadow's Edge      49888  ilvl 264 epic   294.7 DPS  +185 Str +185 Sta +92 Crit +92 ArP   (Shadowmourne quest axe)
--   Cryptmaker         49919  ilvl 264 epic   294.6 DPS  +169 Str +185 Sta +100 ArP +95 Hit
--   Bryntroll          50415  ilvl 264 epic   294.7 DPS  +169 Str +161 Sta  (proc)
--   Glorenzelg         50070  ilvl 271 epic   311.0 DPS  +181 Str +197 Sta +115 Crit +99 Exp
--   Shadowmourne       49623  ilvl 284 legendary 344.1 DPS +223 Str +198 Sta +114 Crit +114 ArP
-- This suggestion sits at ilvl 264, ~320 DPS: clearly above the 264 epics and
-- a little above Glorenzelg 271, but well short of Shadowmourne.
-- =============================================================================

-- Proc: 18112 "Firebolt" — "Blasts a target for 700 Fire damage."
-- This is the stock Ashbringer chance-on-hit spell already on 13262
-- (spelltrigger 2, 1 ppm). It exists in the 3.3.5a client (wotlk.evowow.com
-- / wowhead spell=18112). School is Fire, not Holy — a vanilla leftover.
-- 700 damage is small at level 80 (a white hit on this weapon is ~900-1400).
-- There is no high-damage, class-free Holy "chance on hit" spell in the
-- 3.3.5a client that fits a legendary (Holy Shock components require Paladin;
-- Tirion's 57544 "Ashbringer" is a 69k cinematic nuke — do not use it).
-- Swap spellid_1 in this file if you later add a custom spell_dbc entry;
-- see STATS-GUIDE.md.

UPDATE `item_template` SET
  `ItemLevel`      = 264,
  `RequiredLevel`  = 80,
  `Quality`        = 5,          -- already Legendary; left explicit
  `bonding`        = 1,          -- already Bind on Pickup
  `maxcount`       = 1,          -- already Unique
  `delay`          = 3600,       -- 3.60s (Corrupted / most WotLK strength 2H). Stock orange was 3.00s; change this if you want the old swing speed.
  `dmg_min1`       = 921,        -- physical. (921+1383)/2 / 3.60 = 320.0 DPS
  `dmg_max1`       = 1383,
  `dmg_type1`      = 0,
  `dmg_min2`       = 0,          -- stock had +30-50 Holy as a second damage school; WotLK 2H weapons don't use that. Optional flavour: see STATS-GUIDE.md.
  `dmg_max2`       = 0,
  `dmg_type2`      = 0,
  `stat_type1`     = 4,  `stat_value1` = 205,   -- Strength
  `stat_type2`     = 7,  `stat_value2` = 205,   -- Stamina
  `stat_type3`     = 32, `stat_value3` = 110,   -- Crit rating
  `stat_type4`     = 36, `stat_value4` = 90,    -- Haste rating
  `stat_type5`     = 0,  `stat_value5` = 0,
  `stat_type6`     = 0,  `stat_value6` = 0,
  `stat_type7`     = 0,  `stat_value7` = 0,
  `stat_type8`     = 0,  `stat_value8` = 0,
  `stat_type9`     = 0,  `stat_value9` = 0,
  `stat_type10`    = 0,  `stat_value10`= 0,
  `socketColor_1`  = 2,          -- red
  `socketContent_1`= 0,
  `socketColor_2`  = 2,          -- red
  `socketContent_2`= 0,
  `socketColor_3`  = 0,
  `socketContent_3`= 0,
  `socketBonus`    = 3357,       -- same 2-socket bonus as Cryptmaker / Shadow's Edge / Glorenzelg 271
  `spellid_1`      = 18112,
  `spelltrigger_1` = 2,          -- chance on hit
  `spellcharges_1` = 0,
  `spellppmRate_1` = 1,          -- 1 proc per minute (stock value on 13262)
  `spellcooldown_1`= -1,
  `spellcategory_1`= 0,
  `spellcategorycooldown_1` = -1,
  `spellid_2`      = 0, `spelltrigger_2` = 0, `spellppmRate_2` = 0,
  `spellid_3`      = 0, `spelltrigger_3` = 0,
  `spellid_4`      = 0, `spelltrigger_4` = 0,
  `spellid_5`      = 0, `spelltrigger_5` = 0,
  `MaxDurability`  = 145,        -- legendary durability (stock 13262 and Shadowmourne)
  `RequiredDisenchantSkill` = -1,
  `DisenchantID`   = 0,
  `description`    = 'Blade of the Scarlet Highlord',
  `displayid`      = 23875       -- stock Ashbringer model; do not change (exists in 3.3.5a)
WHERE `entry` = 13262;
-- BuyPrice / SellPrice intentionally left alone. mod-individual-progression's
-- vanilla_item_changes.sql only touches those two columns on 13262 (and 22691).
