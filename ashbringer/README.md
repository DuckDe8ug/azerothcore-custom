# Ashbringer purification quest (WotLK 3.3.5a)

Drop-in package for the same server as the Black Market package: **AzerothCore Playerbot fork + mod-playerbots + mod-individual-progression**, Artix/runit, MySQL 8.4.

It adds one non-repeatable quest, given and turned in by **Tirion Fordring**, that **consumes the Corrupted Ashbringer (22691)** and **rewards the orange Ashbringer (13262)**. The Naxx 40 Four Horsemen drop is left alone — individual-progression already puts 22691 on the Horsemen chest (`naxx40_gameobjects.sql`, loot 361000).

```
README.md                         this file
STATS-GUIDE.md                    how to edit 13262 yourself (columns, example SQL, restart, client cache, IP)
sql/world/10_ashbringer_quest.sql     the quest (config vars at the top)
sql/world/11_ashbringer_stats.sql     OPTIONAL suggested level-80 legendary stats for 13262
sql/world/19_rollback_ashbringer.sql  undo the quest and restore stock 13262 stats
tools/install_sql.sh              backup + import (optional --with-stats)
```

---------------------------------------------------------------------------------------------------------------------

## 1. What was verified (AzerothCore world DB, 3.3.5a build 12340)

### Items

| Entry | Name | Quality | ilvl | Req | Display | Flags / FlagsExtra | Notes |
|---|---|---|---|---|---|---|---|
| **22691** | Corrupted Ashbringer | 4 Epic | 86 | 60 | 35097 | 0 / 0 | Unique, BoP. 259–389 @ 3.60 (90 DPS), −25 Sta. Spells 28282 (equip, "will of the Ashbringer"), 28414 (chance on hit, life steal), 7598 (crit). AllowableClass 32767 (all). |
| **13262** | Ashbringer | 5 Legendary | 76 | 60 | **23875** | **0 / 0** | Unique, BoP. 201–247 + 30–50 Holy @ 3.00 (88 DPS), no stat ratings. Chance on hit: spell **18112** Firebolt (700 Fire damage, 1 ppm). **Not flagged unobtainable / deprecated.** AllowableClass −1 (all; 2H sword skill still gates who can equip it). Cannot be disenchanted. VerifiedBuild 12340. |

