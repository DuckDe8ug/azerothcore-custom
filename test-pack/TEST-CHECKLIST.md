# Test checklist (test realm only)

Tick each box as you go. Every command below is copied from the named mod's README, `tools/install_sql.sh`, config
or the repo `TESTING.md`. Paths are relative to this pack, unpacked for example at `~/wow-mods-test-pack`.
Each mod is installed, tested and (if needed) rolled back **on its own**. Do not combine their SQL or patches.

Legend: **Install** / **Enable & disable** / **Working looks like** / **Known limits** / **Rollback**.

---

## 0. Before you start

- [ ] The test realm from `TESTING.md` is built with the same Playerbot fork commit and the same modules as live, uses its own databases (`acore_world_test`, `acore_characters_test`, `acore_auth_test`) and its own ports, and runs under runit as `worldserver-test`.
- [ ] mod-ale is installed (needed by blackmarket and legendary-ranks). mod-ah-bot is installed only if you want the AH half of the Black Market.
- [ ] Baseline backup of the test databases taken (see START-HERE.md), and a copy of the test worldserver binary kept.
- [ ] A GM test account exists on the test realm, and a test client points at it.
- [ ] Point the installers at the **test** databases (`TESTING.md` section 5):

  ```bash
  export MYSQL_OPTS="-uacore_test -pCHANGE_ME -h127.0.0.1"
  export WORLD_DB=acore_world_test CHAR_DB=acore_characters_test AUTH_DB=acore_auth_test
  ```

- [ ] After each SQL import, restart the test worldserver: `sudo sv restart worldserver-test`. Check the log: `tail -f /var/log/azerothcore-test/world/current`.

### Install order (repo README "Install order")

1. **mod-ale** (and **mod-ah-bot** if you want AH listings).
2. **kaelthas-weapons**: install it *before* legendary ranks. The rank system upgrades those weapons, and if they still expire you cannot keep or upgrade them.
3. **blackmarket** and **ashbringer**: independent of each other and of the rank system. Either order is fine.
4. **legendary-ranks**. If you already imported ashbringer with `--with-stats`, first run `legendary-ranks/optional/restore_stock_ashbringer_stats.sql` so Ashbringer uses the full rank ladder instead of jumping to the top.
5. **mythic-plus-classic**: independent of the others. It is a C++ module, so the worldserver needs a rebuild.
6. **world-quests** after the others (C++ module, needs a rebuild). It needs the updated `mythic-plus-classic/mod-mythic-plus-classic/src/MythicPlusMgr.cpp` (the new keystone API) for keystone rewards, so **rebuild both modules together**. It works with any subset of the other packages.
7. **azshara-crater** is not part of this order. It is a first version: test it separately, later (section 7).
8. **bot-learning** is a patch to mod-playerbots, independent of the other packages (section 8).

---

## 1. kaelthas-weapons

Source: `kaelthas-weapons/README.md` section 4.

**Install**

- [ ] From the package root:

  ```bash
  MYSQL_OPTS="-uacore -pYOURPASSWORD -h127.0.0.1" ./tools/install_sql.sh
  ```

  (With the test exports from step 0 already set, `./tools/install_sql.sh` alone uses the test DBs.)
  Optional: add `--with-characters` to zero leftover `item_instance.duration` on copies that were already looted. A relog after the restart does the same.
- [ ] Restart the worldserver.
- [ ] On each client, delete the `Cache/WDB` folder so the tooltip drops the "Tempest Keep" / "Duration: 15 min" text.
- [ ] Optional, at the next core rebuild: apply `patches/boss_kaelthas_keep_weapons.patch` to the Playerbot fork:

  ```
  cd /path/to/your/azerothcore
  patch -p1 < /path/to/wow-kaelthas-weapons/patches/boss_kaelthas_keep_weapons.patch
  # then rebuild worldserver as you usually do
  ```

**Enable & disable**: there is no switch. The package is active once its SQL is imported. To turn it off, use the rollback below.

**Working looks like** (GM test):

- [ ] Give the items:

  ```
  .additem 30311
  .additem 30312
  .additem 30313
  .additem 30314
  .additem 30316
  .additem 30317
  .additem 30318
  .additem 30320
  ```

