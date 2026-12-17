# Recording the Azshara Crater positions (test realm)

The module has **no real coordinates**. Every row in `world.azshara_crater_position` starts with `recorded = 0`, and the
queue does not form a match until all 11 required keys are recorded. Record them **before** importing the generated
DBC SQL (phase 2): until then map 37 is still a normal map and a GM can teleport into it. Afterwards the core only lets
players into map 37 through a battleground.

## Keys

| Key | Required | What to stand on | Landmark (PROPOSED, from wiki descriptions, not verified) |
|---|---|---|---|
| `start_alliance` | yes | open ground inside the Alliance start, facing the way out | night elf side |
| `start_horde` | yes | same for the Horde | orc / tauren side |
| `flag_center` | yes | flat ground, reachable from every base, roughly equal distance to all four | centre of the crater |
| `base_furbolg` | yes | the middle of the base: banner, 50 yd capture sphere and 6 yd flag turn-in spot | the furbolg camps |
| `base_cave` | yes | at the cave mouth rather than deep inside (the capture check is a sphere, not line of sight) | the small cave |
| `base_temple` | yes | | the temple behind the dragon statues |
| `base_fort` | yes | | the fortified camp |
| `gy_furbolg` ... `gy_fort` | yes | open ground 40-80 yd from its base, not on the flag route; spirit guide and resurrection point | |
| `buff_furbolg` ... `buff_fort` | no | a power-up spot near each base, like EY's | |

The orientation you face is saved too: for starts it becomes the facing on arrival, for bases the banner rotation.

Layout sanity (EY for scale): two bases closer than ~100 yd have overlapping 50 yd capture spheres, and the flag centre
should be outside every base's sphere. The query at the bottom prints the distances.

## Procedure (in game, GM account, test realm)

Prerequisites: module compiled in, phase 1 SQL imported (`./tools/install_sql.sh`), worldserver restarted. Your
client does not need the patch yet (map 37 terrain is already in the client).

1. `.gm on` and `.gm fly on`.
2. Go to the crater. The seed for `start_alliance` is Blizzard's own WorldSafeLocs 269 on map 37
   ("Plains of Snow - Alliance Start" in the stock graveyard table), a **candidate** only:

       .go xyz -448.19 -1027.86 431 37

   If you land in the void or under the terrain, fly up; the crater is the large bowl. Horde candidate (WorldSafeLocs 49): `.go xyz -661.53 -485.31 386 37`.
   `.gps` shows the map id (37) and your coordinates at any time.
3. Fly to each landmark, land where players should stand, face the right way and run:

       .azshara mark start_alliance
       .azshara mark start_horde
       .azshara mark flag_center
       .azshara mark base_furbolg      (and base_cave, base_temple, base_fort)
       .azshara mark gy_furbolg        (and gy_cave, gy_temple, gy_fort)
       .azshara mark buff_furbolg      (optional, and the other three)

   The command writes the position to `azshara_crater_position` (recorded = 1). For start and gy keys it also writes
   `game_graveyard` 1900-1905, and for starts the orientation in `battleground_template` 20. Marking a key again overwrites it.
   If the start candidates turn out to be on the wrong sides, simply mark the real spots; the names are only seeds.
4. `.azshara status` lists every key (OK / MISSING). `.azshara go <key>` teleports you back to a recorded spot to check it.
5. Restart the worldserver (graveyards and start locations are read at startup), then continue with README step 4 (DBC patch).

Without the module command (or to fix one value by hand), use `.gps` and SQL:

    UPDATE azshara_crater_position SET x = ..., y = ..., z = ..., o = ..., recorded = 1, recorded_by = 'manual' WHERE pos_key = 'base_cave';
    -- start_* and gy_* also need the graveyard row (1900 start_alliance, 1901 start_horde, 1902 furbolg, 1903 cave, 1904 temple, 1905 fort):
    UPDATE game_graveyard SET x = ..., y = ..., z = ... WHERE ID = 1903;

then `.azshara reload` (positions) and a restart (graveyards).

## Distance check

    SELECT a.pos_key, b.pos_key, ROUND(SQRT(POW(a.x-b.x,2)+POW(a.y-b.y,2)+POW(a.z-b.z,2))) AS yards
    FROM azshara_crater_position a JOIN azshara_crater_position b ON a.pos_key < b.pos_key
    WHERE a.recorded AND b.recorded AND (a.pos_key LIKE 'base_%' OR a.pos_key = 'flag_center')
      AND (b.pos_key LIKE 'base_%' OR b.pos_key = 'flag_center')
    ORDER BY yards;

Anything under ~100 between two bases, or under 50 between the flag and a base, is worth moving.
