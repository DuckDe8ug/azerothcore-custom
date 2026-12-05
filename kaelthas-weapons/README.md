# Permanent Kael'thas weapons (WotLK 3.3.5a)

Drop-in package for the same server as the Ashbringer / Black Market packages: **AzerothCore Playerbot fork + mod-playerbots + mod-individual-progression**, Artix/runit, MySQL 8.4.

It makes **Kael'thas Sunstrider's seven Tempest Keep legendaries** keepable and usable outside The Eye: no 15-minute lifetime, no "Tempest Keep only" restriction, and the encounter script no longer destroys them when the fight starts or when Kael dies. **Stats are left unchanged** (ilvl 175, required level 70) so you can layer your own upgrade system later.

The longbow's ammo is included, otherwise the bow is unusable once you leave the instance.

```
README.md                                      this file
sql/world/10_kaelthas_weapons_permanent.sql    the world-DB changes (idempotent)
sql/world/19_rollback_kaelthas_weapons.sql     undo the world-DB changes
sql/characters/10_clear_existing_duration.sql  OPTIONAL leftover duration cleanup
patches/boss_kaelthas_keep_weapons.patch       optional core patch (recommended at next rebuild)
tools/install_sql.sh                           backup + import
```

---------------------------------------------------------------------------------------------------------------------

## 1. Item IDs (AzerothCore world DB, VerifiedBuild 12340)

### Weapons

| Entry  | Name                       | Type              | ilvl | Req | Stock Flags (hex)     | Stock Map | Stock duration | Stock bonding |
|--------|----------------------------|-------------------|------|-----|-----------------------|-----------|----------------|---------------|
| **30311** | Warp Slicer             | 1H sword          | 175  | 70  | 0x18800               | 550       | 900 s          | 0 (none)      |
| **30312** | Infinity Blade          | dagger            | 175  | 70  | 0x18800               | 550       | 900 s          | 0 (none)      |
| **30313** | Staff of Disintegration | staff             | 175  | 70  | 0x18880               | 550       | 900 s          | 0 (none)      |
| **30314** | Phaseshift Bulwark      | shield            | 175  | 70  | 0x18880               | 550       | 900 s          | 0 (none)      |
| **30316** | Devastation             | 2H axe            | 175  | 70  | 0x18800               | 550       | 900 s          | 0 (none)      |
| **30317** | Cosmic Infuser          | 1H mace           | 175  | 70  | 0x18800               | 550       | 900 s          | 0 (none)      |
| **30318** | Netherstrand Longbow    | bow               | 175  | 70  | 0x18880               | 550       | 900 s          | 0 (none)      |

Flag bits in use: `MULTI_DROP` (0x800), `NO_DISENCHANT` (0x8000), `REAL_TIME_DURATION` (0x10000). Staff, shield and bow also have `NO_EQUIP_COOLDOWN` (0x80). None of them is `CONJURED` (0x2). `ItemLimitCategory` is 0, `area` is 0, `flagsCustom` is 0, `ScriptName` is empty. Quality is 5 (legendary). Unique (`maxcount` = 1).

There is no item 30315 in this set (that id is an unrelated quest item, "Draenethyst Mine Crystal").

### Ammo for the longbow (included)

| Entry  | Name                     | Stock Flags     | Stock Map | Stock duration | Stock bonding | How you get it |
|--------|--------------------------|-----------------|-----------|----------------|---------------|----------------|
| **30320** | Bundle of Nether Spikes | 0x10004 (HAS_LOOT + REAL_TIME_DURATION) | 550 | **60 s** | 1 (BoP) | Created by using the longbow (item spell **36412**). Opens to 200 spikes (`item_loot_template` 30320 → reference 10007). |
| **30319** | Nether Spike            | 0x10000 (REAL_TIME_DURATION) | 550 | 900 s | 0 (none) | From the bundle. Arrow ammo, stack 1000, BagFamily arrows. |

Without these two, the bow has nothing to fire once you leave The Eye.

### What was not an issue

- No `item_template` spell is a "can only be used in Tempest Keep" lock. The weapon spells are the stock procs and on-use abilities (for example staff 36480, bulwark 36481, bow 36412). The "Tempest Keep" text on the tooltip comes from the **Map** column.
- No `conditions` rows target these item IDs (numeric hits in `conditions.sql` are unrelated NPCs 30313–30318).
- `mod-individual-progression` does not touch duration, Map, Flags or bonding on these items. `tbc_item_changes.sql` only tweaks damage / armour / one spell id on 30313, 30314 and 30317. This package never writes those columns, so IP stat tweaks are preserved. Re-run this package after a full world-DB reimport.

---------------------------------------------------------------------------------------------------------------------

