#!/usr/bin/env bash
# Offline test of lua_scripts/blackmarket.lua against a THROW-AWAY MariaDB/MySQL. Never run against your live DB.
# 1) start a scratch server, e.g.:  mariadb-install-db --datadir=/tmp/mdb/data --auth-root-authentication-method=normal
#                                   mariadbd --datadir=/tmp/mdb/data --socket=/tmp/mdb/sock --pid-file=/tmp/mdb/pid &
# 2) it needs acore_world (item_template + the repo's sql/world files) and acore_characters (sql/characters/01_*.sql)
# 3) BM_MYSQL="mariadb -S /tmp/mdb/sock -uroot" ./test/run.sh   (lua5.3, lua5.4 or luajit)
set -euo pipefail
cd "$(dirname "$0")/.."
LUA=${LUA:-$(command -v lua5.4 || command -v lua5.3 || command -v luajit || command -v lua)}
for f in lua_scripts/*.lua; do "${LUA/lua/luac}" -p "$f" 2>/dev/null || true; done
exec "$LUA" test/run_tests.lua
