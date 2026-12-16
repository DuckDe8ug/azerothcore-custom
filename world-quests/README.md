# World Quests and Bounty Board (mod-world-quests)

A C++ module for the AzerothCore Playerbot fork (WotLK 3.3.5a). It adds daily **World Quests** and a weekly **Emissary** bounty, posted on Bounty Boards in every capital. They tie into the other packages in this repo:

- **legendary-ranks**: rewards include the rank materials for your **current** era (never a later one).
- **mythic-plus-classic**: a chance at a new Mythic Keystone, or +1 level on the one you have.
- **blackmarket**: a new currency, the **Black Market Mark**, that you spend at the **Black Market Fence**. The Fence sells a weekly pick of the Black Market's own item pool.

Status: compiled against the Playerbot fork and import-tested on MariaDB 11.8. It has **not been run on a live server yet**, so take the backup the installer makes and expect a small fix on first load.

## What players see

- **Bounty Board Clerk** (NPC 900020) and a **Bounty Board** object (900020) stand beside the innkeeper in:
  - Stormwind, Ironforge, Darnassus, Orgrimmar, Undercity and Thunder Bluff
  - neutral hubs: Booty Bay, Gadgetzan, Light's Hope Chapel, Everlook and Cenarion Hold
  - Shattrath and Area 52 (Outland) and Dalaran (Northrend)

  Every board shows the same list.
- **Daily world quests** are posted at the core's daily reset. By default that is 6 in Azeroth (level 60), 6 in Outland and 6 in Northrend, drawn from a pool of 36 / 47 / 47 quests (see "Quest pools" below). Each one can be done once per day. There are 4 kinds:

  | Type | What you do | How it works |
  |---|---|---|
  | kill | Slay a named rare or rare elite | Accepting the quest respawns that rare if it is dead (configurable, 5 min cooldown; pooled rares are skipped). |
  | camp | Kill N enemies of a group, for example any Winterfall furbolg | The first entry is the quest counter. The module credits the other entries to the killer and to group members within 74 yd (bots too). |
  | collect | Bring N of a trade good that drops in the zone | Items are checked against the zone's creature loot; the drop rates are in the pool comments. |
  | defend | Hold a town against 3-4 waves of attackers | Light's Hope Chapel, Everlook, Cenarion Hold, Marshal's Refuge; Area 52 and Toshley's Station (Outland); Wintergarde Keep, the Argent Vanguard and K3 (Northrend). The event starts when someone with the quest arrives. Everyone in range who has the quest gets credit, bots included, and the town guards help. |