## 2. What made them temporary, and how each lock was removed

Four separate mechanisms were in play. All four are handled.

### A. 15-minute item duration — fixed in SQL

`item_template.duration` is **900** seconds on the seven weapons and on Nether Spike, and **60** seconds on the Bundle. While a player is online, `Item::UpdateDuration` in the core counts this down and `DestroyItem`s the item at 0.

The tooltip also says "real time" because of item flag `ITEM_FLAG_REAL_TIME_DURATION` (0x10000). In AzerothCore that flag is **not implemented**; real-time (including offline) ticking uses `flagsCustom` bit `ITEM_FLAGS_CU_DURATION_REAL_TIME`, which is 0 on these items. So on stock AC they expire after 15 minutes of *online* time, not wall-clock time. The client still shows "real time". We clear both `duration` and the 0x10000 flag.

**SQL:** `duration = 0`, `Flags = Flags & ~0x10000`.

### B. Map 550 (The Eye) — fixed in SQL, no core rebuild

`item_template.Map = 550`. The core helper `Item::IsLimitedToAnotherMapOrZone` is true whenever the player is not on that map. Two callers then **delete** the item from inventory / equipment / bags:

1. `Player::DestroyZoneLimitedItem` (`PlayerStorage.cpp`), called from `Player::UpdateZone` (`PlayerUpdates.cpp`) when the player is alive and changes zone — including leaving The Eye.
2. `Player::_LoadItem` (`PlayerStorage.cpp`) on login, if the character is alive and not on map 550.

The client also shows "Tempest Keep" on the tooltip from this column. `area` was already 0.

**SQL:** `Map = 0`. After worldserver restarts, existing copies stop being destroyed on leave / relog because the check reads the live template, not a saved map id.

### C. Encounter script destroys them — SQL now, core patch recommended

`src/server/scripts/Outland/TempestKeep/Eye/boss_kaelthas.cpp` casts `SPELL_REMOVE_ENCHANTED_WEAPONS` (**39497**) in two places:

- `boss_kaelthas::MoveInLineOfSight` — when a player pulls the intro, so leftovers from a previous attempt are wiped.
- `boss_kaelthas::JustDied` — **when Kael'thas dies**, which would also wipe weapons you just looted and wanted to keep.

The instance script (`instance_the_eye.cpp`) does **not** hook `OnPlayerLeave` or reset to strip items. `Reset()` / evade on Kael himself do not recast 39497 (unlike current TrinityCore, which also casts it on evade).

Spell 39497 is a 50,000-yard SCRIPT_EFFECT. It is bound in `spell_script_names` to `spell_kaelthas_remove_enchanted_weapons`, whose `HandleScriptEffect` casts these seven spells on each hit player, *without* `TRIGGERED_IGNORE_POWER_AND_REAGENT_COST`, so the weapon is consumed as a reagent:

| Spell | Reagent (verified on Wowhead, WotLK) |
|-------|--------------------------------------|
| 39498 | Cosmic Infuser (30317) |
| 39499 | Devastation (30316) |
| 39500 | Infinity Blade (30312) |
| 39501 | Netherstrand Longbow (30318) |
| 39502 | Phaseshift Bulwark (30314) |
| 39503 | Staff of Disintegration (30313) |
| 39504 | Warp Slicer (30311) |

**SQL (no rebuild, enough to go live):**

- `DELETE` the `spell_script_names` row for 39497. The intro and death casts still happen, but 39497 becomes a no-op SCRIPT_EFFECT, so 39498–39504 are never issued.
- `disables` rows for 39497–39504 (sourceType 0 / SPELL, flags 7 = player + creature + pet) as a second line of defence. Some triggered casts can skip the disable check; the script unbind is the one that actually matters.

**Core patch (recommended when you next rebuild worldserver):**

`patches/boss_kaelthas_keep_weapons.patch` comments out the two `DoCastAOE` calls. Apply it on your **Playerbot AzerothCore fork** (same relative path) and rebuild. This survives a later world-DB refresh that would otherwise re-insert the `spell_script_names` row.

```
cd /path/to/your/azerothcore
patch -p1 < /path/to/wow-kaelthas-weapons/patches/boss_kaelthas_keep_weapons.patch
# then rebuild worldserver as you usually do
```

The patch was taken from azerothcore/azerothcore-wotlk `boss_kaelthas.cpp` (master, cf08b7725068). If your fork has drifted and `patch` conflicts, just comment out the same two `DoCastAOE(SPELL_REMOVE_ENCHANTED_WEAPONS, true)` lines by hand — they are the only call sites.

### D. Bonding — set to Bind on Pickup

