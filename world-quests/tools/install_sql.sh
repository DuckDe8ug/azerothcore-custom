#!/usr/bin/env bash
# Imports the mod-world-quests SQL in the right order. Backs up the databases first
# (same convention as the other packages in this repo).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--no-spawns] [--keep-pool] [--no-backup]
# Defaults: DB names acore_world / acore_characters. Override: WORLD_DB=... CHAR_DB=...
#   --no-spawns   do not place clerks/boards/fences (sql/world/54_wq_spawns.sql); place them yourself with .npc add / .gobject add
#   --keep-pool   do NOT re-import sql/world/52_wq_pool_seed.sql (use after you edited the pool; 53 is always re-run)
#   --no-backup   skip mysqldump (test databases only)
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}; CHAR_DB=${CHAR_DB:-acore_characters}
SPAWNS=1; KEEP_POOL=0; BACKUP=1
for a in "$@"; do case $a in
  --no-spawns) SPAWNS=0;;
  --keep-pool) KEEP_POOL=1;;
  --no-backup) BACKUP=0;;
  *) echo "unknown option $a"; exit 1;; esac; done

q() { mysql $MYSQL_OPTS -N -B "$1" -e "$2"; }
abort() { echo "ABORT: $1"; exit 1; }

# --- refuse to overwrite foreign rows that happen to use our IDs
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM item_template WHERE entry = 99100 AND name <> 'Black Market Mark'")" = 0 ] || abort "item_template 99100 belongs to something else (change it in sql/world/51, 53 and ITEM_MARK in src/WorldQuests.h)."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM creature_template WHERE (entry = 900020 AND name <> 'Bounty Board Clerk') OR (entry = 900021 AND name <> 'Black Market Fence') OR (entry BETWEEN 900050 AND 900059 AND name NOT LIKE 'World Quest Credit:%')")" = 0 ] || abort "creature_template 900020/900021/900050-900059 belongs to something else."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM gameobject_template WHERE entry = 900020 AND name <> 'Bounty Board'")" = 0 ] || abort "gameobject_template 900020 belongs to something else."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM npc_text WHERE ID BETWEEN 900020 AND 900022 AND text0_0 NOT LIKE 'Fresh bounties every day%' AND text0_0 NOT LIKE 'Marks, %' AND text0_0 NOT LIKE 'Nothing for sale right now%'")" = 0 ] || abort "npc_text 900020-900022 belongs to something else."
[ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN 911100 AND 911399 AND LogTitle NOT LIKE 'World Quest: %' AND LogTitle NOT LIKE 'Emissary: %'")" = 0 ] || abort "quest_template 911100-911399 contains quests that are not ours."

# --- integration report (nothing here is required)
has() { [ "$(q "$1" "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = '$1' AND TABLE_NAME = '$2'")" != 0 ]; }
if has "$WORLD_DB" custom_legendary_ranks; then echo "== legendary-ranks found: material era guard active"; else echo "== legendary-ranks table not found: rewards still follow wq_reward_pool states"; fi
if has "$WORLD_DB" custom_blackmarket_pool; then echo "== blackmarket pool found: the Fence will stock from it"; else echo "== blackmarket pool not found: the Fence has no stock until blackmarket is installed"; fi
if has "$CHAR_DB" mythic_plus_keystone; then echo "== mythic-plus-classic found: keystone rewards work if that module is compiled in"; else echo "== mythic-plus-classic tables not found: keystone rewards stay off"; fi
if [ "$(q "$WORLD_DB" "SELECT COUNT(*) FROM quest_template WHERE ID = 66001")" != 0 ]; then echo "== mod-individual-progression quests found: era gating by IP state"; else echo "== no IP quests: era gating by level"; fi

if [ $BACKUP = 1 ]; then
  BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
  echo "== backing up to $BK/ (this can take a minute)"
  for db in "$WORLD_DB" "$CHAR_DB"; do mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"; done
fi
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/characters/50_wq_characters.sql "$CHAR_DB"
imp sql/world/50_wq_tables.sql "$WORLD_DB"
imp sql/world/51_wq_npcs_items.sql "$WORLD_DB"
if [ $KEEP_POOL = 0 ]; then imp sql/world/52_wq_pool_seed.sql "$WORLD_DB"; fi
imp sql/world/53_wq_generate_quests.sql "$WORLD_DB"
if [ $SPAWNS = 1 ]; then imp sql/world/54_wq_spawns.sql "$WORLD_DB"; fi
echo "== quests generated: $(q "$WORLD_DB" "SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN 911100 AND 911399")"
echo "== clerks: $(q "$WORLD_DB" "SELECT COUNT(*) FROM creature WHERE id1 = 900020"), boards: $(q "$WORLD_DB" "SELECT COUNT(*) FROM gameobject WHERE id = 900020"), fences: $(q "$WORLD_DB" "SELECT COUNT(*) FROM creature WHERE id1 = 900021")"
echo "done. Restart the worldserver and delete the client's Cache/WDB folder."
echo "Rollback: sql/world/59_wq_rollback.sql and sql/characters/59_wq_rollback_characters.sql"
