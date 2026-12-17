# Azshara Crater: design for playerbots

Status: design only. Nothing here is implemented, and nothing has been run in game.
Written 17 December 2026 from reading the code. Line numbers refer to the checkouts on this computer:
playerbots at /workspace/wow-blackmarket-research/mod-playerbots (commit b239315) and the Azshara Crater
package at /workspace/repos/azerothcore-custom/azshara-crater/.

## 1. Goal

A bot in Azshara Crater (map 37, battleground type 20, queue 16) should play the objectives the way a
player would under Eye of the Storm rules:

- go to bases and stand inside the 50 yd capture circle until the base belongs to its team;
- pick up the center flag (or a dropped flag), or help the team's flag carrier;
- if it carries the flag, take it to a base its team holds and stand within 6 yd of that base's centre so it is turned in;
- go after the enemy flag carrier when it is near;
- defend bases its team holds when there is nothing better to do;
- come back from the graveyard and return to an objective.

"Playing" here means scripted tactics, like the existing Eye of the Storm bot tactics. It does not mean
learning. An optional learning layer is described in section 6.

Today a bot in Azshara Crater only fights whoever is nearby. The Azshara README says the same.

## 2. What playerbots already has for Eye of the Storm

### 2.1 Turning the battleground tactics on

| Where | What it does | For Azshara |
|---|---|---|
| src/Bot/Factory/AiFactory.cpp:684 | adds the "battleground" strategy to the non-combat engine only if bgType <= BATTLEGROUND_EY (7) or bgType == BATTLEGROUND_IC (30) | type 20 is neither, so the strategy is never added |
| src/Bot/Factory/AiFactory.cpp:480, :697 | adds the "eye" strategy only for BATTLEGROUND_EY, in the combat and non-combat engines | not added for type 20 |
| src/Ai/Base/Strategy/BattlegroundStrategy.cpp:71-77 | "battleground" strategy: "bg waiting" -> "bg move to start"; "bg active" -> "bg move to objective"; "often" -> "bg check objective"; "dead" -> "bg reset objective force" | can be reused as-is if a type 20 branch exists inside the tactics |
| src/Ai/Base/Strategy/BattlegroundStrategy.cpp:114-122 | "eye" strategy: "bg check flag", "bg use buff", "attack enemy flag carrier" when the enemy carrier is near, and "player has flag" -> "bg move to objective" at emergency priority | the same four triggers fit Azshara |

### 2.2 The Eye of the Storm tactics themselves

All in src/Ai/Base/Actions/BattleGroundTactics.cpp unless noted.

- Lines 96-101: hardcoded Eye of the Storm waiting, retreat and graveyard-camping positions.
- Lines 1289-1301: EY_AttackObjectives (node, flag object, area trigger per base) and EY_NodePositions (hardcoded coordinates).
- BGTactics::Execute (1657): picks vPaths_EY and vFlagsEY for EY (1705-1710). Any other type falls into the default branch (1717-1720), which calls botAI->ResetStrategies() and returns false. So simply adding the "battleground" strategy for type 20 would make bots drop their strategies. This is the main trap.
- moveToStart (1821): the EY branch (1897-1909) is commented out, so EY bots wait where they spawn.
- selectObjective (2137), EY case (2869-3203): casts bg to BattlegroundEY, reads ownership with GetCapturePointInfo(node)._ownerTeamId, and chooses in this order:
  1. If the bot carries the flag: go to the nearest owned base. If the team owns none, go to a retreat spot near its own start. The EY carrier also fakes an area trigger packet to turn the flag in (2952-2958).
  2. A base the team does not own within 125 yd.
  3. 20% of the time, a nearby enemy.
  4. Defenders (role below 2-4 depending on team plan): chase the enemy carrier, else escort the friendly carrier, else go to the flag if it is spawned, else sometimes defend an owned front base.
  5. "Flag focus" team plan: chase the enemy carrier or take the flag if the team owns a base, else go to the nearest unowned base.
  6. Team plan decides which bases to attack: front, back, or all four; pick a random unowned one.
  7. If the team owns all four, camp the enemy graveyard.