13262 is a real, usable 3.3.5a item: the display id is the classic Ashbringer model (the same weapon id appears on Highlord Tirion's model data). The "not available to players" text on modern Wowhead is retail status, not the 3.3.5a template. `.additem 13262` works; the model is in the client. There is also item **50442** "Ashbringer (Extra Effects)" with display 64030 — a visual variant, not used here.

### Corrupted Ashbringer drop

Already active via individual-progression, as you thought. `mod-individual-progression` adds 22691 to Naxx 40 Four Horsemen chest loot (`gameobject_loot_template` 361000). This package does not touch loot.

### individual-progression vs these items

`vanilla_item_changes.sql` **does** mention both items, but **only vendor prices**:

* 13262: `BuyPrice = 1307038`, `SellPrice = 261407`
* 22691: `BuyPrice = 1442639`, `SellPrice = 288527`

It does **not** overwrite stats, spells, sockets, ilvl, or display. Re-importing IP after this package will not undo `11_ashbringer_stats.sql`. IP also buffs creature 1855's damage/armor and resistances; it does **not** despawn him.

---------------------------------------------------------------------------------------------------------------------

## 2. Which Tirion, and why

Stock AzerothCore has many "Tirion Fordring" / "Highlord Tirion Fordring" creature entries. These are the ones that matter:

| Entry | Name | World spawn (AC `creature`) | Questgiver? | Notes |
|---|---|---|---|---|
| **1855** (default) | Tirion Fordring | **Yes**, 1 spawn, map 0, phase 1: `2672.04, -2478.26, 72.6985` (guid 53837). Throndroril River, Eastern Plaguelands. | Yes (`npcflag` 3 = gossip + questgiver) | SmartAI only for the vanilla "Redemption" gossip (quest 5742). **No C++ `ScriptName`.** Already starts the Of Love and Family line. Always visible. |
| **31044** | Highlord Tirion Fordring | **Yes**, 1 spawn, map 571, phase 1: `6426.66, 440.038, 511.307` (Icecrown, Crusaders' Pinnacle / Argent Vanguard). | Yes (`npcflag` 3, gossip 10023) | No C++ script. Already starts several Icecrown quests (13068, 13073, …). Always visible (phaseMask 1). Level 77–80 content. |
| 28179 | Highlord Tirion Fordring | 1 spawn, Icecrown, **phaseMask 2** | Yes | Phased (Argent Vanguard before the Pinnacle is built). Not reliably visible. |
| 30677 | Highlord Tirion Fordring | 1 spawn, Icecrown, **phaseMask 128** | Yes (`npcflag` 3) | Phased (later Crusaders' Pinnacle). Not reliably visible. |
| 29175 | Highlord Tirion Fordring | **No** world spawn | Yes | Battle for Light's Hope / Scarlet Enclave event. |
| 32239 | Highlord Tirion Fordring | Icecrown, Tirion's Gambit | gossip only | C++ script `npc_tirions_gambit_tirion`. Do not use. |
| 34996, 33628 | Highlord Tirion Fordring | Trial of the Crusader instances only | No | Raid/event. |
| 37119 | Highlord Tirion Fordring | Icecrown Citadel (map 631) | gossip | C++ `npc_highlord_tirion_fordring_lh`. Instance. |
| 38995 | Highlord Tirion Fordring | **No** world spawn | gossip | Lich King encounter, `npc_tirion_fordring_tft`. |
| 12126 | Lord Tirion Fordring | **No** world spawn | Yes | Summoned during the vanilla Taelan event. |
| 20349 | Tirion Fordring | Old Hillsbrad (map 560) | No | Caverns of Time. |

**Default is 1855.** Reasons:

* The Corrupted Ashbringer comes from **Naxx 40**, which is level-60 content on an individual-progression server. 1855 is a short walk from Naxxramas / Light's Hope, no Northrend gate.
* He is always spawned (phase 1) and already a questgiver. His only script is SmartAI for the existing "I am ready to hear your tale" gossip on quest 5742 — that option only appears for that quest and does not swallow other quest greetings.
* Lore: this is the Tirion who knew the Mograines, whose own questline is about family and redemption. Purifying Alexandros's blade is a natural extension of that. The Highlord already *wields* the purified Ashbringer, which makes "bring me the corrupted one so I can cleanse it" a little awkward.

**31044** is the best alternative if you want the Highlord in Icecrown (always spawned, already a questgiver, no C++ script). Reachable only once a character is in Icecrown.

### Switch the quest to a different Tirion

Edit `SET @NPC_ENTRY := 1855;` at the top of `10_ashbringer_quest.sql` and re-import it, **or** run this (example: 31044):

```sql
DELETE FROM `creature_queststarter` WHERE `quest` = 910001;
DELETE FROM `creature_questender`   WHERE `quest` = 910001;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES (31044, 910001);
INSERT INTO `creature_questender`   (`id`, `quest`) VALUES (31044, 910001);
UPDATE `creature_template` SET `npcflag` = `npcflag` | 2 WHERE `entry` = 31044;
```

Then restart worldserver, or `.reload creature_queststarter`, `.reload creature_questender`, `.reload quest_template`.

`.go xyz 6426.66 440.038 511.307 571` takes you to 31044.

---------------------------------------------------------------------------------------------------------------------

## 3. The quest (910001 — The Purification of Ashbringer)

* Given and completed by the chosen Tirion (default 1855).
* Requires **22691 × 1**, which is **consumed** on turn-in.
* Rewards **13262 × 1**.
* Non-repeatable (`SpecialFlags` 0). Not shareable.
* Min level / quest level **60** (the drop and both items already require 60). If you import the optional stats file, 13262 itself requires level 80 to *equip*, but a 60 can still complete the quest and hold the sword.
* **Class requirement** is a config line at the top of `10_ashbringer_quest.sql`:
  * **Default `35`** — Warrior + Paladin + Death Knight (classes that can use 2H swords). Recommended.
  * `2` — paladin only (strict lore: Alexandros and Tirion).
  * `0` — any class.
* A `conditions` row (source type 19, condition type 2) hides the quest mark unless the player has 22691 in inventory or equipped, so Tirion does not show a legendary '!' to everyone.
* Flavour text is in Tirion's voice and covers Mograine's spirit and the Light purifying the blade.

---------------------------------------------------------------------------------------------------------------------

## 4. Optional stats (`11_ashbringer_stats.sql`)

Suggestion only, clearly marked in the file. ilvl **264** legendary 2H sword, req 80, 3.60 speed, **921–1383** (320 DPS), +205 Str, +205 Sta, +110 Crit, +90 Haste, two red sockets (bonus 3357, same as other 264 strength 2H), Unique BoP, display 23875 unchanged, proc still **18112** at 1 ppm.

Compared with stock items: above ilvl-264 epics (~295 DPS) and a little above Glorenzelg 271 (311 DPS), well below Shadowmourne 284 (344 DPS). The fire proc is the verified client spell already on the item; it is weak at 80 and the wrong school. See `STATS-GUIDE.md` for why, and how to change any of this yourself.

---------------------------------------------------------------------------------------------------------------------

## 5. Install (Artix / runit / tmux, MySQL 8.4)

Paths below use `$AC` for the AzerothCore checkout and `$INST` for the install dir that contains `bin/worldserver`.

**1. Backup first** (same idea as the Black Market package):

```bash
mysqldump -uacore -p --single-transaction acore_world      | gzip > ~/bk-world-$(date +%F).sql.gz
mysqldump -uacore -p --single-transaction acore_characters | gzip > ~/bk-characters-$(date +%F).sql.gz
mysqldump -uacore -p --single-transaction acore_auth       | gzip > ~/bk-auth-$(date +%F).sql.gz
```

`tools/install_sql.sh` also takes its own backup before importing.

**2. Import** (worldserver can stay up; the SQL is idempotent). From this folder:

```bash
MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh
# optional level-80 stats:
MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh --with-stats
```

Or by hand:

```bash
mysql -uacore -p acore_world < sql/world/10_ashbringer_quest.sql
mysql -uacore -p acore_world < sql/world/11_ashbringer_stats.sql   # optional
```

**3. Restart worldserver.** You run it from tmux (your own scripts). If you wrapped it in a runit service: `sudo sv restart worldserver` (or `sudo sv restart /run/runit/service/worldserver`, whichever path your service dir uses).

Quests *can* be hot-reloaded without a restart (`.reload quest_template`, `.reload all_quest`, `.reload creature_queststarter`, `.reload creature_questender`, `.reload conditions`), but item_template **cannot**. There is no working `.reload item_template`. `.reload item` only reloads page texts and item enchantments. If you imported the stats file, you must restart worldserver. Restarting covers everything, so that is the simple path.

**4. Client item cache** (only if you imported the stats file, or the tooltip looks like the old ilvl-76 sword): close the client and delete the WDB cache, then log back in:

```bash
# from the World of Warcraft 3.3.5a folder, client fully closed
rm -rf Cache/WDB
```

Or just the files `itemcache.wdb` and `itemnamecache.wdb` under `Cache/WDB/<locale>/` (e.g. `enUS`). Quest text is also cached in `questcache.wdb`; delete that too if an accept/reward window shows blank or old text. More detail in `STATS-GUIDE.md`.

**5. GM test**

```
.additem 22691
.go creature id 1855
# or: .go xyz 2672.04 -2478.26 72.6985 0
```

Talk to Tirion, accept **The Purification of Ashbringer**, turn it in, and you should receive 13262. You can also force it with `.quest add 910001` (you still need 22691 in bags to complete). If the '!' is missing, check that 22691 is in inventory (not the bank) and that your class matches `@QUEST_CLASSES` (default: warrior, paladin, or death knight).

To walk the quest off a test character later: `.quest remove 910001` and delete the rewarded sword if you want a clean retry.

---------------------------------------------------------------------------------------------------------------------

## 6. Rollback

```bash
mysql -uacore -p acore_world < sql/world/19_rollback_ashbringer.sql
```

Then restart worldserver (and clear `Cache/WDB` if you had applied the stats file). Character quest status is not in this file; use `.quest remove 910001` on a test toon, or `DELETE FROM character_queststatus WHERE quest = 910001` in `acore_characters` if you really need it gone.

---------------------------------------------------------------------------------------------------------------------

## 7. What was tested here, and what was not

* SQL was executed twice (idempotent) and rolled back on **MariaDB 11.8** against the AzerothCore table schemas, with seed rows for creature 1855 and item 13262. Nothing MariaDB-specific is used, but this was **not** run on your MySQL 8.4.
* Item IDs, flags, display ids, Tirion spawns, IP loot / price touches, and spell 18112 were checked against a local AzerothCore world DB dump and the IP module SQL, not against a live worldserver.
* **Never run on a real 3.3.5 worldserver or client on this box.** Expect to need a small fix on first load (quest text length, a missing '!', a typo). Look at the worldserver log when it loads quests.

If the sword looks like a red question mark or the tooltip is empty, the client cache is stale, or something has replaced displayid 23875 — it should not, we do not change it.
