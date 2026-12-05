# How to edit Ashbringer (item 13262) yourself

All of this is in `acore_world.item_template`, row `entry = 13262`. Change the row, restart worldserver, then delete the client item cache so the tooltip updates. There is no reliable `.reload item_template`.

The optional file `sql/world/11_ashbringer_stats.sql` is only a starting point (ilvl 264, 320 DPS, etc.). Treat every number in it as a suggestion.

---------------------------------------------------------------------------------------------------------------------

## 1. Apply a change

```bash
# 1. backup
mysqldump -uacore -p --single-transaction acore_world item_template | gzip > ~/bk-item_template-$(date +%F).sql.gz

# 2. edit (example: bump Strength)
mysql -uacore -p acore_world -e "UPDATE item_template SET stat_value1 = 230 WHERE entry = 13262;"

# 3. restart worldserver — required
#    tmux: attach to the window and restart your usual way
#    runit: sudo sv restart worldserver
#            (or sudo sv restart /run/runit/service/worldserver)

# 4. close the WoW client completely, then delete its item cache:
#    rm -rf <WoW>/Cache/WDB
#    or just Cache/WDB/<locale>/itemcache.wdb and itemnamecache.wdb
#    (quest text: also delete questcache.wdb)

# 5. log back in. Re-equip the sword or relog if the tooltip is still stale.
```

`.reload item` does **not** reload `item_template`. In AzerothCore it only reloads page texts and `item_enchantment_template`. `.reload item_template` is not a command (only `.reload item_template_locale`, which is translations). Existing copies of the item in bags use the template at runtime, so after a restart the new numbers apply; the **client** tooltip is what gets stuck in `Cache/WDB`.

---------------------------------------------------------------------------------------------------------------------

## 2. Columns you will actually touch

### Identity and gating

| Column | Meaning |
|---|---|
| `name` | "Ashbringer". Changing this also needs a cache wipe, and addons may still show the old name. |
| `displayid` | **23875** — the 3.3.5a Ashbringer model. Leave it. A 0 or a missing id shows a red question mark. Item 50442 uses 64030 if you ever want the "extra effects" visual instead. |
| `Quality` | 0 poor … 4 epic, **5 legendary**, 6 artifact. 13262 is already 5. |
| `bonding` | 0 none, **1 Bind on Pickup**, 2 Bind on Equip, 3 Bind on Use, 4 quest. |
| `maxcount` | **1** = Unique. 0 = no unique cap. |
| `AllowableClass` | Class bitmask, or **-1** for all (stock). The 2H sword skill still stops anyone who cannot wield 2H swords. Paladin only = `2`. Warrior+Paladin+DK = `35` (1+2+32). |
| `AllowableRace` | **-1** = all. |
| `ItemLevel` | Used for comparison, gem caps, and some scaling. Stock **76**. The suggestion uses **264**. |
| `RequiredLevel` | Stock **60**. Set to **80** if you retune it as a Wrath legendary. |
| `Flags` | Stock **0**. Bit `0x10` (16) is "deprecated / no longer available" — do not set that, it is how items get hidden. Bit `0x8` (8) is the heroic-tooltip flag (used on ICC 25H loot, not needed here). |
| `FlagsExtra` | Stock **0**. Leave it. |
| `description` | Flavour under the tooltip. Stock: `Blade of the Scarlet Highlord`. |
| `MaxDurability` | Stock **145** (legendaries often use 145; epics use 120). |
| `RequiredDisenchantSkill` / `DisenchantID` | Stock **-1** / **0** (cannot be disenchanted). Keep that. |

### Damage

`delay` is in **milliseconds**: `3000` = 3.00s, `3600` = 3.60s.

DPS = `((dmg_min1 + dmg_max1) / 2 + (dmg_min2 + dmg_max2) / 2) / (delay / 1000)`

| Column | Meaning |
|---|---|
| `dmg_min1` / `dmg_max1` | Main-hand damage range. |
| `dmg_type1` | School: **0 physical**, 1 holy, 2 fire, 3 nature, 4 frost, 5 shadow, 6 arcane. |
| `dmg_min2` / `dmg_max2` / `dmg_type2` | Optional second school, added on every swing. Stock Ashbringer is `30–50` Holy (`dmg_type2 = 1`). Almost no WotLK 2H uses this; they put all the DPS in school 0 and use stats + a proc. |

