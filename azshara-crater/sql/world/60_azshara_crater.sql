-- azshara-crater: battleground template, graveyards and the position table (world DB).
-- Own IDs: battleground type 20 (BattlemasterList id 20), game_graveyard 1900-1905, table azshara_crater_position.
-- Safe to re-run. Needs the C++ module mod-azshara-crater compiled in BEFORE the battlemasterlist_dbc row
-- (61_azshara_crater_dbc.generated.sql) is imported, or the worldserver asserts at startup (see README).
--
-- NOTHING HERE IS A VERIFIED COORDINATE. Every position starts as recorded = 0 and the module refuses to create a match
-- until all required keys are recorded in game (.azshara mark <key>, POSITIONS.md).

-- ---------------------------------------------------------------- battleground_template (EY values, see README)
-- ID, MinPlayersPerTeam, MaxPlayersPerTeam, MinLvl, MaxLvl, AllianceStartLoc, AllianceStartO, HordeStartLoc, HordeStartO, StartMaxDist, Weight, ScriptName, Comment
-- StartMaxDist 30: there are no doors on map 37; during the 2-minute preparation anyone farther than 30 yd from
-- their start is moved back (EY uses 10 behind its force fields).
DELETE FROM battleground_template WHERE ID = 20;
INSERT INTO battleground_template (ID, MinPlayersPerTeam, MaxPlayersPerTeam, MinLvl, MaxLvl, AllianceStartLoc, AllianceStartO, HordeStartLoc, HordeStartO, StartMaxDist, Weight, ScriptName, Comment)
VALUES (20, 8, 15, 61, 80, 1900, 0, 1901, 0, 30, 1, '', 'Azshara Crater (battleground)');

-- ---------------------------------------------------------------- graveyards / start locations (map 37)
-- 1900/1901 are seeded with the two WorldSafeLocs rows Blizzard left on map 37 (stock game_graveyard 269 and 49,
-- comments "Plains of Snow - Alliance Start" / "Plains of Snow - Horde Start"). They are CANDIDATES only: nobody has
-- checked in game that they are on the night elf / orc side, or even on solid ground. 1902-1905 are zero placeholders.
-- .azshara mark start_alliance | start_horde | gy_<base> overwrites these rows.
DELETE FROM game_graveyard WHERE ID BETWEEN 1900 AND 1905;
INSERT INTO game_graveyard (ID, Map, x, y, z, Comment) VALUES
(1900, 37, -448.189, -1027.86, 430.724, 'Azshara Crater BG - Alliance start (CANDIDATE from WSL 269)'),
(1901, 37, -661.528,  -485.309, 385.888, 'Azshara Crater BG - Horde start (CANDIDATE from WSL 49)'),
(1902, 37, 0, 0, 0, 'Azshara Crater BG - Furbolg Camp GY (PLACEHOLDER)'),
(1903, 37, 0, 0, 0, 'Azshara Crater BG - Crater Cave GY (PLACEHOLDER)'),
(1904, 37, 0, 0, 0, 'Azshara Crater BG - Dragon Temple GY (PLACEHOLDER)'),
(1905, 37, 0, 0, 0, 'Azshara Crater BG - Fortified Camp GY (PLACEHOLDER)');

-- ---------------------------------------------------------------- positions used by the module
CREATE TABLE IF NOT EXISTS azshara_crater_position (
  pos_key     VARCHAR(32)  NOT NULL,
  x           FLOAT        NOT NULL DEFAULT 0,
  y           FLOAT        NOT NULL DEFAULT 0,
  z           FLOAT        NOT NULL DEFAULT 0,
  o           FLOAT        NOT NULL DEFAULT 0,
  required    TINYINT(1)   NOT NULL DEFAULT 1,
  recorded    TINYINT(1)   NOT NULL DEFAULT 0 COMMENT '1 = measured in game; the module ignores the row until then',
  recorded_by VARCHAR(32)  NOT NULL DEFAULT '',
  landmark    VARCHAR(255) NOT NULL DEFAULT '' COMMENT 'PROPOSED landmark from wiki descriptions, not verified',
  PRIMARY KEY (pos_key)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-azshara-crater positions on map 37';

-- INSERT IGNORE: re-running this file never wipes positions you already recorded.
INSERT IGNORE INTO azshara_crater_position (pos_key, x, y, z, o, required, recorded, landmark) VALUES
('start_alliance', -448.189, -1027.86, 430.724, 0, 1, 0, 'Alliance start, PROPOSED: night elf side. Seed = WorldSafeLocs 269 (candidate, unverified)'),
('start_horde',    -661.528,  -485.309, 385.888, 0, 1, 0, 'Horde start, PROPOSED: orc/tauren side. Seed = WorldSafeLocs 49 (candidate, unverified)'),
('flag_center',    0, 0, 0, 0, 1, 0, 'Neutral flag stand, PROPOSED: centre of the crater, about equal distance to all four bases'),
('base_furbolg',   0, 0, 0, 0, 1, 0, 'Base 1 banner / capture centre / flag turn-in spot, PROPOSED: the furbolg camps'),
('base_cave',      0, 0, 0, 0, 1, 0, 'Base 2, PROPOSED: the small cave (stand at the mouth, the capture check is a 50 yd sphere)'),
('base_temple',    0, 0, 0, 0, 1, 0, 'Base 3, PROPOSED: the temple behind the dragon statues'),
('base_fort',      0, 0, 0, 0, 1, 0, 'Base 4, PROPOSED: the fortified camp'),
('gy_furbolg',     0, 0, 0, 0, 1, 0, 'Graveyard of base 1: open ground 40-80 yd behind the base, away from the flag route'),
('gy_cave',        0, 0, 0, 0, 1, 0, 'Graveyard of base 2'),
('gy_temple',      0, 0, 0, 0, 1, 0, 'Graveyard of base 3'),
('gy_fort',        0, 0, 0, 0, 1, 0, 'Graveyard of base 4'),
('buff_furbolg',   0, 0, 0, 0, 0, 0, 'OPTIONAL power-up (speed/regen/berserk) near base 1'),
('buff_cave',      0, 0, 0, 0, 0, 0, 'OPTIONAL power-up near base 2'),
('buff_temple',    0, 0, 0, 0, 0, 0, 'OPTIONAL power-up near base 3'),
('buff_fort',      0, 0, 0, 0, 0, 0, 'OPTIONAL power-up near base 4');
