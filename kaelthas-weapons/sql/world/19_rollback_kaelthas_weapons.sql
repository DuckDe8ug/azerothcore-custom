-- =============================================================================
-- Rollback for the Kael'thas permanent-weapons package. Idempotent.
-- Restores stock AzerothCore 3.3.5a item_template values (VerifiedBuild 12340)
-- for duration, Map, Flags and bonding only. Does not touch stats (this
-- package never changed them). Re-binds spell 39497 and removes our disables.
-- Does not change character inventories; already-looted permanent copies stay
-- as they are (duration 0). Re-loot after rollback will be temporary again.
-- =============================================================================

-- Stock flags / map / duration / bonding from AC item_template, VerifiedBuild 12340.
UPDATE `item_template` SET `Flags` = 100352, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30311; -- Warp Slicer
UPDATE `item_template` SET `Flags` = 100352, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30312; -- Infinity Blade
UPDATE `item_template` SET `Flags` = 100480, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30313; -- Staff of Disintegration
UPDATE `item_template` SET `Flags` = 100480, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30314; -- Phaseshift Bulwark
UPDATE `item_template` SET `Flags` = 100352, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30316; -- Devastation
UPDATE `item_template` SET `Flags` = 100352, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30317; -- Cosmic Infuser
UPDATE `item_template` SET `Flags` = 100480, `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30318; -- Netherstrand Longbow
UPDATE `item_template` SET `Flags` = 65536,  `Map` = 550, `duration` = 900, `bonding` = 0 WHERE `entry` = 30319; -- Nether Spike
UPDATE `item_template` SET `Flags` = 65540,  `Map` = 550, `duration` =  60, `bonding` = 1 WHERE `entry` = 30320; -- Bundle of Nether Spikes

DELETE FROM `disables`
WHERE `sourceType` = 0
  AND `entry` IN (39497, 39498, 39499, 39500, 39501, 39502, 39503, 39504)
  AND `comment` LIKE 'wow-kaelthas-weapons:%';

DELETE FROM `spell_script_names`
WHERE `spell_id` = 39497
  AND `ScriptName` = 'spell_kaelthas_remove_enchanted_weapons';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`)
VALUES (39497, 'spell_kaelthas_remove_enchanted_weapons');