- [ ] Open the bundle (30320) and confirm you get Nether Spikes (30319).
- [ ] Equip a weapon, then teleport or hearth **out of Tempest Keep / The Eye** (map 550). The items are still in your bags or equipped and can still be used.
- [ ] Wait **15+ minutes**, relog, and confirm they are still there.
- [ ] Optional encounter check: go back into The Eye and go toward Kael (entry **19622**) until the intro fires, and/or kill him. The items survive.

**Known limits**: not verified on a live worldserver. The triggered-cast vs `disables` behaviour was not runtime-tested; the `spell_script_names` unbind is the reliable SQL fix. The weapons stay ilvl 175 until legendary ranks upgrades them. Already-looted copies keep whatever bound flag they were saved with.

**Rollback**: import `sql/world/19_rollback_kaelthas_weapons.sql` and restart the worldserver. Already-looted permanent copies are not deleted.

- [ ] Rolled back only if you need to undo it.

---

## 2. blackmarket

Source: `blackmarket/README.md` sections 4 and 5.

**Install**

- [ ] mod-ale is installed and configured (`ALE.Enabled=true`, `ALE.ScriptPath="lua_scripts"`). For the AH half, mod-ah-bot is installed and the worldserver has been started once so its own tables exist.
- [ ] Import. Use `--with-ahbot` only if mod-ah-bot is installed and its tables exist. Add `--with-spawns` for the example NPC spawns:

  ```bash
  MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh --with-ahbot          # add --with-spawns for the example spawns
  ```

  This runs, in order, `sql/characters/20_*`, `sql/world/20_`, `21_`, then (with `--with-ahbot`) `10_` and `11_`.
- [ ] Copy the Lua script:

  ```bash
  mkdir -p $INST/bin/lua_scripts && cp lua_scripts/blackmarket.lua $INST/bin/lua_scripts/
  ```

  On the test realm, `$INST` is the test install (`/opt/azerothcore-test`).
- [ ] Restart the worldserver. The log should show `[BlackMarket] loaded: 4 items per 24h, NPC entry 900001`.
- [ ] Put the NPC in the world with `.npc add 900001`, or use `22_blackmarket_spawn_examples.sql`.

**Enable & disable**: the script has no on/off switch; its settings are in the `CONFIG` table at the top of `lua_scripts/blackmarket.lua` (edit, then `.reload ale`). To take it out, remove `blackmarket.lua` from `lua_scripts/` and restart. For the AH half, `19_rollback_ahbot_rare_mounts.sql` undoes `10_`.

**Working looks like**:

- [ ] Run these:

  ```
  .modify money 2000000000           # 200,000g in copper (your own char)
  .npc add 900001                    # spawn the NPC here
  .bm status                         # GM command from the script: active auctions, next rotation
  .bm rotate                         # post a new batch now (respects MAX_ACTIVE and cooldown)
  .bm settle                         # settle everything that has already ended
  .reload ale                        # reload the Lua script after editing it (or restart)
  .additem 49283                     # check that a mount's model/icon show (one per family)
  .ahbotoptions help                 # mod-ah-bot runtime commands (minitems / maxitems / percentages)
  ```

- [ ] Quick end-to-end test: set `DURATIONS_HOURS = { 0.02 }` (72 s) and `ROTATION_HOURS = 0.05` in the script, then `.reload ale`, `.bm rotate`, talk to the NPC and bid with two characters. The outbid loser's gold comes back by mail right away, and the winner gets the item by mail when the auction ends. Then set the values back.
- [ ] Inspect: `SELECT * FROM acore_characters.custom_blackmarket_auction ORDER BY id DESC;` and `custom_blackmarket_bid_log` (use the test characters DB name).
- [ ] AH half: check the AH in Booty Bay and the faction cities for the mounts after one or two bot cycles.

**Known limits**: not run on a real worldserver. Playerbots do not bid. The BoP to BoE flip needed by mod-ah-bot makes those mounts tradable before use. The AH bot lists only 1-2 mounts per auction house at a time with default quotas.

**Rollback**: the README documents `sql/world/19_rollback_ahbot_rare_mounts.sql` only for undoing the AH-bot mount changes (`10_`). The package has **no rollback SQL for the NPC, its tables or its spawns**. To remove those, restore the backup the installer made in `backup-<date>/`, or the baseline backup from step 0. Also remove `blackmarket.lua`.

- [ ] Rolled back only if you used `--with-ahbot` and need to undo it.

---

## 3. ashbringer

Source: `ashbringer/README.md` sections 5 and 6.

