#!/usr/bin/env bash
# Imports the Kael'thas permanent-weapons SQL. Backs up the three databases first
# (same convention as the Ashbringer / Black Market packages).
#   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh [--with-characters]
# Defaults: DB names acore_world / acore_characters / acore_auth.
# Override: WORLD_DB=... CHAR_DB=... AUTH_DB=...
# --with-characters also zeros leftover item_instance.duration on already-looted
# copies (optional; a relog after worldserver restart does the same).
set -euo pipefail
cd "$(dirname "$0")/.."
MYSQL_OPTS=${MYSQL_OPTS:-"-uacore -p"}
WORLD_DB=${WORLD_DB:-acore_world}
CHAR_DB=${CHAR_DB:-acore_characters}
AUTH_DB=${AUTH_DB:-acore_auth}
WITH_CHAR=0
for a in "$@"; do case $a in --with-characters) WITH_CHAR=1;; *) echo "unknown option $a"; exit 1;; esac; done
BK=backup-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
echo "== backing up to $BK/ (this can take a minute)"
for db in "$WORLD_DB" "$CHAR_DB" "$AUTH_DB"; do
  mysqldump $MYSQL_OPTS --single-transaction "$db" | gzip > "$BK/$db.sql.gz"
done
imp() { echo "== $2 <- $1"; mysql $MYSQL_OPTS "$2" < "$1"; }
imp sql/world/10_kaelthas_weapons_permanent.sql "$WORLD_DB"
if [ "$WITH_CHAR" = 1 ]; then
  imp sql/characters/10_clear_existing_duration.sql "$CHAR_DB"
fi
echo "done. Restart worldserver, then delete the client Cache/WDB folder."
echo "Optional (when you next rebuild): apply patches/boss_kaelthas_keep_weapons.patch to your AC fork."
