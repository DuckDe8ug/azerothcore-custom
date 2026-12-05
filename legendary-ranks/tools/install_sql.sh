#!/usr/bin/env bash
# Imports the Legendary Ascension SQL in the right order. Backs up the three databases first
# (same convention as the Black Market and Ashbringer packages).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--with-spawns]
# Defaults: DB names acore_world / acore_characters / acore_auth. Override: WORLD_DB=... CHAR_DB=... AUTH_DB=...
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}; CHAR_DB=${CHAR_DB:-acore_characters}; AUTH_DB=${AUTH_DB:-acore_auth}
WITH_SPAWNS=0
for a in "$@"; do case $a in --with-spawns) WITH_SPAWNS=1;; *) echo "unknown option $a"; exit 1;; esac; done

# --- refuse to overwrite foreign items/creatures that happen to use our IDs
ENTRIES=$(grep -o "DELETE FROM \`item_template\` WHERE \`entry\` IN ([0-9,]*)" sql/world/30_legendary_rank_items.sql | grep -o "([0-9,]*)")
FOREIGN=$(mysql $MYSQL_OPTS -N -B "$WORLD_DB" -e "SELECT COUNT(*) FROM item_template WHERE entry IN $ENTRIES AND (description NOT LIKE 'Rank % - Legendary Ascension')")
if [ "$FOREIGN" != "0" ]; then
  echo "ABORT: $FOREIGN item_template rows in our ID range belong to something else:"
  mysql $MYSQL_OPTS -t "$WORLD_DB" -e "SELECT entry, name FROM item_template WHERE entry IN $ENTRIES AND (description NOT LIKE 'Rank % - Legendary Ascension') LIMIT 20"
  echo "Change entry_base in config/weapons.csv, run python3 tools/gen_ranks.py, and try again."; exit 1
fi
NPC=$(mysql $MYSQL_OPTS -N -B "$WORLD_DB" -e "SELECT COUNT(*) FROM creature_template WHERE entry = 900002 AND name <> 'Keeper of Legends'")
if [ "$NPC" != "0" ]; then echo "ABORT: creature_template 900002 is used by something else (change it in sql/world/32_*.sql and the Lua CONFIG)."; exit 1; fi

BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
echo "== backing up to $BK/ (this can take a minute)"
for db in "$WORLD_DB" "$CHAR_DB" "$AUTH_DB"; do mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"; done
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/characters/30_legendary_rank_log.sql "$CHAR_DB"
imp sql/world/30_legendary_rank_items.sql "$WORLD_DB"
imp sql/world/31_legendary_rank_table.sql "$WORLD_DB"
imp sql/world/32_legendary_rank_npc.sql "$WORLD_DB"
[ $WITH_SPAWNS = 1 ] && imp sql/world/33_legendary_rank_spawn_examples.sql "$WORLD_DB"
echo "done. Copy lua_scripts/legendary_ranks.lua into the worldserver's lua_scripts/ folder, restart the worldserver,"
echo "and delete the client's Cache/WDB folder. Optional client patch for icons: see README (tools/make_client_patch.py)."