Example: 320 DPS at 3.60s, physical only, ~±20% spread (the usual WotLK 2H shape):

```sql
UPDATE `item_template`
SET `delay` = 3600, `dmg_min1` = 921, `dmg_max1` = 1383,
    `dmg_type1` = 0, `dmg_min2` = 0, `dmg_max2` = 0, `dmg_type2` = 0
WHERE `entry` = 13262;
```

To put a little Holy back onto the swings (flavour, on top of physical — this *adds* DPS, so drop physical if you want to stay on budget):

```sql
UPDATE `item_template`
SET `dmg_min2` = 80, `dmg_max2` = 120, `dmg_type2` = 1
WHERE `entry` = 13262;
```

### Stats (`stat_type1`–`stat_type10` / `stat_value1`–`stat_value10`)

Up to ten pairs. Unused slots should be type `0`, value `0`. Types you will actually want in Wrath:

| ID | Stat |
|---|---|
| 3 | Agility |
| 4 | Strength |
| 5 | Intellect |
| 6 | Spirit |
| 7 | Stamina |
| 12 | Defense rating |
| 13 | Dodge rating |
| 14 | Parry rating |
| 15 | Block rating |
| 31 | Hit rating |
| 32 | Crit rating |
| 35 | Resilience rating |
| 36 | Haste rating |
| 37 | Expertise rating |
| 38 | Attack power |
| 44 | Armor penetration rating |
| 45 | Spell power |

(Older split ratings exist — 16 melee hit, 19 melee crit, and so on. Prefer the combined ones, 31/32/36.)

```sql
UPDATE `item_template` SET
  `stat_type1` = 4,  `stat_value1` = 205,   -- Strength
  `stat_type2` = 7,  `stat_value2` = 205,   -- Stamina
  `stat_type3` = 32, `stat_value3` = 110,   -- Crit
  `stat_type4` = 36, `stat_value4` = 90,    -- Haste
  `stat_type5` = 0,  `stat_value5` = 0
WHERE `entry` = 13262;
```

Swap haste for armor pen (more warrior/DK, like Shadowmourne) with `stat_type4 = 44`. Add a fifth line for hit or expertise (`31` / `37`) if you want the sword to be "complete" without gems/food.

`armor` is unused on a sword (keep 0).

### Sockets

| Column | Meaning |
|---|---|
| `socketColor_1` / `_2` / `_3` | 0 none, 1 meta, **2 red**, 4 yellow, 8 blue. |
| `socketContent_*` | 0 for a normal empty socket. Leave at 0. |
| `socketBonus` | Enchant id of the bonus if all sockets are matched. **3357** is the 2-socket bonus already used by Cryptmaker, Shadow's Edge and Glorenzelg (271). **3312** is the 3-socket bonus on Shadowmourne / heroic Glorenzelg. |

```sql
UPDATE `item_template` SET
  `socketColor_1` = 2, `socketContent_1` = 0,
  `socketColor_2` = 2, `socketContent_2` = 0,
  `socketColor_3` = 0, `socketContent_3` = 0,
  `socketBonus`   = 3357
WHERE `entry` = 13262;
```

### Procs and on-equip spells

Five spell slots: `spellid_N`, `spelltrigger_N`, `spellcharges_N`, `spellppmRate_N`, `spellcooldown_N`, `spellcategory_N`, `spellcategorycooldown_N`.

`spelltrigger` values:

| Value | When it fires |
|---|---|
| 0 | On use |
| **1** | On equip (a permanent aura — e.g. "Increases attack power by X") |
| **2** | Chance on hit (on strike). This is the Ashbringer proc. |
| 4 | Soulstone-style |
| 5 | Use, no delay |
| 6 | Learn spell |

`spellppmRate`: procs per minute when trigger is 2. **0** lets the spell's own proc data decide. Stock 13262 uses **1** (one proc per minute). `spellcooldown` **−1** means "use the spell's default".

Stock proc, left in place by the suggested stats file:

