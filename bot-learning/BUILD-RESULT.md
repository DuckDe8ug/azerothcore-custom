# Build and test results

Checked on Grok Bot's computer, 2026-12-17 (Riga time). Nothing has been run in game.

## Compile

- Core: Playerbot fork liyunfan1223/azerothcore-wotlk, commit 020e207 (2026-12-15), copied from the earlier
  build tree (/workspace/mythicplus/ac-pb, including its one local edit in MySQLConnection.cpp), with
  **only mod-playerbots** in modules/ (none of the other custom mods).
- mod-playerbots: commit b239315 (2026-12-04) with patches/0001-bot-learning-mod-playerbots.patch applied.
- Toolchain: g++ 14.2.0 (Debian), CMake 3.31.6, CMAKE_BUILD_TYPE=Release, APPS_BUILD=world-only,
  MODULES=static, SCRIPTS=static, WITH_WARNINGS=0.
- Result: `make worldserver` finished with exit code 0 ("Built target worldserver"), no errors.
  The linked worldserver contains AddBotLearningScripts, BotTargetLearning:: and the learned policy
  strategies (checked with nm).
- Separate warnings check: DpsTargetValue.cpp and BotTargetLearning.cpp compiled with -Wall -Wextra
  -fsyntax-only using the build's own flags: no warnings.
- The worldserver binary was not started against a database (no test realm on this computer), so
  the scripts, config loading and SQL from C++ have not run.

## Offline unit test (tests/run_tests.sh)

g++ -std=c++17 -Wall -Wextra -Werror. Result: 30085 checks, 0 failures. Covers:
- enemy buckets (fewer than 2 enemies -> no action; 2 / 3-4 / 5+), 12 unique situation ids that round-trip;
- running-average update, out-of-range ignored, table never grows past 48 cells;
- best policy needs MinSamples, default rule wins with no data and on ties;
- epsilon 0.10 over 200,000 draws: greedy 0.900, each other policy ~0.033; frozen and epsilon 0 never
  explore; epsilon 1 never picks the greedy one;
- fight score signs and weights;
- toy problem with noisy scores: learner settles on the truly best policy, frozen choice returns it.

## SQL

On a scratch MariaDB database (created and dropped afterwards): install.sql ran twice without error,
a REPLACE in the same form the server uses inserted rows, inspect.sql gave readable output and the
right best-policy per situation, reset.sql emptied the table, rollback.sql dropped it.

## Patch

`git apply --check` and apply.sh / revert.sh tested on a clean copy of mod-playerbots b239315:
applies cleanly, and reverting leaves the checkout clean.