- moveToObjective (3549): if the objective is more than 100 yd away and ignoreDist is false, it returns false so a route can be tried. In Execute (1792-1793) EY skips routes and goes straight to the objective.
- selectObjectiveWp (3601): the EY jump down from the start platforms (eyJumpDown, 1609) is specific to EY's terrain.
- resetObjective (3864): clears the objective, sometimes changes "bg role" (1% for EY).
- atFlag (4480): the flag pickup. For EY it looks at "nearest game objects no los" within 25 yd (4520-4527), finds an object whose entry is in vFlagsEY or is the center flag, and for the center flag casts SPELL_CAPTURE_BANNER (4834-4863). It also handles the dropped flag with CMSG_GAMEOBJ_USE (4866-4872).
- useBuff (4995): picks up speed, regeneration or berserk buffs.

Other files:

- src/Script/Playerbots.cpp:567-597: on battleground start, picks a random team plan per team. EY has four plans (EY_STRATEGY_BALANCED, FRONT_FOCUS, BACK_FOCUS, FLAG_FOCUS, BattleGroundTactics.h:57-61).
- src/Ai/Base/Value/PvpValues.cpp:361-390: "enemy flag carrier" / "team flag carrier" read BattlegroundEY::GetFlagPickerGUID() only for EY.
- src/Ai/Base/Trigger/PvpTriggers.cpp:161-183: PlayerHasFlag::IsCapturingFlag for EY: true when the bot carries the flag and its team owns at least one base. This makes the carrier keep running to its objective while in combat (Execute 1776).
- src/Ai/Base/Actions/ChooseTargetActions.cpp:29 and src/Ai/Base/Trigger/PvpTriggers.cpp:244: attacking the enemy carrier uses the "enemy flag carrier" value, so they work once that value knows Azshara.
- Death: DeadStrategy.cpp:14-17 releases the spirit; bot ghosts wait for the spirit healer (FollowActions.cpp:295, ReviveFromCorpseAction.cpp:23). This is not battleground-specific.
- Joining: BattleGroundJoinAction.cpp:378 and RandomPlayerbotMgr.cpp:1113 loop over all queue ids below MAX_BATTLEGROUND_QUEUE_TYPES (20), so queue 16 is seen. Bots can fill Azshara matches when a player queues, as the README says.

### 2.3 What can be reused and what must change

Can be reused without change: the strategy/trigger wiring idea, the "bg role" value, the flag carrier values' shape, the carrier attack action, death handling, movement (MoveTo/MoveNear with PathGenerator), useBuff.

Must change or be written new:

- Type 20 must be recognised in AiFactory (two places), otherwise no tactics run.
- Everything that casts to BattlegroundEY must read BattlegroundAZ instead. EY's GetCapturePointInfo does not exist on BattlegroundAZ; ownership is GetPointOwner(point).
- EY positions and routes are hardcoded for map 566. Azshara positions come from the database table azshara_crater_position.
- EY carriers turn in the flag with an area trigger. Azshara has no area triggers; turn-in is automatic within 6 yd (2D, within 10 yd height) of an owned base centre (BattlegroundAZ.cpp:302-323).
- EY base capture in atFlag uses a capture spell on a flag object. In Azshara, capture is a server-side distance check every 2 s within 50 yd of the base centre, counting up to 5 net players (BattlegroundAZ.cpp:248-300). Bots only need to stand there.
- BGTactics::Execute resets strategies for unknown types, so type 20 needs its own path through it or its own action.

Recommendation: write a separate action class for Azshara (for example "bg azshara tactics") in new files, instead of adding EY-style branches inside the 5400-line BattleGroundTactics.cpp. It keeps EY behaviour untouched and keeps the Azshara logic readable. It can still reuse BGTactics helpers where they are public.

## 3. First playable bot logic

### 3.1 Inputs the bot reads

- Match status: STATUS_WAIT_JOIN (preparation) or STATUS_IN_PROGRESS.
- For each base 0-3: owner (neutral, Alliance, Horde) from BattlegroundAZ::GetPointOwner.
- Number of bases each team owns, from GetOwnedPoints.
- Flag carrier GUID from Battleground::GetFlagPickerGUID (overridden by BattlegroundAZ).
- Dropped flag GUID from BattlegroundAZ::GetDroppedFlagGUID.
- Center flag object: bg->GetBGObject(AZ_OBJECT_FLAG_CENTER).
- Positions: sAzsharaCrater->Get(AZ_POS_...) for starts, flag_center, the four base centres, graveyards.
- Radii: sAzsharaCrater->captureRadius (50) and flagCaptureRadius (6).
- Team scores: Battleground::GetTeamScore.

