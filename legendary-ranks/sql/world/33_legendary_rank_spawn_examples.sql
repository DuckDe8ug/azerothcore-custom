-- 33_legendary_rank_spawn_examples.sql (OPTIONAL, acore_world). The easy way is in game: stand where you want the
-- NPC and type   .npc add 900002   (no restart needed). These statements instead spawn the Keeper 3 yards beside
-- existing NPCs, once each (guarded against double spawns). Restart the worldserver afterwards.
--   Shattrath City  : beside Khadgar (18166), Terrace of Light
--   Dalaran         : beside Elizabeth Ross (28776), street level
--   Light's Hope    : beside Lord Maxwell Tyrosus (11034), Eastern Plaguelands
INSERT INTO `creature` (`id1`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`)
SELECT 900002, c.`map`, c.`zoneId`, c.`areaId`, 1, 1, 0, c.`position_x` + 3, c.`position_y`, c.`position_z`, c.`orientation`, 300, 0, 0
FROM `creature` c
WHERE c.`id1` = 18166 AND NOT EXISTS (SELECT 1 FROM `creature` x WHERE x.`id1` = 900002 AND x.`map` = c.`map` AND ABS(x.`position_x` - (c.`position_x` + 3)) < 1 AND ABS(x.`position_y` - c.`position_y`) < 1)
LIMIT 1;
INSERT INTO `creature` (`id1`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`)
SELECT 900002, c.`map`, c.`zoneId`, c.`areaId`, 1, 1, 0, c.`position_x` + 3, c.`position_y`, c.`position_z`, c.`orientation`, 300, 0, 0
FROM `creature` c
WHERE c.`id1` = 28776 AND NOT EXISTS (SELECT 1 FROM `creature` x WHERE x.`id1` = 900002 AND x.`map` = c.`map` AND ABS(x.`position_x` - (c.`position_x` + 3)) < 1 AND ABS(x.`position_y` - c.`position_y`) < 1)
LIMIT 1;
INSERT INTO `creature` (`id1`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`)
SELECT 900002, c.`map`, c.`zoneId`, c.`areaId`, 1, 1, 0, c.`position_x` + 3, c.`position_y`, c.`position_z`, c.`orientation`, 300, 0, 0
FROM `creature` c
WHERE c.`id1` = 11034 AND NOT EXISTS (SELECT 1 FROM `creature` x WHERE x.`id1` = 900002 AND x.`map` = c.`map` AND ABS(x.`position_x` - (c.`position_x` + 3)) < 1 AND ABS(x.`position_y` - c.`position_y`) < 1)
LIMIT 1;
-- remove all spawns again:  DELETE FROM `creature` WHERE `id1` = 900002;   (then restart, or .npc delete in game)