**Install**

- [ ] Import from this folder:

  ```bash
  MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh
  # optional level-80 stats:
  MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh --with-stats
  ```

  If you plan to test legendary ranks in the same session, either skip `--with-stats` or plan to run `legendary-ranks/optional/restore_stock_ashbringer_stats.sql` before ranking Ashbringer (section 4).
- [ ] Restart the worldserver.
- [ ] If you imported the stats file, close the client and delete the WDB cache:

  ```bash
  # from the World of Warcraft 3.3.5a folder, client fully closed
  rm -rf Cache/WDB
  ```

**Enable & disable**: there is no switch. Use the rollback below.

**Working looks like** (GM test):

- [ ] Run:

  ```
  .additem 22691
  .go creature id 1855
  # or: .go xyz 2672.04 -2478.26 72.6985 0
  ```

- [ ] Talk to Tirion, accept **The Purification of Ashbringer**, turn it in, and receive 13262. You can also force it with `.quest add 910001` (you still need 22691 in your bags).
- [ ] If the '!' is missing, check that 22691 is in your inventory (not the bank) and that your class matches `@QUEST_CLASSES` (default: warrior, paladin or death knight).
- [ ] To reset a test character: `.quest remove 910001`.

**Known limits**: never run on a real worldserver or client. Item 13262 keeps display 23875, so a red question mark means a stale client cache.

**Rollback**:

- [ ] `mysql -uacore -p acore_world < sql/world/19_rollback_ashbringer.sql`, then restart the worldserver (and clear `Cache/WDB` if the stats file was applied). This removes the quest and restores stock 13262 stats.

---

## 4. legendary-ranks

Source: `legendary-ranks/README.md`. Requires kaelthas-weapons for Kael'thas's seven weapons.

**Install**

- [ ] If ashbringer was imported with `--with-stats`, import `legendary-ranks/optional/restore_stock_ashbringer_stats.sql` into the world DB first (restart and clear the cache afterwards).
- [ ] Import (backs up all three databases first):

  ```
  cd wow-legendary-ranks
  MYSQL_OPTS="-uacore -pYOURPASS -h127.0.0.1" ./tools/install_sql.sh --with-spawns
  ```

  Order: `sql/characters/30_legendary_rank_log.sql`, `sql/world/30_`, `31_`, `32_`, and `33_` only with `--with-spawns`.
- [ ] Copy `lua_scripts/legendary_ranks.lua` into the worldserver's `lua_scripts/` folder, next to `blackmarket.lua`.
- [ ] Restart the worldserver. The log should show `[Legendary] loaded 18 ladders, 150 items` and the gating mode.
- [ ] On every client, delete `Cache/WDB`.
- [ ] Optional client patch for bag icons and the sheathed model:

  ```
  python3 tools/make_client_patch.py ~/azerothcore/env/dist/data/dbc/Item.dbc   # your server's DataDir/dbc/Item.dbc
  ```

  Copy `client-patch/patch-L.MPQ` into `<WoW>/Data/` and delete `<WoW>/Cache`.

**Enable & disable**: the script has no on/off switch; its settings are in the `CONFIG` table at the top of `lua_scripts/legendary_ranks.lua` (edit, then `.reload ale`). To take it out, use the rollback below.

**Working looks like** (README step 7, GM character):

- [ ] `.additem 19019`, then `.go creature id 900002` (or `.npc add 900002`), and talk to her.
- [ ] `.lr status`.
- [ ] `.lr setrank thunderfury 9`, then check the tooltip and that the weapon is equipped.
- [ ] On a test character, check that one real upgrade takes the gold and the materials.
- [ ] At IP 13+, the Keeper of Legends offers the WotLK ladders up to level 80 (`TESTING.md` section 6).
- [ ] Kael'thas link: a permanent Kael'thas weapon (section 1) can be ranked up at the Keeper.

**Known limits**: without `patch-L.MPQ`, ranks show a red "?" in bags and are invisible while sheathed; stats, tooltip and combat still work. Playerbots do not use the NPC. Top rank is ilvl 277.

**Rollback**, in this order with the worldserver stopped:

1. Import `sql/characters/39_rollback_items_to_base.sql` into characters. It turns every rank item back into its stock legendary.
2. Import `sql/world/39_rollback_legendary_ranks.sql` into world.
3. Optionally, import `sql/characters/39_rollback_log_table.sql`.
4. Remove the Lua file, restart, and delete `patch-L.MPQ` from clients.