The capture progress bar (_barStatus) and per-base player counts are private today (see 4.2).

### 3.2 Roles

Each team of up to 15 bots gets fixed roles at the start of the match, assigned by a stable order (for example sorted by GUID) so they do not reshuffle every few seconds:

| Role | Count (of 15) | Job |
|---|---|---|
| Base attackers | 8 | take the two bases on the team's side first, then the far bases |
| Flag runners | 3 | take the center flag, carry it to an owned base |
| Defenders | 3 | stay at owned bases, react to enemies near them |
| Roamer | 1 | hunt the enemy carrier, otherwise help the weakest point |

Healers should be spread across roles rather than put in one role. If the team has fewer than 15, scale the counts down but always keep at least one flag runner and one defender per owned base when possible.

Which bases are "on the team's side" is not known until positions are recorded. The design does not assume it. At runtime each team can sort the four bases by distance from its own start; the two closest are its near bases.

Roles change only on clear events: a flag runner dies (another flag runner or the roamer takes over), or the team owns all four bases (attackers become defenders or roamers).

### 3.3 Preparation (STATUS_WAIT_JOIN)

Do nothing special. Stay where spawned. There are no doors; the core moves anyone farther than 30 yd from the start back (battleground_template.StartMaxDist = 30).

When the match starts, each bot picks its first objective from its role.

### 3.4 Objective choice per role

Re-evaluate every few seconds, or at once when something changes (a base changes owner, the flag is picked up, dropped or turned in, the bot respawns).

Flag carrier (whoever holds the flag, regardless of role):
1. If the team owns at least one base: go to the owned base centre nearest to the bot. Move to within about 3 yd of the centre, well inside the 6 yd turn-in radius. The turn-in happens by itself.
2. If the team owns no base: go to the near base that is closest to being taken, or to the team's own start area, and stay with teammates until a base is captured.
3. While carrying, keep moving even in combat, like EY does through PlayerHasFlag::IsCapturingFlag.

Flag runners:
1. If an enemy carries the flag and is within about 100 yd: attack the carrier (already handled by the "eye"-style trigger).
2. If a teammate carries the flag: follow within about 15-20 yd and fight enemies near the carrier.
3. If the flag is dropped: go to the dropped flag and use it (only if the bot does not have the "recently dropped flag" debuff).
4. If the center flag is spawned and the team owns at least one base, or is about to: go to the flag and use it.
5. Otherwise help at the nearest base the team does not own.

Base attackers:
1. If within the capture radius of a base the team does not own and enemies are there: fight them (combat logic does this).
2. Go to the chosen base and stand within about 15 yd of its centre, spread out a little so area damage does not hit everyone.
3. Choose the base: first an unowned near base; if both near bases are owned, an unowned far base; prefer a base where teammates are already standing if it is not yet owned.
4. Once the base is owned, stay until it is safely owned (for example 10 s with no enemies inside the radius), then pick the next base.

Defenders:
1. If an enemy is inside the capture radius of an owned base the defender is assigned to: go there and fight.
2. If an enemy carrier is heading for an owned base: intercept.
3. Otherwise stand at the assigned owned base, within the capture radius.
4. If the team owns no base: act as a base attacker.

Roamer:
1. Enemy carrier anywhere the bot can see: chase it.
2. Otherwise go to the base where the team is outnumbered, or escort the friendly carrier.

When every base is owned by the team, attackers and the roamer move to the enemy's near bases or the center flag; there is no need for EY's graveyard camping in the first version.

### 3.5 Base capture by standing in the radius

- No click and no spell. The bot moves to a point within the capture radius and stops.
- The bot must not be stealthed or invisible, because CanCaptureTowerPoint() excludes those (Player.cpp:13634). A stealthed bot that is capturing should drop stealth.
- Being mounted or in combat does not matter for counting.
- A bot inside the radius should not walk away to chase an enemy far outside it. Chasing should stop at the edge of the radius unless the bot is a roamer. This can be done with a multiplier that blocks movement actions away from the base while capturing, similar to the Warsong multiplier in BattlegroundStrategy.cpp.

### 3.6 Flag pickup

