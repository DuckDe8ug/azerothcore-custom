#!/usr/bin/env bash
# Imports the Ashbringer package SQL in order. Backs up the three databases first
# (same convention as the Black Market package).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--with-stats]
# Defaults: DB names acore_world / acore_characters / acore_auth.
# Override: WORLD_DB=... CHAR_DB=... AUTH_DB=...
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}
CHAR_DB=${CHAR_DB:-acore_characters}
AUTH_DB=${AUTH_DB:-acore_auth}
WITH_STATS=0
for a in "$@"; do case $a in --with-stats) WITH_STATS=1;; *) echo "unknown option $a"; exit 1;; esac; done
BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
echo "== backing up to $BK/ (this can take a minute)"
for db in "$WORLD_DB" "$CHAR_DB" "$AUTH_DB"; do
  mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"
done
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/world/10_ashbringer_quest.sql "$WORLD_DB"
if [ "$WITH_STATS" = 1 ]; then
  imp sql/world/11_ashbringer_stats.sql "$WORLD_DB"
fi
echo "done. Restart worldserver (and delete the client Cache/WDB folder if you imported --with-stats)."
