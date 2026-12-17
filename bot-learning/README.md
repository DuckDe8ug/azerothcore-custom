# bot-learning: self-learning DPS target choice for mod-playerbots

First self-learning experiment for the playerbots server. DPS bots learn which
enemy to attack when two or more enemies are up. It is a separate package:
it does not touch the other custom mods or the test pack, and it has its own
config block, SQL and rollback.

Nothing here has been run in game yet. See "What has and hasn't been checked".

## What it does

Playerbots picks a DPS target with hand-written rules in
`src/Ai/Base/Value/DpsTargetValue.cpp`. The learner does not replace
those rules. When an eligible DPS bot has 2 or more valid enemies, it picks one
of four **policies** for the current **situation**, and the policy picks the
target:

| # | Policy | What it attacks |
|---|--------|-----------------|
| 0 | default | The existing playerbots rule, unchanged (caster / combo / general strategies) |
| 1 | lowest-health | Enemy with the lowest current health; ties go to the nearer one |
| 2 | threat-gap | "Closest to killing someone": enemies hitting a non-tank player first, the one whose victim has the lowest health % wins. If no enemy is on a non-tank, it falls back to the existing `FindMaxThreatGapTargetStrategy::CalcThreatGap` value (largest wins) |
| 3 | nearest | Nearest enemy |

Always unchanged, whatever the policy:

- The raid-icon target (RTI) is checked before the learner runs, so a marked target still wins exactly as before.
- High-priority targets (skull icon, "prioritized targets" from raid strategies) still win inside every policy, using the same `IsHighPriority` check.
- The moon-marked (crowd control) target is still skipped, and strategy target exclusions still apply.
- If a learned policy finds no target, the default rule runs.

**Situations** (12, kept coarse on purpose):

- enemies: 2, 3-4, 5+ (fewer than 2: the learner does nothing)
- role: melee, or ranged/caster (`PlayerbotAI::IsRanged`)
- the bot's current target: alive, or dead/none

**Who learns:** playerbots (not real players or self-bots) that are not tanks or
healers, not in a battleground or arena, and, by default, in a group.

**How it learns.** For each situation and policy it stores a use count and an
average fight score: 12 x 4 = 48 rows at most, and it never grows. The first time a
situation comes up in a fight, the bot picks the best-scoring policy so far
(only policies with at least `MinSamples` uses count; otherwise the default rule).
With probability `Epsilon` (default 0.10) it tries one of the other three instead.
The choice sticks for that situation for the rest of the fight, so bots don't
flip-flop between policies every tick.

When the fight ends (left combat and stayed out for `CombatGraceMs`, so chain pulls
count as one fight), the fight score is added to every (situation, policy)
pair used in that fight:

```
score = -(TimeWeight * fight_seconds / max_enemies_seen)
        -(DeathWeight * group deaths during the fight)
        -(ThreatPullWeight * enemies that turned on the bot while a tank in its group was alive)
```

Higher is better (0 is a perfect fight). Fights shorter than `MinFightSeconds` or
longer than `MaxFightSeconds` are not scored. "Group deaths" counts every
player death in the bot's group between fight start and the score, on any map.