- [ ] Step 1 done first (the core deletes items whose template is missing).

---

## 5. mythic-plus-classic

Source: `mythic-plus-classic/README.md` and `TESTING.md` section 6.

**Install**

- [ ] Module and build:

  ```bash
  cd /path/to/azerothcore-wotlk          # the Playerbot fork checkout
  cp -r /path/to/wow-mythic-plus-classic/mod-mythic-plus-classic modules/
  cd build                               # your existing build directory
  cmake ..                               # picks up new modules
  make -j$(nproc)
  sudo make install                      # or copy src/server/apps/worldserver if you run from the build dir
  ```

  On the test realm, use the test checkout and install prefix from `TESTING.md`. You can symlink the module folder instead of copying it (`TESTING.md` section 1: `ln -s ~/azerothcore-custom/mythic-plus-classic/mod-mythic-plus-classic modules/`). Copy `mod_mythic_plus_classic.conf.dist` to `mod_mythic_plus_classic.conf` in `etc/modules/`.
- [ ] SQL:

  ```bash
  cd /path/to/wow-mythic-plus-classic
  MYSQL_OPTS="-uacore -pYOURPASSWORD -h127.0.0.1" ./tools/install_sql.sh --with-spawns
  ```

  Without `--with-spawns`, place a Keeper with `.npc add 900010`.
- [ ] Restart the worldserver and check the log for `mod-mythic-plus-classic` lines / SQL errors, e.g. `>> [MythicPlus] 101 dungeons, ...`.
- [ ] Delete the client's `Cache` folder.
- [ ] Optional icon patch:

  ```bash
  mysql -uacore -p -N -B acore_world -e "SELECT ID,ClassID,SubclassID,Sound_Override_Subclassid,Material,DisplayInfoID,InventoryType,SheatheType FROM item_dbc WHERE ID IN (99000, 99001) OR (ID BETWEEN 1000000 AND 1999999)" > item_dbc_rows.tsv
  python3 tools/make_client_patch.py /path/to/server/data/dbc/Item.dbc --items item_dbc_rows.tsv
  # copy client-patch/patch-M.MPQ into <WoW 3.3.5a>/Data/ and delete Cache/
  ```

  Use the test world DB name in the query.

**Enable & disable**: `MythicPlus.Enable` in `mod_mythic_plus_classic.conf` (1 = on, 0 = off); `MythicPlus.Raid.Enable` and `MythicPlus.Bonus.Enable` switch the raid mode and bonuses. After editing, `.reload config` + `.mplus reload` (or restart).

**Working looks like**:

- [ ] Test items and a dungeon run:

  ```
  .mplus testkit
  .mplus bonus                      -- lists the bonuses on everything you wear/carry in equipment slots
  equip Icebane Pauldrons, go to a mob, let it hit you  -> occasional Frost Nova
  equip the staff, cast Shadow Bolt / Fireball at a mob -> occasional extra Fireball
  .mplus givekey 6 5                -- Scholomance +5
  enter Scholomance (fresh), .mplus start
  .mplus status                     -- timer, deaths, affixes
  .mplus complete                   -- GM: finish the run as if the end boss died now
  .mplus tieritem 18717 3           -- GM: give the tier 3 copy of 18717
  ```

