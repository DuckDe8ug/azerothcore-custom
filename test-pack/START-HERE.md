# WoW custom mods test pack (AzerothCore WotLK 3.3.5a, Playerbot fork)

This pack is a checklist for one testing session on the **test realm**. It puts every mod in one zip so you only have
to copy one file, but **each mod stays its own separate install**. Nothing was merged: there is no combined SQL,
combined code, combined config or combined client patch in here, and no mod was changed.

Read this file first, then follow [TEST-CHECKLIST.md](TEST-CHECKLIST.md) from top to bottom.

## The rule: each mod stays separate

- Install, enable, disable and roll back each mod on its own, with its own `tools/install_sql.sh` and its own rollback SQL.
- Keep this arrangement while development is still going on. If one mod misbehaves, you can roll back just that mod.
- Each mod's client patch stays its own file too (`patch-L.MPQ` for legendary ranks, `patch-M.MPQ` for Mythic+, `patch-Z.MPQ` for Azshara Crater). If two patches would both carry `Item.dbc`, each mod's README says how to build one from the other's patched `Item.dbc`.

## What is inside

| Folder / file | What it is |
|---|---|
| `START-HERE.md` | this file |
| `TEST-CHECKLIST.md` | ordered test checklist, one section per mod, then a compatibility pass |
| `MANIFEST.md` | each included folder, its file count, a checksum, and the git commit it came from |
| `README.md` | repo overview: requirements, install order, safety notes (copied from the repo) |
| `TESTING.md` | how to run the second, test realm on Artix with runit (separate DBs and ports) |
| `kaelthas-weapons/` | Kael'thas's seven Tempest Keep legendaries (and the bow ammo) made permanent |
| `blackmarket/` | 40 rare Wrath-client mounts sold through mod-ah-bot and a Black Market goblin NPC (ALE Lua) |
| `ashbringer/` | Tirion Fordring quest: Corrupted Ashbringer (22691) -> orange Ashbringer (13262), optional stat rescale |
| `legendary-ranks/` | rank upgrades for the legendaries through a Keeper of Legends NPC (ALE Lua), up to ilvl 277 |
| `mythic-plus-classic/` | C++ module: Mythic+ dungeons and raids for Classic, Outland and Northrend, tier loot, random bonuses |
| `world-quests/` | C++ module: daily world quests, weekly Emissary, Black Market Fence |
| `azshara-crater/` | **FIRST VERSION, NOT READY FOR THE SAME TEST PASS.** C++ module for the Azshara Crater battleground. Its positions must be recorded in game first, and it needs a core patch and a client DBC patch. Test it separately, later. Includes `PLAYERBOTS-DESIGN.md`, a design (no code yet) for making playerbots play its objectives. |
| `bot-learning/` | Patch for mod-playerbots: self-learning DPS target choice. Ships off. Compiled and unit-tested offline, not run in game yet. |

The mod folders are exact copies of the mod folders in the `azerothcore-custom` repository, including Mythic+ up to +50 with the upgrade ladder. See MANIFEST.md for the checksums and for what changed since the first pack (17 Dec 2026, 10:15).

## Prerequisites

From the repo README:

- AzerothCore **Playerbot fork** (not stock AzerothCore) with **mod-playerbots**.
- **mod-ale** (the current Lua scripting module) is required for the Black Market NPC and for Legendary Ranks. Mythic+ and World Quests are C++ modules and do not need it. Do not install the older **mod-eluna** alongside it.
- **mod-ah-bot** is optional. Only the auction-house half of the Black Market package needs it; the NPC works without it.
- **mod-individual-progression** is assumed for era gating (legendary ranks, Mythic+ brackets, world quest eras).
- The test realm from `TESTING.md`: test install `/opt/azerothcore-test`, databases `acore_world_test`, `acore_characters_test`, `acore_auth_test`, user `acore_test`, and the runit service `worldserver-test`.
- A GM test account and a separate WoW 3.3.5a client (or `realmlist.wtf`) pointed at the test realm.

None of these mods, and not the bot-learning patch, has been run in game yet. Their READMEs say they were compiled or import-tested offline only, so expect small fixes on the first load.

## Backups before you start

1. Take a full backup of the three **test** databases before the first install, so you can return the test realm to its starting point:

   ```bash
   mysqldump -uacore -p --single-transaction acore_world      | gzip > ~/bk-world-$(date +%F).sql.gz
   mysqldump -uacore -p --single-transaction acore_characters | gzip > ~/bk-characters-$(date +%F).sql.gz
   mysqldump -uacore -p --single-transaction acore_auth       | gzip > ~/bk-auth-$(date +%F).sql.gz
   ```

   (From the blackmarket and ashbringer READMEs. On the test realm, use the test DB names and the test DB user instead.)

2. Keep a copy of the test worldserver binary before any rebuild (`TESTING.md` step 7 says the same for live).
3. Every mod installer also backs up the databases into its own `backup-<date>/` folder before it imports.
4. Before each installer run, check that `WORLD_DB` / `CHAR_DB` / `AUTH_DB` point at the **test** databases.