- Center flag stand 184141: use the game object (CMSG_GAMEOBJ_USE) from within interaction distance, dismounted. In EY, playerbots casts SPELL_CAPTURE_BANNER on the center flag (atFlag 4834-4863). Which method works on map 37 depends on the flag stand's object type and the core patch (patches/core_azshara_crater_flag.patch adds type 20 to the FLAGSTAND branch of Spell::EffectOpenLock). This must be checked on the test realm with a real player first; the bot should copy whatever works for a player.
- Dropped flag 184142: use the game object. The module forwards it to BattlegroundAZ::EventPlayerClickedOnFlag (AzsharaCraterScripts.cpp:123-127).
- The click is accepted only if the match is in progress, nobody holds the flag, and the player is within 10 yd (BattlegroundAZ.cpp:425).
- A bot that recently dropped the flag cannot use battleground objects (SPELL_RECENTLY_DROPPED_FLAG, Player.cpp:13624-13629).

### 3.7 Flag carry and turn-in

- The carrier's objective is an owned base centre, as in 3.4.
- Nothing is clicked at the base. Every 250 ms the module turns the flag in if the carrier is within flagCaptureRadius (6 yd, 2D) and within 10 yd height of an owned base centre.
- If the base is lost while the carrier is on the way, choose another owned base, or fall back as in 3.4.
- Paths must not stop just outside 6 yd. Move to the centre itself, not to a random point 5 yd away as EY does (selectObjective 2948).

### 3.8 Defense

Defenders stand inside the capture radius of an owned base. Because capture depends on the net number of players inside 50 yd, a defender standing there directly slows or stops an enemy capture.

### 3.9 Death and respawn

- Use the existing death handling: release the spirit, wait for the spirit healer.
- The graveyard is chosen by BattlegroundAZ::GetClosestGraveyard (BattlegroundAZ.cpp:555-580): the nearest of the team's start and the bases the team owns. No bot change needed.
- After respawn the bot forgets its old objective and chooses again by role.

### 3.10 Movement

- First version: move directly to the objective with the core pathfinder (PathGenerator), the same way MoveTo works. No hand-made routes.
- This needs movement maps (mmaps) for map 37 on the server. Without them, bots walk in straight lines and can get stuck on cliffs or water.
- If direct movement gets stuck somewhere, record route points for that stretch later, the same way EY routes were made. That is a later step, after watching bots play.

### 3.11 Priorities

Follow the bands in .agents/docs/ai-engine.md: objective movement at ACTION_BG (1) so combat, interrupts and survival still win; the carrier's movement at ACTION_EMERGENCY like EY's "player has flag" rule, so the carrier does not stop to fight.

## 4. Where the changes land

### 4.1 Playerbots

| File | Change |
|---|---|
| src/Bot/Factory/AiFactory.cpp:684 | also add "battleground" when bgType == 20 |
| src/Bot/Factory/AiFactory.cpp:480 and :697 | add a new "azshara" strategy when bgType == 20 |
| src/Ai/Base/Strategy/BattlegroundStrategy.h/.cpp | add AzsharaStrategy, modelled on EyeStrategy (lines 114-122) |
| src/Ai/Base/StrategyContext.h | register "azshara" |
| new src/Ai/Base/Actions/AzsharaTactics.h/.cpp | the action: role assignment, objective choice, movement, flag use, staying in the capture radius |
| src/Ai/Base/ActionContext.h | register the new action name(s) |
| src/Ai/Base/Actions/BattleGroundTactics.cpp:1717 | make sure the default branch that resets strategies is not reached for type 20 (it is only reached through "bg move to objective"; the Azshara strategy should queue its own action instead) |
| src/Ai/Base/Value/PvpValues.cpp:361 | flag carrier values: also handle type 20 through Battleground::GetFlagPickerGUID |
| src/Ai/Base/Trigger/PvpTriggers.cpp:161 | PlayerHasFlag::IsCapturingFlag: also handle type 20 using GetOwnedPoints(team) |
| src/Script/Playerbots.cpp:588 | optional, only for the later team plans or learning: pick a plan for type 20 |

Type 20 is not a named constant in the core. Playerbots can compare with BattlegroundTypeId(20), or include the Azshara module's BattlegroundAZ.h, which defines BATTLEGROUND_AZ.

Build link: all modules are built together, and modules/CMakeLists.txt adds every module's include folders to the modules target (lines 307-310), so playerbots should be able to include "mod-azshara-crater/src/BattlegroundAZ.h". Not tested. This makes playerbots depend on the Azshara module being present; if it should stay optional, guard it with a compile check, or keep type 20 and the needed queries behind a small interface.

