#!/usr/bin/env bash
# Imports the package's SQL in the right order. Backs up the three databases first.
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--with-ahbot] [--with-spawns]
# Defaults: DB names acore_world / acore_characters / acore_auth. Override: WORLD_DB=... CHAR_DB=... AUTH_DB=...
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}; CHAR_DB=${CHAR_DB:-acore_characters}; AUTH_DB=${AUTH_DB:-acore_auth}
WITH_AHBOT=0; WITH_SPAWNS=0
for a in "$@"; do case $a in --with-ahbot) WITH_AHBOT=1;; --with-spawns) WITH_SPAWNS=1;; *) echo "unknown option $a"; exit 1;; esac; done
BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
echo "== backing up to $BK/ (this can take a minute)"
for db in "$WORLD_DB" "$CHAR_DB" "$AUTH_DB"; do mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"; done
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/characters/20_blackmarket_tables.sql "$CHAR_DB"
imp sql/world/20_blackmarket_npc.sql "$WORLD_DB"
imp sql/world/21_blackmarket_pool_seed.sql "$WORLD_DB"
if [ $WITH_AHBOT = 1 ]; then
  # needs mod-ah-bot's own tables (mod_auctionhousebot, mod_auctionhousebot_disabled_items) to exist already
  imp sql/world/10_ahbot_rare_mounts.sql "$WORLD_DB"
  imp sql/world/11_ahbot_quotas.sql "$WORLD_DB"
fi
[ $WITH_SPAWNS = 1 ] && imp sql/world/22_blackmarket_spawn_examples.sql "$WORLD_DB"
echo "done. Copy lua_scripts/blackmarket.lua next to your worldserver (lua_scripts/), restart worldserver."
