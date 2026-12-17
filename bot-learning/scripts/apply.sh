#!/bin/sh
# Apply the bot-learning patch to a mod-playerbots checkout.
# Usage: scripts/apply.sh /path/to/azerothcore/modules/mod-playerbots
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
TARGET="${1:?usage: apply.sh /path/to/modules/mod-playerbots}"
cd "$TARGET"
git apply --check "$HERE/patches/0001-bot-learning-mod-playerbots.patch"
git apply "$HERE/patches/0001-bot-learning-mod-playerbots.patch"
echo "Applied. Re-run cmake (new source folder src/Ai/Learning) and rebuild worldserver."
echo "Then copy the Playerbots.Learning.* block from conf/playerbots-learning.conf.snippet into your playerbots.conf."
