#!/usr/bin/env bash
# Imports the mod-mythic-plus-classic SQL in the right order. Backs up the databases first
# (same convention as the other packages in this repo).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--with-spawns] [--keep-bonus-pool]
# Defaults: DB names acore_world / acore_characters / acore_auth. Override: WORLD_DB=... CHAR_DB=... AUTH_DB=...
#   --with-spawns        also spawn the Keystone Keeper inside each dungeon entrance (sql/world/44_*.sql)
#   --keep-bonus-pool    do NOT re-import sql/world/45_mythic_plus_bonus_pool.sql (use this after you edited
#                        the bonus pool, so an update never overwrites your rows with bonus_id < 100)
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}; CHAR_DB=${CHAR_DB:-acore_characters}; AUTH_DB=${AUTH_DB:-acore_auth}
WITH_SPAWNS=0; KEEP_POOL=0
for a in "$@"; do case $a in
  --with-spawns) WITH_SPAWNS=1;;
  --keep-bonus-pool) KEEP_POOL=1;;
  *) echo "unknown option $a"; exit 1;; esac; done

q() { mysql $MYSQL_OPTS -N -B "$1" -e "$2"; }

# --- refuse to overwrite foreign rows that happen to use our IDs
FOREIGN=$(q "$WORLD_DB" "SELECT COUNT(*) FROM item_template WHERE entry BETWEEN 1000000 AND 1999999 AND description NOT LIKE 'Mythic+ Tier _ - item level %'")
if [ "$FOREIGN" != "0" ]; then
  echo "ABORT: $FOREIGN item_template rows between 1000000 and 1999999 belong to something else:"
  mysql $MYSQL_OPTS -t "$WORLD_DB" -e "SELECT entry, name, description FROM item_template WHERE entry BETWEEN 1000000 AND 1999999 AND description NOT LIKE 'Mythic+ Tier _ - item level %' LIMIT 20"
  exit 1
fi
KEY=$(q "$WORLD_DB" "SELECT COUNT(*) FROM item_template WHERE entry = 99000 AND name <> 'Mythic Keystone'")
if [ "$KEY" != "0" ]; then echo "ABORT: item_template 99000 is used by something else (change it in sql/world/43_*.sql and ITEM_KEYSTONE in src/MythicPlus.h)."; exit 1; fi
SHARD=$(q "$WORLD_DB" "SELECT COUNT(*) FROM item_template WHERE entry = 99001 AND name <> 'Mythic Upgrade Shard'")
if [ "$SHARD" != "0" ]; then echo "ABORT: item_template 99001 is used by something else (change it in sql/world/43_*.sql and ITEM_UPGRADE_SHARD in src/MythicPlus.h)."; exit 1; fi
ENCH=$(q "$WORLD_DB" "SELECT COUNT(*) FROM spellitemenchantment_dbc WHERE ID BETWEEN 4000 AND 4179 AND ID NOT IN (SELECT fallback_enchant_id FROM mythic_plus_upgrade_ladder)" 2>/dev/null || q "$WORLD_DB" "SELECT COUNT(*) FROM spellitemenchantment_dbc WHERE ID BETWEEN 4000 AND 4179")
if [ "$ENCH" != "0" ]; then echo "ABORT: spellitemenchantment_dbc 4000-4179 holds $ENCH rows from something else (sql/world/46_*.sql uses that range)."; exit 1; fi
NPC=$(q "$WORLD_DB" "SELECT COUNT(*) FROM creature_template WHERE (entry = 900010 AND name <> 'Keystone Keeper') OR (entry = 900011 AND name <> 'Sanguine Ichor') OR (entry = 900012 AND name <> 'Explosive Orb')")
if [ "$NPC" != "0" ]; then echo "ABORT: creature_template 900010-900012 is used by something else."; exit 1; fi
TXT=$(q "$WORLD_DB" "SELECT COUNT(*) FROM npc_text WHERE ID = 900010 AND text0_0 NOT LIKE 'Time bends for those who race it%'")
if [ "$TXT" != "0" ]; then echo "ABORT: npc_text 900010 is used by something else."; exit 1; fi
if [ $WITH_SPAWNS = 1 ]; then
  SP=$(q "$WORLD_DB" "SELECT COUNT(*) FROM creature WHERE guid BETWEEN 9900101 AND 9900499 AND id1 <> 900010")
  if [ "$SP" != "0" ]; then echo "ABORT: creature guids 9900101-9900499 are used by other spawns (change GUID_BASE in tools/gen_loot_pool.py)."; exit 1; fi
fi

BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
echo "== backing up to $BK/ (this can take a minute)"
for db in "$WORLD_DB" "$CHAR_DB" "$AUTH_DB"; do mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"; done
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/characters/40_mythic_plus_characters.sql "$CHAR_DB"
imp sql/world/40_mythic_plus_tables.sql "$WORLD_DB"
imp sql/world/41_mythic_plus_dungeons_pool.sql "$WORLD_DB"
imp sql/world/42_mythic_plus_tier_items.sql "$WORLD_DB"
imp sql/world/43_mythic_plus_npcs_items.sql "$WORLD_DB"
[ $WITH_SPAWNS = 1 ] && imp sql/world/44_mythic_plus_spawn_examples.sql "$WORLD_DB"
[ $KEEP_POOL = 0 ] && imp sql/world/45_mythic_plus_bonus_pool.sql "$WORLD_DB"
imp sql/world/46_mythic_plus_upgrade_ladder.sql "$WORLD_DB"
echo "== tier items generated: $(q "$WORLD_DB" "SELECT COUNT(*) FROM item_template WHERE description LIKE 'Mythic+ Tier _ - item level %'")"
echo "done. Restart the worldserver and delete the client's Cache/WDB folder."
echo "Rollback: sql/world/49_rollback_mythic_plus_world.sql and sql/characters/49_rollback_mythic_plus_characters.sql"
