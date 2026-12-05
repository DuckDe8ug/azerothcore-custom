-- =============================================================================
-- Make Kael'thas Sunstrider's Tempest Keep legendaries (and Netherstrand ammo)
-- permanent on AzerothCore 3.3.5a.
-- Idempotent: safe to re-run. Does not change item stats, procs, sockets,
-- loot, or display. See README.md for the full list of what was changed and why.
-- =============================================================================

-- The seven weapons plus the longbow's ammo (created by using the bow).
-- ITEM_FLAG_REAL_TIME_DURATION = 0x10000 = 65536 (client tooltip; NYI in AC core,
-- which uses flagsCustom for real-time ticks instead). Cleared on all of these.

-- ---------------------------------------------------------------------------
-- 1. item_template: stop the 15-minute (or 60-second bundle) expiry, stop the
--    Map=550 "Tempest Keep only" restriction (core destroys the item on leaving
--    map 550 / on login outside it), and bind the weapons on pickup.
-- ---------------------------------------------------------------------------

-- Seven legendaries: clear real-time-duration flag, clear map, clear duration,
-- set BoP. MULTI_DROP (0x800) and NO_DISENCHANT (0x8000) are kept; the three
-- items that already have NO_EQUIP_COOLDOWN (0x80) keep it.
UPDATE `item_template`
SET
  `Flags`     = `Flags` & ~65536,
  `Map`       = 0,
  `duration`  = 0,
  `bonding`   = 1            -- Bind on Pickup (stock is 0 / not bound)
WHERE `entry` IN (30311, 30312, 30313, 30314, 30316, 30317, 30318);

-- Nether Spike (30319): ammo created from the Bundle. Leave bonding at stock 0
-- so stacks can still be traded / given to the bow user.
UPDATE `item_template`
SET
  `Flags`     = `Flags` & ~65536,
  `Map`       = 0,
  `duration`  = 0
WHERE `entry` = 30319;

-- Bundle of Nether Spikes (30320): opened for 200x Nether Spike. Already BoP.
-- Keep ITEM_FLAG_HAS_LOOT (0x4) so it can still be opened. Stock duration is 60s.
UPDATE `item_template`
SET
  `Flags`     = `Flags` & ~65536,
  `Map`       = 0,
  `duration`  = 0
WHERE `entry` = 30320;


-- ---------------------------------------------------------------------------
-- 2. Unbind the C++ script on spell 39497 (Remove Enchanted Weapons).
--    boss_kaelthas casts this at fight intro and again on JustDied. The script
--    then casts 39498-39504, which destroy each weapon by consuming it as a
--    reagent. Without this row, 39497 is a no-op SCRIPT_EFFECT.
--    This is the no-rebuild path. Also apply patches/boss_kaelthas_keep_weapons.patch
--    when you next rebuild, so a later world-DB refresh cannot re-bind the script.
-- ---------------------------------------------------------------------------
DELETE FROM `spell_script_names`
WHERE `spell_id` = 39497
  AND `ScriptName` = 'spell_kaelthas_remove_enchanted_weapons';


-- ---------------------------------------------------------------------------
-- 3. Belt-and-suspenders: disable 39497 and the seven reagent-destroy spells
--    for players, creatures and pets. Harmless if the script is already unbound.
--    sourceType 0 = SPELL; flags 7 = PLAYER (1) + CREATURE (2) + PET (4).
-- ---------------------------------------------------------------------------
DELETE FROM `disables`
WHERE `sourceType` = 0
  AND `entry` IN (39497, 39498, 39499, 39500, 39501, 39502, 39503, 39504)
  AND `comment` LIKE 'wow-kaelthas-weapons:%';

INSERT INTO `disables` (`sourceType`, `entry`, `flags`, `params_0`, `params_1`, `comment`) VALUES
(0, 39497, 7, '', '', 'wow-kaelthas-weapons: Remove Enchanted Weapons (AoE wrapper)'),
(0, 39498, 7, '', '', 'wow-kaelthas-weapons: destroy Cosmic Infuser (30317) as reagent'),
(0, 39499, 7, '', '', 'wow-kaelthas-weapons: destroy Devastation (30316) as reagent'),
(0, 39500, 7, '', '', 'wow-kaelthas-weapons: destroy Infinity Blade (30312) as reagent'),
(0, 39501, 7, '', '', 'wow-kaelthas-weapons: destroy Netherstrand Longbow (30318) as reagent'),
(0, 39502, 7, '', '', 'wow-kaelthas-weapons: destroy Phaseshift Bulwark (30314) as reagent'),
(0, 39503, 7, '', '', 'wow-kaelthas-weapons: destroy Staff of Disintegration (30313) as reagent'),
(0, 39504, 7, '', '', 'wow-kaelthas-weapons: destroy Warp Slicer (30311) as reagent');
-- Reagent mapping verified on Wowhead (WotLK 3.3.5): 39498=30317, 39499=30316,
-- 39500=30312, 39501=30318, 39502=30314, 39503=30313, 39504=30311.