Stock bonding is **0** (not bound), which is correct for short-lived fight loot. Once the weapons are permanent, leaving them tradeable / mailboxable would let them circulate like vendor trash. This package sets `bonding = 1` (BoP) on the seven weapons. Nether Spike stays unbound so stacks can be handed to the bow user; the Bundle was already BoP.

Already-looted copies keep whatever bound flag they were saved with (usually unbound). New drops and `.additem` after the import are BoP.

---------------------------------------------------------------------------------------------------------------------

## 3. How players get them, and what happens after the instance

During phase 2 of the Kael'thas fight, `SPELL_SUMMON_WEAPONS` (36976) spawns the seven weapon adds. Each add drops its matching item at **100%**, count 1–1, with **`MULTI_DROP`** still set:

| Add (creature id)        | Drops          |
|--------------------------|----------------|
| 21268 Netherstrand Longbow | 30318        |
| 21269 Devastation          | 30316        |
| 21270 Cosmic Infuser       | 30317        |
| 21271 Infinity Blades      | 30312        |
| 21272 Warp Slicer          | 30311        |
| 21273 Phaseshift Bulwark   | 30314        |
| 21274 Staff of Disintegration | 30313     |

`MULTI_DROP` means every raider can loot a copy, once, from each add — that is the original fight design, so everyone can equip a legendary for the rest of the encounter. This package **does not change loot**. After install, everyone who loots a copy **keeps it** when they leave The Eye, after 15+ minutes, after a relog, after a wipe, and after Kael dies.

If you would rather have one copy per add (a normal unique roll), clear the bit after install:

```sql
UPDATE `item_template`
SET `Flags` = `Flags` & ~0x800
WHERE `entry` IN (30311, 30312, 30313, 30314, 30316, 30317, 30318);
```

Ammo for the bow: use the longbow (spell 36412) to create a Bundle of Nether Spikes, then open it for 200 Nether Spikes.

---------------------------------------------------------------------------------------------------------------------

## 4. Install

1. Back up, then import. From the package root, on the server:

   ```bash
   MYSQL_OPTS="-uacore -pYOURPASSWORD -h127.0.0.1" ./tools/install_sql.sh
   ```

   Add `--with-characters` if you also want leftover `item_instance.duration` zeroed immediately. A relog after the worldserver restart does the same: `Item::LoadFromDB` copies the new template duration (0) onto any instance that still has a timer.

2. Restart **worldserver**.

3. On each client, delete the `Cache/WDB` folder (or the item cache files) so the tooltip drops the "Tempest Keep" / "Duration: 15 min" text. A client restart after that is enough.

4. Optional, when you next rebuild the core: apply `patches/boss_kaelthas_keep_weapons.patch` as in section 2.C.

To undo the world-DB changes only: import `sql/world/19_rollback_kaelthas_weapons.sql` and restart worldserver. Already-looted permanent copies are not deleted.

### GM test

After the restart and the WDB delete:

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

Open the bundle (30320) and confirm you get Nether Spikes (30319). Equip a weapon. Teleport or hearth **out of Tempest Keep / The Eye** (map 550). Confirm the items are still in bags / equipped and can still be used. Wait **15+ minutes**, relog, confirm they are still there. If you also want to confirm the encounter script no longer strips them: go back into The Eye, `.go creature` toward Kael (entry **19622**) until the intro fires, and/or kill him, and confirm the items survive.

`.additem` IDs are the ones in the table above.

---------------------------------------------------------------------------------------------------------------------

## 5. What was verified, and what was not

**Verified** against the local AzerothCore 3.3.5a world-DB dump (VerifiedBuild 12340), `mod-individual-progression` SQL, Wowhead spell reagents, and upstream `boss_kaelthas.cpp` / `instance_the_eye.cpp` / `PlayerStorage.cpp` / `PlayerUpdates.cpp` / `Item.cpp` (azerothcore/azerothcore-wotlk master, cf08b7725068):

- All item IDs, flags, Map, duration, bonding, loot, ammo source.
- The four removal mechanisms above and the exact functions / spells involved.
- SQL imports cleanly on MariaDB against the AC `item_template`, `spell_script_names` and `disables` schema; it is idempotent and the rollback restores the stock restriction columns.

**Not verified on a live worldserver** (this package was not loaded into your running MySQL 8.4 or your Playerbot fork build). Expect a small surprise on first load only if your fork moved the 39497 script name or the two `DoCastAOE` lines. Triggered-cast vs `disables` behaviour was not runtime-tested; the `spell_script_names` unbind is the reliable SQL fix. Client tooltip after a WDB delete was not screenshotted here.

The weapons remain ilvl 175 TBC legendaries. They will feel weak at 80 until you add your upgrade system.
