-- 22_blackmarket_spawn_examples.sql (OPTIONAL, acore_world). The easy way is in-game: stand where you want him and
-- type   .npc add 900001   (and  .npc move / .npc delete  to adjust).  These statements instead spawn him 3 yards beside
-- existing auctioneers (same position, same map), once each (guarded against double spawn). Restart worldserver afterwards
-- (or use .npc add, which needs no restart).
--   Booty Bay  : beside Auctioneer Kresky (creature entry 9858)
--   Stormwind  : beside Auctioneer Fitch  (creature entry 8719)
-- Dalaran/Orgrimmar/etc: use .npc add 900001 in game.
INSERT INTO `creature` (`id1`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`)
SELECT 900001, c.`map`, c.`zoneId`, c.`areaId`, 1, 1, 0, c.`position_x` + 3, c.`position_y`, c.`position_z`, c.`orientation`, 300, 0, 0
FROM `creature` c
WHERE c.`id1` = 9858 AND NOT EXISTS (SELECT 1 FROM `creature` x WHERE x.`id1` = 900001 AND x.`map` = c.`map` AND ABS(x.`position_x` - (c.`position_x` + 3)) < 1)
LIMIT 1;
INSERT INTO `creature` (`id1`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`)
SELECT 900001, c.`map`, c.`zoneId`, c.`areaId`, 1, 1, 0, c.`position_x` + 3, c.`position_y`, c.`position_z`, c.`orientation`, 300, 0, 0
FROM `creature` c
WHERE c.`id1` = 8719 AND NOT EXISTS (SELECT 1 FROM `creature` x WHERE x.`id1` = 900001 AND x.`map` = c.`map` AND ABS(x.`position_x` - (c.`position_x` + 3)) < 1)
LIMIT 1;
-- remove all spawns again:  DELETE FROM `creature` WHERE `id1` = 900001;   (then restart, or .npc delete in game)