- [ ] Outland: `.mplus dungeons 70`, `.mplus givekey 41 5` (Hellfire Ramparts heroic +5), set heroic, enter, `.mplus start`, kill the bosses. Check the timer, the key upgrade, the tier loot and the bracket of the new key.
- [ ] Northrend: `.mplus givekey 61 5` (Utgarde Keep normal); mobs must be level 80/82. `.mplus bracket 60` / `80` moves the key.
- [ ] Gating: on a character with IP state below 8, `.mplus dungeons 70` shows locked rows and the Keeper offers no Outland key.
- [ ] Raids: `.mplus raid level 3`, `.mplus raid info`, form a raid with bots, enter a fresh Karazhan, `.mplus raid start`, `.mplus status`, kill Prince Malchezaar (GM shortcut `.mplus complete`), check raid best and rewards.
- [ ] Bonuses: `.mplus rollbonus 10 15` on a level 80 weapon (only Northrend-band rows), `.mplus bonus`.
- [ ] Keys up to +50: `.mplus givekey 6 50` (Scholomance +50). HP/damage multiplier should be about x35.7 with the defaults, and the reward should be a tier 9 copy.
- [ ] Twink leveling dungeons: on a low-level character, `.mplus dungeons` lists the Classic leveling dungeons for its bracket (for example Ragefire Chasm, Wailing Caverns, The Deadmines at bracket 19). Give one a key and run it.
- [ ] Upgrade ladder: after a run, `.mplus bonus` shows stat bonuses with an upgrade level 1-10. Ladder amounts that use server-only enchants (4000-4179) apply the stat but most likely show no tooltip line.
- [ ] Mythic Upgrade Shards: finish a Mythic+ dungeon; each human player gets 1 Mythic Upgrade Shard (99001). At the Keystone Keeper, "Upgrade a weapon or armor piece with a Mythic Upgrade Shard" upgrades an eligible item. `.mplus upgrade` shows your tier and chance row. GM: `.mplus giveshard 5`.
- [ ] Restart the worldserver once: keys, raid levels and item bonuses survive.

**Known limits**: proc bonuses are not shown in the tooltip. Tier copies get a red "?" icon without `patch-M.MPQ`. An active run is lost on restart (the key is saved). Tier 4-5 copies of ICC / Ruby Sanctum loot reach ilvl 290-301, above Shadowmourne (284) and the top legendary rank (277); this is still an open question for you.

**Rollback** (README "Uninstall"): import `sql/world/49_rollback_mythic_plus_world.sql` (world) and `sql/characters/49_rollback_mythic_plus_characters.sql` (characters), remove `modules/mod-mythic-plus-classic`, rebuild. Characters holding tier items or keystones lose them on next login.

---

## 6. world-quests

Source: `world-quests/README.md`. Install after the other packages.

**Install**

- [ ] Copy `mod-world-quests/` to `<azerothcore>/modules/` of the test checkout. If you use mythic-plus-classic, its `src/MythicPlusMgr.cpp` must be the updated one from this repo (it is, in this pack), and both modules are rebuilt together.
- [ ] Rebuild:

  ```bash
  cd ~/azerothcore/build
  cmake ..            # re-run so the new module folder is picked up
  make -j"$(nproc)" && make install
  cp ~/azerothcore/env/dist/etc/modules/mod_world_quests.conf.dist ~/azerothcore/env/dist/etc/modules/mod_world_quests.conf
  ```

  Use the test checkout and test install paths.
- [ ] SQL:

  ```bash
  cd world-quests
  MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh            # options: --no-spawns  --keep-pool
  ```

  Order: `sql/characters/50`, then `sql/world/50`, `51`, `52`, `53`, `54`.