- **Auto turn-in**: a finished world quest pays out in the field half a second after the objective completes. If your bags are full, turn it in at any board.
- **Weekly Emissary**: each week one region per era is chosen, for example "Emissary: Kalimdor" (Winterspring, Silithus, Felwood, Azshara, Un'Goro). Complete 4 world quests in that region for a bigger payout with a guaranteed keystone roll. Every day includes at least 2 quests from that region.
- **Era gating**: Outland bounties appear at mod-individual-progression state 8 (Dark Portal open) and Northrend bounties at state 13. This uses the same "quest 66000+N rewarded" rule that legendary-ranks uses. Without IP, gating falls back to level 60 / 68.
- Quests that are not posted today, or not unlocked for you, are hidden from the board and from playerbots. The module returns min level 255 for them through `OnPlayerGetQuestMinLevel`.

## Quest pools

| Era | Zones | kill / camp / collect / defend | Quest IDs |
|---|---|---|---|
| Azeroth (60) | Winterspring, Azshara, Felwood, Silithus, Un'Goro, Burning Steppes, Western and Eastern Plaguelands | 13 / 15 / 4 / 4 = 36 | 911100-911199 |
| Outland (IP 8 / level 60+) | Hellfire Peninsula, Zangarmarsh, Terokkar, Nagrand, Blade's Edge, Netherstorm, Shadowmoon Valley | 18 / 21 / 6 / 2 = 47 | 911200-911249 |
| Northrend (IP 13 / level 68+) | Borean Tundra, Howling Fjord, Dragonblight, Grizzly Hills, Zul'Drak, Sholazar, Storm Peaks, Icecrown | 19 / 20 / 5 / 3 = 47 | 911250-911299 |

Outland and Northrend kill targets are the zones' named rares (Outland: Fulgorge, Okrek, Goretooth, Marticar, Crippler,
Collidus the Warp-Watcher, Hemathion, Ambassador Jerrikar ...; Northrend: Icehorn, Vigdis the War Maiden, Tukemuth,
Fumblub Gearwind, King Krush, Loque'nahak, Skoll, Putridus the Ancient ...). Camp targets are zone mob families
(Bonechewer orcs, Warmaul ogres, Ethereum, Sunfury blood elves; Nerub'ar, Winterskorn vrykul, Drakkari, Stormforged,
Scarlet Onslaught ...). Collect targets are Motes (Outland) and Crystallized elements, Frostweave and similar
(Northrend) that drop from those mobs, each checked against the zone's creature_loot_template. The TLPD and Vyragosa
(pooled flying rares) are not used, so "respawn on accept" always works. Exact rows, coordinates and drop rates: sql/world/52_wq_pool_seed.sql.

Defend events (wq_defend_event): 5 Area 52 and 6 Toshley's Station in Outland (5 mobs x 3 waves); 7 Wintergarde Keep,
8 Argent Vanguard (4 waves, 12 min) and 9 K3 in Northrend (6 mobs per wave). Attackers are native mobs of that zone,
so they are already level 70 / 80.

Rewards scale with the era: dailies pay 12-20 gold and about 3.6 Marks in Azeroth, 18-28 gold / 4.5 Marks in Outland
and 25-37 gold / 5.5 Marks in Northrend; materials come
from wq_reward_pool by IP state (below); the keystone reward creates or raises a key in your highest unlocked
Mythic+ bracket (a Classic key is moved to Outland/Northrend when you get the reward there).

## Rewards

| Source | What | Where it comes from |
|---|---|---|
| Native quest reward | Gold and **Black Market Marks** (item 99100) | `wq_quest_pool.reward_gold / reward_marks`. Shown in the quest window. |
| Module extra | **Legendary-ranks materials of your era** | `wq_reward_pool` by IP state. Badges of Justice / Primal Nether from state 8, Nether Vortex from 9, Heart of Darkness from 12, Emblems of Heroism + Frozen Orb from 13, Valor 14, Conquest + Runed Orb 15, Triumph 16, Frost + Primordial Saronite 17, Abyss Crystal 18. |
| Module extra | **Mythic+ keystone**: a new key at `MythicPlus.StartLevel`, or +1 level on your current key (capped at `WorldQuests.Keystone.MaxBumpLevel` = 10) | Per-quest chance of 4-8% for dailies and 100% for emissaries. Goes through mod-mythic-plus-classic's own key storage. |
| Fence | Black Market pool items (tiers C and B by default) for Marks | Price = ceil(min_bid_gold / 100) Marks: C tier 25-40 Marks, B tier 90-250. |

Era guard: on startup the module reads `custom_legendary_ranks` (if installed). For each material it records the lowest `req_ip_state` of any rank that uses it. It then refuses that material to anyone below that state, even if a reward row allows it. Vanilla bounties (states 0-7) give **no** rank materials, because the first legendary rank needs state 8. They pay gold, Marks and keystones.

Rough income at default settings: about 3-6 Marks per daily and 15-20 per emissary. That is roughly 150 Marks a week for someone doing all dailies, so about one C-tier Fence item a week, or a B-tier item every couple of weeks.

## Cross-mod integration points

| Package | Integration | Notes |
|---|---|---|
| legendary-ranks (Lua, NPC 900002) | Reward items are its materials (`legendary-ranks/config/rank_tiers.csv`). The era guard reads its world table `custom_legendary_ranks` (`mat1..4_entry`, `req_ip_state`). | No Lua change. Without the table, only the `wq_reward_pool` states apply. |
| mythic-plus-classic (C++) | New C function `MythicPlusApi_GrantOrBumpKey(Player*, uint8 maxLevel, char* out, size_t len)` in `MythicPlusMgr.cpp`. It returns 0 (nothing), 1 (new key) or 2 (+1 level). It uses the module's key cache and the `mythic_plus_keystone` table and hands out the keystone token item. | mod-world-quests references it as a **weak** symbol, so it builds and runs without M+ (keystone rewards just stay off). Startup log: `Mythic+ API linked/absent`. |
| blackmarket (Lua, NPC 900001) | Black Market Marks + the Fence (NPC 900021) read `custom_blackmarket_pool` (`item_entry, tier, min_bid_gold, weight, enabled`). Items that are up for auction on the Black Market right now (`custom_blackmarket_auction.status = 0`) are skipped. | `blackmarket.lua` is untouched, and the Black Market itself still trades in gold. The Fence stands at y+3 of the two auctioneers that the Black Market NPC stands beside (at x+3). |
| mod-individual-progression | Reads state quests 66001-66018 (read only). | Same rule as legendary-ranks. |
| mod-playerbots | Real `quest_template` quests, so bots can take them, share them and work on them. Camp and defend credit covers group members. Bots get native rewards only (`WorldQuests.BotExtraRewards = 0`). | Bots are detected the same way M+ does it: a "headless" session. |

## ID ranges (all checked free against AzerothCore, mod-individual-progression and the other packages)

| What | IDs |
|---|---|
| Daily quests | 911100-911199 vanilla, 911200-911249 Outland, 911250-911299 Northrend |
| Emissary quests | 911300-911309 (whole reserved block 911100-911399) |
| Creatures | 900020 Bounty Board Clerk, 900021 Black Market Fence, 900050-900059 emissary credit dummies (never spawned) |
| Game object | 900020 Bounty Board (type 2 questgiver, "Wanted" board model 2491) |
| Item | 99100 Black Market Mark (+ `item_dbc` row) |
| npc_text | 900020-900022 |
| Spawn guids | creatures: next free guid **outside 9900101-9900499** (the mythic-plus-classic Keystone Keeper block); game objects: auto |
| Tables | world `wq_quest_pool`, `wq_emissary`, `wq_reward_pool`, `wq_defend_event`; characters `wq_state`, `wq_reward_log`, `wq_fence_purchase` |

Ranges used by the other packages, for reference:

| Package | Ranges |
|---|---|
| blackmarket | 900001 |
| legendary-ranks | 900002/900003, items 98001-98342 |
| mythic-plus-classic | item 99000, 900010-900012, tier items 1116241-1545735 (block 1000000-1999999), guids 9900101-9900499 |
| ashbringer | quest 910001 |
| IP | quests 66001-66114, creatures up to 607075, npc_text 60040-66000 |

## Install

Install order: after the other packages (step 6 in the repo README). Only the shared IDs matter. It works with any subset of the other packages installed.

1. **Module source.** Copy `mod-world-quests/` to `<azerothcore>/modules/`. If you use mythic-plus-classic, also update its `src/MythicPlusMgr.cpp` from this repo. That adds the keystone API, and without it keystone rewards stay off.
2. **Rebuild** (Artix/runit example):
   ```bash
   cd ~/azerothcore/build
   cmake ..            # re-run so the new module folder is picked up
   make -j"$(nproc)" && make install
   cp ~/azerothcore/env/dist/etc/modules/mod_world_quests.conf.dist ~/azerothcore/env/dist/etc/modules/mod_world_quests.conf
   ```
3. **SQL**: run the installer. It backs up both DBs, checks for ID collisions, imports in order and is safe to run again:
   ```bash
   cd world-quests
   MYSQL_OPTS="-uacore -pPASSWORD -h127.0.0.1" ./tools/install_sql.sh            # options: --no-spawns  --keep-pool
   ```
   Order: `sql/characters/50`, then `sql/world/50` (tables), `51` (NPCs, board, Mark item, texts), `52` (the editable pool seed), `53` (generates `quest_template` from the pool) and `54` (spawns).
4. Restart the worldserver (`sudo sv restart worldserver` under runit, or however you run it). Then delete the client's `Cache` folder.
5. Optional client icon for the Mark: the item works without it, but the bag icon is a red "?" until `Item.dbc` has the row. Reuse mythic-plus-classic's patch tool and include 99100 in its dump:
   ```bash
   mysql -uacore -p -N -B acore_world -e "SELECT ID,ClassID,SubclassID,Sound_Override_Subclassid,Material,DisplayInfoID,InventoryType,SheatheType FROM item_dbc WHERE ID IN (99000, 99100) OR (ID BETWEEN 1000000 AND 1999999)" > item_dbc_rows.tsv
   python3 ../mythic-plus-classic/tools/make_client_patch.py /path/to/server/data/dbc/Item.dbc --items item_dbc_rows.tsv
   ```

Rollback: `sql/world/59_wq_rollback.sql` and `sql/characters/59_wq_rollback_characters.sql`. You can also restore the backup in `backup-*/`.

## Commands

| Command | Who | What |
|---|---|---|
| `.wq status` (or `.wq list`) | everyone | Your progression state, today's quests per unlocked era with status, and this week's emissary |
| `.wq rotate` | GM | Reroll today's set and this week's emissary and Fence stock (saved as a salt in `characters.wq_state`) |
| `.wq defend <event>` | GM | Start a defend event now (1 Light's Hope, 2 Everlook, 3 Cenarion Hold, 4 Marshal's Refuge, 5 Area 52, 6 Toshley's Station, 7 Wintergarde Keep, 8 Argent Vanguard, 9 K3) |
| `.wq marks [n]` | GM | Give n (default 50) Marks to the selected player or yourself |
| `.wq fence` | GM | Print this week's Fence stock and prices |
| `.wq reload` | admin | Reload config and tables (pool *text* changes still need 53 + restart) |

## Test procedure (in game, GM account)

1. `.wq status` should list 6 vanilla quests and an emissary. With IP below state 8, Outland and Northrend show as locked.
2. Talk to the Bounty Board Clerk in Stormwind. The quest list should show exactly the quests from `.wq status`. The gossip options print the same list and a help text.
3. Take a camp quest. Kill one of the non-first entries, for example a Winterfall Shaman for "Winterfall Furbolgs". The counter should rise for you and for your bots in the group.
4. Take a kill quest. If the rare is dead, it respawns (`.wq status` shows the zone; `.go creature id <entry>` takes you there).
5. Finish a quest. It should pay out in the field: gold, Marks, and a chat line for extras. Check `SELECT * FROM wq_reward_log ORDER BY id DESC LIMIT 5;` in the characters DB.
6. Defend: take today's defend quest, or add one with `.quest add 911110`. Go to Light's Hope, or run `.wq defend 1` there. Three waves come in and the quest completes when the last one dies.
7. Emissary: `.quest add 911300`, then finish 4 EK quests. Shortcut: `.quest add <id>` + `.quest complete <id>` for 4 quests from `wq_quest_pool WHERE zone_group='EK60'`. The emissary pays out with a keystone roll (`.mplus key` shows it).
8. Fence: `.wq marks 300`, then talk to the Black Market Fence beside Auctioneer Fitch. Buy an item, and it should arrive by mail. A second purchase of the same item that week is refused.
9. IP era check (with IP installed): `.quest add 66008` + `.quest complete 66008`, then turn it in or use `.quest reward 66008`. Outland bounties appear and dailies give Badges of Justice. At state 13 you get Emblems of Heroism, never Valor.

SQL-only checks (no server needed):

```sql
-- quests generated (expect 80 with the shipped pool) and board relations (80 each)
SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN 911100 AND 911399;
SELECT COUNT(*) FROM creature_queststarter WHERE id = 900020;
-- reward rows that the era guard would block (expect 0 rows)
SELECT w.* FROM wq_reward_pool w JOIN (SELECT m, MIN(req_ip_state) s FROM (
  SELECT mat1_entry m, req_ip_state FROM custom_legendary_ranks UNION ALL SELECT mat2_entry, req_ip_state FROM custom_legendary_ranks UNION ALL
  SELECT mat3_entry, req_ip_state FROM custom_legendary_ranks UNION ALL SELECT mat4_entry, req_ip_state FROM custom_legendary_ranks) t
  WHERE m > 0 GROUP BY m) g ON g.m = w.item_entry WHERE w.min_ip_state < g.s;
```

## Known limitations

- **Not live-tested yet.** It compiles and links against the Playerbot fork (with mythic-plus-classic, and the weak symbol resolves), and the SQL imports, re-runs and rolls back cleanly on MariaDB 11.8. Gameplay (waves, pathing, gossip) has not been exercised on a running server.
- **Spawn spots are copied from innkeepers with a 3 yd offset.** A clerk or board can end up in a wall or behind a counter. Move it with `.npc move` / `.gobject move`, or delete it and place one with `.npc add 900020` / `.gobject add 900020`.
- **Defend events** summon existing hostile creatures on a ring and send them to the centre. Pathing in towns with cliffs or buildings (Everlook, Marshal's Refuge) can be rough. Tune `radius`, `spawn_radius` and the coordinates in `wq_defend_event`. Town guards will join in, which is intended. Summoned mobs drop normal loot.
- **Quests from yesterday** stay in the log after the rotation and can still be finished and rewarded (WoW-like). They simply are not offered again until they rotate back.
- **The board lists every pool quest internally.** Visibility is filtered through the min-level hook, so other modules that bypass `SatisfyQuestLevel` (for example a GM `.quest add`) can still add any of them.
- **Rare respawn on accept** skips rares that belong to a `pool_creature` placeholder pool, which covers many Northrend rares. Those still spawn at their normal rate.
- **Zone attribution** for content was cross-checked against the zone's own quests and spawn coordinates, but a few targets sit near borders. Adjust `zone_id`/`zone_name` in the pool if a quest log header looks wrong.
- **Pool text edits need a restart.** `quest_template` is read at worldserver startup, so after editing the pool re-run `53` and restart. Reward pool, defend events and emissary *grouping* reload with `.wq reload`.
- **Marks icon** shows as "?" until the optional client patch is applied (see Install step 5).
- **Static module build assumed.** The default AzerothCore build links modules statically. With a dynamic module build the weak Mythic+ link may stay unresolved, and keystone rewards are then simply off.
- Northrend has no defend event in the shipped pool. Add one in `wq_defend_event` plus a pool row of type `defend`.

## Files

| Path | What |
|---|---|
| `mod-world-quests/src/` | `WorldQuests.h`, `WorldQuestsMgr.cpp` (data, rotation, gating, rewards, events, Fence), `WorldQuestsScripts.cpp` (hooks, NPCs, `.wq`), `wq_loader.cpp` |
| `mod-world-quests/conf/mod_world_quests.conf.dist` | every option with comments |
| `sql/world/50-54`, `59` | tables, NPCs/items, pool seed, generator, spawns, rollback |
| `sql/characters/50`, `59` | state, reward log, Fence purchases, rollback |
| `tools/install_sql.sh` | backup, collision checks, ordered import |
| `TEMPLATE.md` | how to add or change quests, rewards, emissaries and defend events |
