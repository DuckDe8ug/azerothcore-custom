-- 54_wq_spawns.sql (world DB). Bounty Board Clerk (900020) + Bounty Board object (900020) in every capital, neutral hubs and
-- Shattrath / Area 52 / Dalaran, and the Black Market Fence (900021) beside both Black Market NPC spots.
-- Same convention as the other packages: positions are copied from an existing NPC with a small offset, guids are
-- the next free guid OUTSIDE 9900101-9900199 (mythic-plus-classic reserves that block for its Keystone Keepers, so a plain
-- auto-increment after its spawns would land inside it), each insert is guarded so re-running never duplicates. Offsets: clerk y+3, board y-3 (the
-- Keeper of Legends uses x+3 and the Black Market uses x+3, so nothing overlaps). If a spawn ends up in a wall,
-- delete it in game (.npc delete / .gobject delete) and place it yourself with .npc add 900020 / .gobject add 900020.

-- Stormwind (Innkeeper Allison)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6740
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6740
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Ironforge (Innkeeper Firebrew)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 5111
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 5111
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Darnassus (Innkeeper Saelienne)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6735
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6735
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Orgrimmar (Innkeeper Gryshka)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6929
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6929
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Undercity (Innkeeper Norman)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6741
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6741
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Thunder Bluff (Innkeeper Pala)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6746
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6746
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Booty Bay (Innkeeper Skindle) - neutral
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 6807
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 6807
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Gadgetzan (Innkeeper Fizzgrimble) - neutral
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 7733
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 7733
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Light's Hope Chapel (Lord Maxwell Tyrosus; the Keeper of Legends stands at x+3) - neutral
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 11034
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 11034
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Everlook (Innkeeper Vizzie) - neutral
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 11118
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 11118
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Cenarion Hold (Calandrath) - neutral
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 15174
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 15174
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Shattrath (Innkeeper Haelthol) - Outland
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 19232
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 19232
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Area 52 (Innkeeper Remi Dodoso) - Outland
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 19571
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 19571
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Dalaran (Amisi Azuregaze) - Northrend
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900020, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 28687
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;
INSERT INTO gameobject (id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state)
SELECT 900020, c.map, c.zoneId, c.areaId, 1, 1, c.position_x, c.position_y - 3, c.position_z, c.orientation, 0, 0, SIN(c.orientation / 2), COS(c.orientation / 2), 300, 100, 1
FROM creature c WHERE c.id1 = 28687
  AND NOT EXISTS (SELECT 1 FROM gameobject x WHERE x.id = 900020 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y - 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Black Market Fence beside the two Black Market spots (blackmarket/sql/world/22: the Black Market NPC stands at x+3 of these auctioneers)
-- Booty Bay (Auctioneer Kresky)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900021, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 9858
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900021 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;

-- Stormwind (Auctioneer Fitch)
INSERT INTO creature (guid, id1, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, position_x, position_y, position_z, orientation, spawntimesecs, wander_distance, MovementType)
SELECT (SELECT IF(n BETWEEN 9900101 AND 9900199, 9900200, n) FROM (SELECT COALESCE(MAX(g.guid), 0) + 1 AS n FROM creature g WHERE g.guid < 9900101 OR g.guid > 9900199) t), 900021, c.map, c.zoneId, c.areaId, 1, 1, 0, c.position_x, c.position_y + 3, c.position_z, c.orientation, 300, 0, 0
FROM creature c WHERE c.id1 = 8719
  AND NOT EXISTS (SELECT 1 FROM creature x WHERE x.id1 = 900021 AND x.map = c.map AND ABS(x.position_x - c.position_x) < 2 AND ABS(x.position_y - (c.position_y + 3)) < 2)
ORDER BY c.guid LIMIT 1;