- [ ] Restart the worldserver, then delete the client's `Cache` folder. Look for `Mythic+ API linked` in the log.
- [ ] Optional Mark icon (reuses mythic-plus-classic's patch tool):

  ```bash
  mysql -uacore -p -N -B acore_world -e "SELECT ID,ClassID,SubclassID,Sound_Override_Subclassid,Material,DisplayInfoID,InventoryType,SheatheType FROM item_dbc WHERE ID IN (99000, 99100) OR (ID BETWEEN 1000000 AND 1999999)" > item_dbc_rows.tsv
  python3 ../mythic-plus-classic/tools/make_client_patch.py /path/to/server/data/dbc/Item.dbc --items item_dbc_rows.tsv
  ```

**Enable & disable**: `WorldQuests.Enable` in `mod_world_quests.conf` (0 hides every world quest from the boards). `WorldQuests.Keystone.Enable` switches keystone rewards. Reload with `.wq reload`.

**Working looks like** (README test procedure, GM account):

1. [ ] `.wq status` lists 6 vanilla quests and an emissary. With IP below state 8, Outland and Northrend show as locked.
2. [ ] Talk to the Bounty Board Clerk in Stormwind. The list matches `.wq status`.
3. [ ] Take a camp quest and kill one of the non-first entries (for example a Winterfall Shaman for "Winterfall Furbolgs"). The counter rises for you and for your bots in the group.
4. [ ] Take a kill quest. If the rare is dead, it respawns.
5. [ ] Finish a quest. It pays out in the field: gold, Marks, and a chat line for extras. Check `SELECT * FROM wq_reward_log ORDER BY id DESC LIMIT 5;` in the characters DB.
6. [ ] Defend: take today's defend quest or add one with `.quest add 911110`, go to Light's Hope or run `.wq defend 1`. Three waves come, and the quest completes when the last one dies.
7. [ ] Emissary: `.quest add 911300`, then finish 4 EK quests. The payout includes a keystone roll (`.mplus key`).
8. [ ] Fence: `.wq marks 300`, talk to the Black Market Fence beside Auctioneer Fitch, buy an item; it arrives by mail. A second purchase of the same item that week is refused.
9. [ ] IP era check: `.quest add 66008` + `.quest complete 66008`, then `.quest reward 66008`. Outland bounties appear and dailies give Badges of Justice. At state 13 you get Emblems of Heroism, never Valor.

- [ ] Outland / Northrend: `.wq rotate` until an Outland and a Northrend quest show; `.wq defend 7` (Wintergarde Keep) (`TESTING.md` section 6).

SQL-only checks:

```sql
-- quests generated (expect 80 with the shipped pool) and board relations (80 each)
SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
SELECT COUNT(*) FROM creature_queststarter WHERE id = 900020;
```

**Known limits**: the Mark icon shows "?" until the optional client patch. Keystone rewards need mod-mythic-plus-classic with the keystone API, statically linked. The README's limitations section says "Northrend has no defend event in the shipped pool", but its own list of defend events and `.wq defend` (7 Wintergarde Keep, 8 Argent Vanguard, 9 K3) include Northrend events; check which is true in game.

**Rollback**: `sql/world/59_wq_rollback.sql` and `sql/characters/59_wq_rollback_characters.sql`, or restore the backup in `backup-*/`.

---

## 7. azshara-crater: FIRST VERSION, SEPARATE LATER PASS

> **Not ready for the same test pass as the other mods.** It is a first version that has never run in game. It has no
> map coordinates yet: they must be recorded in game. It also needs a core patch for the flag and a client DBC patch.
> Do this only after sections 1-6 and the compatibility pass, in its own session.

Source: `azshara-crater/README.md` and `azshara-crater/POSITIONS.md`.

**Install (test realm first)** (README):

1. [ ] Build: link `mod-azshara-crater/` into `<azerothcore>/modules/`, apply the core patch, re-run cmake, build. Copy the `.conf.dist` to `etc/modules/mod_azshara_crater.conf`. Core patch:

   ```
   cd /path/to/azerothcore-wotlk            # the Playerbot fork
   git apply --check /path/to/azshara-crater/patches/core_azshara_crater_flag.patch
   git apply /path/to/azshara-crater/patches/core_azshara_crater_flag.patch
   # undo: git apply -R ...
   ```

2. [ ] Phase 1 SQL: `MYSQL_OPTS="-uacore -p..." ./tools/install_sql.sh` (template, graveyards, position table). Map 37 is still a normal map, so a GM can teleport there.
3. [ ] Record positions in game (**POSITIONS.md**): `.gm on`, `.gm fly on`, go to the crater (`.go xyz -448.19 -1027.86 431 37`, a candidate only), then `.azshara mark <key>` for all 11 required keys. `.azshara status` lists OK / MISSING. Restart.
4. [ ] `python3 tools/make_dbc_patch.py <DataDir>/dbc`, then `./tools/install_sql.sh --with-dbc`. Restart.
5. [ ] Install `patch-Z.MPQ` on your client, delete Cache, log in, `.azshara status`, then test with `.debug bg` via the PvP window.

Startup log: `Azshara Crater: ready (type 20, queue 16, map 37).` or the list of missing positions.

**Enable & disable**: `AzsharaCrater.Enable` (0 = the queue never pops).

**Working looks like** (README test checklist):

- [ ] Worldserver starts; `.azshara status` shows template loaded and all required keys OK.
- [ ] "Azshara Crater" is in the PvP window for a level 61+ character (or your bracket).
- [ ] Queue pops, both teams land at their starts, and are held there for the preparation time.
- [ ] Standing at a base moves the EY progress bar; capture changes the banner, the score frame and spawns a spirit guide.
- [ ] Resources tick every 2 s by 1/2/5/10.
- [ ] Clicking the centre flag gives the flag aura (needs the core patch). Dying drops it; it resets after 10 s.
- [ ] Carrying it to an owned base scores 75/85/100/500 and shows the flag there for 10 s.
- [ ] Dying near an owned base resurrects at that base's graveyard.
- [ ] Reaching 1600 ends the match with honor.

**Known limits**: by default it is Eye of the Storm's 61-80 bracket, so nobody can queue while the realm is at the level 60 stage (see README "Level bracket"). Playerbots do not play the objectives. If the SQL and DBC rows are imported but the module is not compiled in, the worldserver crashes at startup.

**Rollback**: `sql/world/69_rollback_azshara_crater.sql`, run **before** removing the module. Undo the core patch with `git apply -R`.

---

## 8. bot-learning (mod-playerbots patch)

Source: `bot-learning/README.md` (install, config, test plan) and `bot-learning/BUILD-RESULT.md`.

- [ ] Offline: `bot-learning/tests/run_tests.sh` (needs only g++). Expected: `30085 checks, 0 failures`.
- [ ] Apply on the **test** server's mod-playerbots checkout: `bot-learning/scripts/apply.sh /path/to/azerothcore/modules/mod-playerbots`, re-run cmake, rebuild.
- [ ] Paste `conf/playerbots-learning.conf.snippet` into `playerbots.conf`. It ships off (`Playerbots.Learning.Enable = 0`). Optional: `sql/install.sql` on the playerbots database.
- [ ] Start: the log shows `bot-learning: target learning OFF`. Bots behave as before.
- [ ] Follow the README test plan: baseline, learn (`Enable = 1, Freeze = 0`), freeze (`Freeze = 1`), compare. Check what was learned with `sql/inspect.sql`.

**Rollback**: `Playerbots.Learning.Enable = 0` + `.reload config` returns to normal rules. To remove it: `scripts/revert.sh`, rebuild, `sql/rollback.sql`.

---

## 9. Compatibility pass (all installed mods running together, still separate installs)

Run this after sections 1-6 pass on their own. Then add bot-learning (section 8) and check the worldserver still starts and Mythic+ and world quests still run. Do not include azshara-crater. Nothing is merged: each mod keeps its own files, SQL, config and client patch.

- [ ] All six mods are installed on the test realm as separate installs, and the worldserver (with both C++ modules built in) starts with no SQL errors. Log shows the Black Market, Legendary, MythicPlus and world-quests lines, including `Mythic+ API linked`.
- [ ] ID overlap: the NPCs of each mod stand where expected and open their own gossip: Black Market 900001, Keeper of Legends 900002, Keystone Keeper 900010, Bounty Board Clerk 900020, Black Market Fence 900021.
- [ ] Kael'thas -> legendary ranks: a permanent Kael'thas weapon can be carried to the Keeper and ranked up.
- [ ] Ashbringer -> legendary ranks: Tirion's quest still gives 13262 (Rank 0). If `--with-stats` was used, `optional/restore_stock_ashbringer_stats.sql` brings back the full ladder.
- [ ] World quests -> legendary materials: finish dailies on a character at IP state 8+ and check that materials of the current era are given (Badges of Justice from state 8; at state 13 Emblems of Heroism, never Valor). Below state 8, no rank materials.
- [ ] World quests -> keystones: a keystone reward creates a new key or raises the current one by 1 (`.mplus key`), in the right bracket.
- [ ] World quests -> Black Market Marks: dailies give Marks (99100), and the Fence sells items from the Black Market pool. An item currently up for auction on the Black Market is skipped by the Fence.
- [ ] Black Market itself still trades in gold and still rotates (`.bm status`).
- [ ] Mythic+ still runs normally with world quests installed: start and complete one key.
- [ ] Restart the worldserver once mid-test: keys, raid levels, item bonuses, Black Market auctions and world quest state survive.
- [ ] Client patches: if `patch-L.MPQ` and `patch-M.MPQ` are both installed, check that rank icons, tier icons and the Mark icon all show; if one overwrote the other, rebuild one from the other's patched `Item.dbc` as the READMEs describe.

## 10. Going back

- [ ] To undo one mod, use its own rollback from its section above.
- [ ] To return the whole test realm to the start, restore the baseline backup from step 0, or the per-installer `backup-<date>/` folders (`TESTING.md` step 7 shows the restore form: `zcat backup-<date>/acore_world.sql.gz | mariadb -uacore -p acore_world`), and put back the saved worldserver binary if you rebuilt.
- [ ] Install on the live realm only what passed here, one mod at a time, in the same order (`TESTING.md` section 7).
