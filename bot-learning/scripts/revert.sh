#!/bin/sh
# Remove the bot-learning patch from a mod-playerbots checkout.
# Usage: scripts/revert.sh /path/to/azerothcore/modules/mod-playerbots
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
TARGET="${1:?usage: revert.sh /path/to/modules/mod-playerbots}"
cd "$TARGET"
git apply -R --check "$HERE/patches/0001-bot-learning-mod-playerbots.patch"
git apply -R "$HERE/patches/0001-bot-learning-mod-playerbots.patch"
rmdir src/Ai/Learning 2>/dev/null || true
echo "Reverted. Re-run cmake and rebuild worldserver. The Playerbots.Learning.* lines in playerbots.conf are then ignored; delete them if you like."
echo "To also delete the learned data: run sql/rollback.sql on the playerbots database with the server stopped."
