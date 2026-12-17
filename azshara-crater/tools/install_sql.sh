#!/usr/bin/env bash
# Imports the azshara-crater SQL. Backs up the world DB first (same convention as the other packages).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh              phase 1: template, graveyards, position table
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh --with-dbc   phase 2: also the generated DBC overrides
# Defaults: WORLD_DB=acore_world.  --no-backup skips mysqldump (test databases only).
#
# Phase 2 makes map 37 a battleground map, after which a GM can no longer just teleport there to record positions.
# So: phase 1 -> record positions in game (POSITIONS.md) -> tools/make_dbc_patch.py -> phase 2 -> restart.
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}
WITH_DBC=0; BACKUP=1
GEN=sql/world/61_azshara_crater_dbc.generated.sql
for a in "$@"; do case $a in
  --with-dbc) WITH_DBC=1;;
  --no-backup) BACKUP=0;;
  *) echo "unknown option $a"; exit 1;; esac; done

q() { mysql $MYSQL_OPTS -N -B "$1" -e "$2"; }
abort() { echo "ABORT: $1"; exit 1; }

# --- refuse to overwrite rows that belong to something else
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM battleground_template WHERE ID = 20 AND Comment <> 'Azshara Crater (battleground)'")" = 0 ] \
  || abort "battleground_template 20 belongs to something else (change BATTLEGROUND_AZ in src/BattlegroundAZ.h, the SQL and tools/make_dbc_patch.py)."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM game_graveyard WHERE ID BETWEEN 1900 AND 1905 AND (Comment IS NULL OR Comment NOT LIKE 'Azshara Crater BG - %')")" = 0 ] \
  || abort "game_graveyard 1900-1905 contains rows that are not ours."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM battlemasterlist_dbc WHERE ID = 20 AND Name_Lang_enUS <> 'Azshara Crater'")" = 0 ] \
  || abort "battlemasterlist_dbc 20 belongs to something else."
if [ $WITH_DBC = 1 ]; then
  [ -f "$GEN" ] || abort "$GEN not found. Run: python3 tools/make_dbc_patch.py /path/to/server/data/dbc"
  has=$(q "$WORLD_DB" "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = '$WORLD_DB' AND TABLE_NAME = 'azshara_crater_position'")
  if [ "$has" != 0 ]; then
    left=$(q "$WORLD_DB" "SELECT IFNULL(GROUP_CONCAT(pos_key),'') FROM azshara_crater_position WHERE required = 1 AND recorded = 0")
    [ -z "$left" ] || echo "WARNING: positions not recorded yet: $left (the queue stays closed until they are)."
  fi
fi

if [ $BACKUP = 1 ]; then
  BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
  echo "== backing up $WORLD_DB to $BK/ (this can take a minute)"
  mysqldump $MYSQL_OPTS --single-transaction "$WORLD_DB" | gzip > "$BK/$WORLD_DB.sql.gz"
fi
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/world/60_azshara_crater.sql "$WORLD_DB"
if [ $WITH_DBC = 1 ]; then imp "$GEN" "$WORLD_DB"; fi

echo "== template: $(q "$WORLD_DB" "SELECT CONCAT(ID,' lvl ',MinLvl,'-',MaxLvl,' ',MinPlayersPerTeam,'-',MaxPlayersPerTeam,'/team') FROM battleground_template WHERE ID = 20")"
echo "== positions recorded: $(q "$WORLD_DB" "SELECT CONCAT(SUM(recorded AND required),'/',SUM(required),' required, ',SUM(recorded AND NOT required),'/',SUM(NOT required),' optional') FROM azshara_crater_position")"
echo "== map_dbc 37: $(q "$WORLD_DB" "SELECT IFNULL((SELECT InstanceType FROM map_dbc WHERE ID = 37),'not overridden (normal map)')")"
echo "done. Restart the worldserver. Rollback: sql/world/69_rollback_azshara_crater.sql (run it BEFORE removing the module)."