**Storage.** Table `playerbots_learning_target` in the playerbots database. Loaded
when the feature first runs (the server creates the table if it's missing),
saved every `SaveIntervalSeconds` when something changed, and on clean shutdown.

**CPU.** Per target decision: one pass over the attackers list (which the
default rule does anyway), a mutex and a lookup in a 48-cell array. Per fight
end: a few additions. No neural network, no per-tick allocation beyond a small vector.

## How it hooks in, and why a patch

Target selection lives inside mod-playerbots (`DpsTargetValue::Calculate`), and the
policies need playerbots internals (`PlayerbotAI`, `FindTargetStrategy`, AI values). A
separate AzerothCore module can't reach in there without patching playerbots
anyway, so this is a patch against mod-playerbots that:

- adds 3 new files in `src/Ai/Learning/` (the learner, its scripts, and a game-free table header);
- adds the 3 policy strategies and a ~30-line hook in `DpsTargetValue.cpp`, right after the RTI check;
- adds 2 lines in `src/Script/Playerbots.cpp` to register the learner's world and player scripts;
- appends the `Playerbots.Learning.*` block to `conf/playerbots.conf.dist`.

908 added lines, 0 removed. Made against mod-playerbots commit `b239315` (2026-12-04)
and compiled against the Playerbot core fork (liyunfan1223/azerothcore-wotlk, `020e207`).

## Package contents

```
bot-learning/
  README.md                                this file
  BUILD-RESULT.md                          compile and test results
  patches/0001-bot-learning-mod-playerbots.patch   the whole change (git apply)
  files/                                   the patched/new files, for reading without applying
  conf/playerbots-learning.conf.snippet    config block to paste into playerbots.conf
  sql/install.sql                          creates the table (optional, server also creates it)
  sql/inspect.sql                          readable view of what was learned
  sql/reset.sql                            forget what was learned, keep the table
  sql/rollback.sql                         drop the table
  scripts/apply.sh, scripts/revert.sh      apply / remove the patch
  tests/test_learning_table.cpp, run_tests.sh   offline unit test, no game needed
```

## Install (test realm)

1. Stop the test worldserver. Back up the playerbots database if you like.
2. Apply the patch to the mod-playerbots checkout of the test server:
   `scripts/apply.sh /path/to/azerothcore/modules/mod-playerbots`
   (it runs `git apply --check` first and stops if it doesn't fit).
3. Re-run cmake (new source folder), then rebuild and install the worldserver.
4. Paste `conf/playerbots-learning.conf.snippet` into your `playerbots.conf`. The
   feature ships **off** (`Playerbots.Learning.Enable = 0`).
5. Optional: run `sql/install.sql` on the playerbots database (e.g. `acore_playerbots`).
6. Start the server. The log shows `bot-learning: target learning OFF` (or ON/FROZEN).

## Config options

| Option | Default | Meaning |
|--------|---------|---------|
| `Playerbots.Learning.Enable` | 0 | Master switch (see below) |
| `Playerbots.Learning.Freeze` | 0 | Keep using learned scores, stop learning (see below) |
| `Playerbots.Learning.Epsilon` | 0.10 | Share of new decisions that try a non-best policy |
| `Playerbots.Learning.MinSamples` | 5 | Uses a policy needs in a situation before it can be "best" |
| `Playerbots.Learning.TimeWeight` | 1.0 | Penalty per second of fight, divided by enemies |
| `Playerbots.Learning.DeathWeight` | 30.0 | Penalty per group death |
| `Playerbots.Learning.ThreatPullWeight` | 5.0 | Penalty per enemy pulled off a living tank |
| `Playerbots.Learning.SaveIntervalSeconds` | 300 | Save period (min 30) |
| `Playerbots.Learning.GroupOnly` | 1 | Only grouped bots learn/use it |
| `Playerbots.Learning.MinFightSeconds` | 3 | Shorter fights aren't scored |
| `Playerbots.Learning.MaxFightSeconds` | 300 | Longer fights aren't scored |
| `Playerbots.Learning.CombatGraceMs` | 2000 | Re-entering combat within this counts as the same fight |
| `Playerbots.Learning.LogDecisions` | 0 | Log every choice and scored fight (test realm only) |

All options are re-read on `.reload config`, so the switches and weights change
without a restart or recompile.

## The two switches

| Enable | Freeze | Behaviour |
|--------|--------|-----------|
| 0 | any | **Off.** Normal playerbots rules only. The table stays in the database but isn't read. |
| 1 | 0 | **Learning.** Uses the best policy so far, explores 10% of new decisions, updates and saves scores. |
| 1 | 1 | **Frozen.** Uses the saved scores greedily (no exploration). No updates, no saves. Bots keep the learned behaviour; the only overhead is the table lookup. |

Turning Enable off while running drops any half-recorded fights. Scores already
learned and not yet saved stay in memory and are saved at shutdown.

## Inspect what was learned

Run `sql/inspect.sql` on the playerbots database. It shows every row in readable
form, the policy a frozen bot would pick per situation, and totals per policy.
Quick look:

```sql
SELECT situation, enemy_bucket, ranged, target_alive,
       ELT(policy + 1, 'default', 'lowest-health', 'threat-gap', 'nearest') AS policy,
       uses, ROUND(avg_score, 2) AS avg_score
FROM playerbots_learning_target ORDER BY situation, avg_score DESC;
```

`situation = enemy_bucket*4 + ranged*2 + target_alive`; enemy_bucket 0 = 2 enemies, 1 = 3-4, 2 = 5+.
With `LogDecisions = 1` the "playerbots" log also shows each choice and fight score.

## Rollback

- **Just stop using it:** `Playerbots.Learning.Enable = 0` and `.reload config`. Normal rules immediately.
- **Forget what was learned:** stop the server, run `sql/reset.sql`.
- **Remove it completely:** stop the server, `scripts/revert.sh /path/to/modules/mod-playerbots`,
  re-run cmake, rebuild, then run `sql/rollback.sql` (drops the table; dump it first if you
  want to keep the data). Remove the `Playerbots.Learning.*` lines from playerbots.conf.
- If you later update mod-playerbots with git, revert this patch first (or stash it), then re-apply after the update.

## Test plan (test realm)

Keep it only if the frozen version beats the baseline.

0. **Offline test:** `tests/run_tests.sh` (needs only g++).
1. **Fixed pulls.** Pick a repeatable set: e.g. one dungeon with a fixed group (1 tank bot, 1 healer bot,
   3 DPS bots with fixed specs, you watching), the same 10-15 trash pulls with 2-6 mobs each. No raid
   marks during the test, or the RTI rule decides the target, not the learner.
2. **Baseline:** `Enable = 0`. Run the pulls 3 times or more. Record per pull: fight length,
   group deaths, and how often a DPS bot pulls aggro off the tank. Easiest way to get comparable numbers:
   run the baseline with `Enable = 1, Freeze = 1`, `LogDecisions = 1` and an **empty** table:
   every situation then falls back to the default rule (no policy has MinSamples), but each fight's score
   is still logged.
3. **Learn:** `Enable = 1, Freeze = 0`. Repeat the same pulls many times (aim for 20+ uses per
   policy in the common situations; check with `sql/inspect.sql`). Learning on a group of random bots
   that grind in the open world also feeds the table if `GroupOnly` allows it.
4. **Freeze:** `Freeze = 1`, `.reload config`. Run the same pulls as many times as the baseline.
5. **Compare** frozen against baseline: average fight score, fight length, deaths and aggro pulls.
   - Frozen better: keep it frozen (or keep learning slowly).
   - Not better: `Enable = 0`. Look at `sql/inspect.sql` to see which policy it preferred
     and whether the weights pushed it the wrong way (e.g. too little death penalty), adjust
     the weights, `sql/reset.sql` and try again.

## Known limits

- Deaths are counted per group, on any map, between fight start and score, so a death elsewhere in
  the group during the fight counts too. Threat pulls count each enemy once per fight.
- All bots share one table; there is no per-class or per-dungeon split (by design, to keep it small).
- Fight length depends on the pull as much as the policy; the per-enemy division only partly
  corrects that, so compare on the same fixed pulls.
- The "threat-gap" fallback reuses the existing `CalcThreatGap` code as-is. That code subtracts
  the enemy's threat toward itself (normally 0), so in practice it ranks enemies by the threat on their
  current victim. It only matters when no enemy is hitting a non-tank.
- The learner only sees what `DpsTargetValue` decides; class rotations, AoE target choice
  (`dps aoe target`), tanks and healers are untouched.
