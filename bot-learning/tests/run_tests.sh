#!/bin/sh
# Offline unit test: no game, no database needed.
set -e
cd "$(dirname "$0")"
${CXX:-g++} -std=c++17 -O2 -Wall -Wextra -Werror -I../files/src/Ai/Learning test_learning_table.cpp -o /tmp/bot_learning_test
/tmp/bot_learning_test
