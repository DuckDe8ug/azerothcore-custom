#!/usr/bin/env bash
# Offline test of lua_scripts/legendary_ranks.lua against a THROW-AWAY MariaDB/MySQL. Never run against your live DB.
# 1) scratch server, e.g.:  mariadb-install-db --datadir=/tmp/mdb/data --auth-root-authentication-method=normal
#                           mariadbd --datadir=/tmp/mdb/data --socket=/tmp/mdb/sock --pid-file=/tmp/mdb/pid &
# 2) acore_world needs AzerothCore's item_template + item_dbc + quest_template + creature tables and this package's
#    sql/world/3*.sql; acore_characters needs sql/characters/30_legendary_rank_log.sql
# 3) LR_MYSQL="mariadb -S /tmp/mdb/sock -uroot" ./test/run.sh       (lua5.3, lua5.4 or luajit)
set -euo pipefail
cd "$(dirname "$0")/.."
LUA=${LUA:-$(command -v lua5.4 || command -v lua5.3 || command -v luajit || command -v lua)}
LUAC=${LUAC:-$(command -v luac5.4 || command -v luac5.3 || command -v luac || true)}
[ -n "$LUAC" ] && for f in lua_scripts/*.lua; do "$LUAC" -p "$f"; done && echo "luac -p: ok"
exec "$LUA" test/run_tests.lua