```sql
UPDATE `item_template` SET
  `spellid_1`      = 18112,  -- Firebolt: "Blasts a target for 700 Fire damage."
  `spelltrigger_1` = 2,      -- chance on hit
  `spellppmRate_1` = 1,
  `spellcooldown_1`= -1
WHERE `entry` = 13262;
```

**18112** is a real 3.3.5a client spell (the one already on 13262). It is Fire, not Holy, and 700 damage is small at level 80. That is a limitation of using an existing spell: a custom Holy proc would need a new row in `spell_dbc` (server-side), and the client tooltip would say something like "Use: ..." / a missing name unless you also patch the client. Do not use spell **57544** (Tirion's "Ashbringer" at the Frozen Throne) — it deals tens of thousands of Holy damage in a huge radius. Holy Shock's damage components (e.g. 48823) require Paladin and will fail for warriors and death knights.

To add an on-equip aura in slot 2, put the aura spell in `spellid_2` with `spelltrigger_2 = 1`.

---------------------------------------------------------------------------------------------------------------------

## 3. A full example (the optional file, written out)

This is the same change as `sql/world/11_ashbringer_stats.sql`. Safe to re-run.

```sql
UPDATE `item_template` SET
  `ItemLevel`      = 264,
  `RequiredLevel`  = 80,
  `delay`          = 3600,
  `dmg_min1`       = 921,
  `dmg_max1`       = 1383,
  `dmg_type1`      = 0,
  `dmg_min2`       = 0,
  `dmg_max2`       = 0,
  `dmg_type2`      = 0,
  `stat_type1`     = 4,  `stat_value1` = 205,
  `stat_type2`     = 7,  `stat_value2` = 205,
  `stat_type3`     = 32, `stat_value3` = 110,
  `stat_type4`     = 36, `stat_value4` = 90,
  `socketColor_1`  = 2,  `socketColor_2` = 2, `socketColor_3` = 0,
  `socketBonus`    = 3357,
  `spellid_1`      = 18112,
  `spelltrigger_1` = 2,
  `spellppmRate_1` = 1,
  `MaxDurability`  = 145,
  `displayid`      = 23875
WHERE `entry` = 13262;
```

Reference points from the same AzerothCore `item_template` (so you can aim higher or lower):

* ilvl 264 epic 2H (Cryptmaker, Bryntroll, Shadow's Edge): about **295 DPS**, ~169–185 Str.
* Glorenzelg, High-Blade of the Silver Hand (50070, ilvl 271): **311 DPS**, +181 Str, +197 Sta, +115 Crit, +99 Expertise.
* Shadowmourne (49623, ilvl 284 legendary): **344 DPS**, +223 Str, +198 Sta, +114 Crit, +114 ArP, 3 sockets.

---------------------------------------------------------------------------------------------------------------------

## 4. Put it back to stock 3.3.5a

`sql/world/19_rollback_ashbringer.sql` restores the whole row to VerifiedBuild 12340:

* ilvl 76, req 60, 201–247 + 30–50 Holy @ 3.00s (88 DPS), no ratings, no sockets, spell 18112 @ 1 ppm, display 23875, BuyPrice 732658, SellPrice 146531.

If you use **mod-individual-progression**, re-import its `vanilla_item_changes.sql` after that rollback (or just run the two price updates). IP only changes vendor prices on 13262 / 22691, not the combat stats:

```sql
UPDATE `item_template` SET `BuyPrice` = 1307038, `SellPrice` = 261407 WHERE `entry` = 13262;
UPDATE `item_template` SET `BuyPrice` = 1442639, `SellPrice` = 288527 WHERE `entry` = 22691;
```

IP will not overwrite a custom stat tune if you later re-import the module. The suggested stats file also leaves BuyPrice/SellPrice alone so the two do not fight.

---------------------------------------------------------------------------------------------------------------------

## 5. Quick math

```
DPS = (avg physical + avg school-2) / swing_seconds
avg = (min + max) / 2
swing_seconds = delay / 1000
```

WotLK 2H strength swords are usually 3.40–3.70s with a min–max spread of about ±20% around the average. The stock orange Ashbringer is unusually fast at 3.00s. The suggested file uses 3.60s to line up with Glorenzelg and the Corrupted Ashbringer; use `delay = 3000` if you prefer the old feel, and retune min/max so DPS stays where you want it (`avg = DPS * 3.00`).