### 4.2 What the Azshara module must expose

Already public in BattlegroundAZ.h:
- GetPointOwner(point), GetOwnedPoints(team)
- GetFlagPickerGUID(), GetDroppedFlagGUID()
- object index constants such as AZ_OBJECT_FLAG_CENTER
- AzsharaCraterData: Get(index), captureRadius, flagCaptureRadius, PositionsReady()

Useful additions (small, read-only):
- GetFlagState(): on base, on player, on ground (_flagState is private). The dropped flag GUID covers the ground case, but the state is clearer.
- GetBarStatus(point): capture progress, so bots can prefer a base that is close to being taken.
- GetPlayersAtPoint(point, team): how many players of each team are inside the radius, so roles can balance.
- IsAzsharaReady(): positions recorded and enabled.

None of these are required for the first version; they make later tuning easier.

## 5. Dependencies

1. Recorded positions. All 11 required keys must be marked with .azshara mark (POSITIONS.md). Until then no match is created. Bot logic cannot be tested before this.
2. Movement maps for map 37 in the server's mmaps folder. The extractor folders on this computer are empty, so this could not be checked.
3. The core flag patch, for picking up the center flag. Without it bases and scoring work, but nobody can carry the flag.
4. The DBC/client patch, so a match can be started and watched.
5. Level bracket 61-80 by default. While the realm is at level 60 Classic, no one, bots included, can queue unless the bracket is lowered (README "Level bracket").
6. A test realm separate from the live realm, as agreed earlier.

## 6. Optional later stage: self-learning

Not part of the first logic. Only useful after bots play the objectives and matches can be run bot-only.

- What it chooses among: decisions the hand-written logic already makes, starting with one: the team plan (for example balanced, near bases first, far bases first, flag focus). Later, role counts, or which base to attack next.
- What it records, per match and team: the choice made, win or loss, final scores, bases held over time, flags captured, carrier deaths.
- How it learns: keep a score per choice in a SQL table in the playerbots database. Pick the best-scoring choice most of the time, and a less-used one now and then. Update the score after each match.
- Check: compare its win rate against the current random pick over many bot-only matches before letting it choose more.
- Limits: it cannot invent movement, flag use or fighting. Those stay hand-written.
- Scope: it only scores choices inside Azshara Crater. It does not apply to questing, travel, dungeons, raids or other battlegrounds by itself. The scoring method could be reused elsewhere, but each activity needs its own actions and its own measure of success.

## 7. Suggested patch order

1. Positions recorded, DBC patch made, a match played by real players on the test realm. Confirms capture, flag pickup method, turn-in and graveyards.
2. Azshara module: add the small read-only getters (optional).
3. Playerbots: recognise type 20 in AiFactory, add the "azshara" strategy, and a tactics action that only sends base attackers to bases and keeps them in the radius. Check that bases get captured.
4. Flag runners: pick up the flag, carry it to an owned base, turn-in. Carrier keeps moving in combat.
5. Flag carrier values and PlayerHasFlag for type 20, so bots attack the enemy carrier and the carrier keeps running.
6. Defenders, roamer, dropped flag, role changes.
7. Watch bot matches; add route points only where bots get stuck.
8. Optional: team plans, then the learning layer.

Each step as a separate patch file against playerbots, like the Azshara core patch, so it can be re-applied after playerbots updates.

## 8. Open questions and unverified points

1. How a player picks up the center flag on map 37 (use, or SPELL_CAPTURE_BANNER channel) has not been seen in game. The bot pickup must match it.
2. Whether map 37 has movement maps on the server is unknown; the extractor folders here are empty.
3. Whether the terrain lets bots walk directly between starts, bases and the flag is unknown until positions are recorded and bots are watched.
4. Preparation distance: StartMaxDist 30 is stored as 30 yards. BattlegroundMgr.cpp:516 squares it on load (dist * dist), and Battleground.cpp:357 compares the squared distance against that, so the limit is 30 yd as the SQL comment says.
5. Whether playerbots can include the Azshara module header in the actual build was not tested.
6. Which bases are near each team's start is unknown until positions are recorded; the design computes it at runtime.
7. Bot fill: bots join queue 16 to fill matches when a real player queues. Whether bot-only Azshara matches can be started for learning tests has not been checked.
8. Nothing in this design has been compiled or run.
