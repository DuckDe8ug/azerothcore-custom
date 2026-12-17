-- azshara-crater rollback (world DB). Run BEFORE removing mod-azshara-crater from the build: without the module, a
-- battleground_template row 20 plus BattlemasterList id 20 makes the worldserver assert at startup.
DELETE FROM battleground_template WHERE ID = 20;
DELETE FROM game_graveyard WHERE ID BETWEEN 1900 AND 1905;
-- server-side DBC overrides written by tools/make_dbc_patch.py
DELETE FROM battlemasterlist_dbc WHERE ID = 20;
DELETE FROM map_dbc WHERE ID = 37;
DELETE FROM pvpdifficulty_dbc WHERE MapID = 37;
-- keep your recorded coordinates unless you really want them gone:
-- DROP TABLE IF EXISTS azshara_crater_position;
