# AzerothCore custom packages (WotLK 3.3.5a)

Custom content for an AzerothCore Playerbot-fork server (mod-playerbots, typically with mod-individual-progression), packaged so you can drop each folder onto the server independently.

These packages were written and tested offline (SQL on MariaDB, Lua against a mock ALE API). **Nothing here has been tested on a live server yet.** Take a database backup before importing, and expect a small fix on first load.

## Packages

| Folder | What it does |
|---|---|
| [`blackmarket/`](blackmarket/) | 40 rare Wrath-client mounts sold through **mod-ah-bot** and a Black Market goblin NPC (rotating gold bids, mail delivery). |
| [`ashbringer/`](ashbringer/) | Tirion Fordring quest that trades the Corrupted Ashbringer for the pure orange Ashbringer, plus an optional stat rescale and a stats-editing guide. |
| [`kaelthas-weapons/`](kaelthas-weapons/) | Makes Kael'thas's seven Tempest Keep legendaries (and the longbow's ammo) permanent: no 15-minute timer, no instance-only restriction, encounter no longer destroys them. |
| [`legendary-ranks/`](legendary-ranks/) | Legion-style rank upgrades for the legendaries, via a Keeper of Legends NPC. Ranks unlock as individual-progression marks raid bosses cleared; the ladders run through TBC and WotLK up to level 80 (item level 277). |
| [`mythic-plus-classic/`](mythic-plus-classic/) | C++ module `mod-mythic-plus-classic` (name kept for compatibility): Mythic+ keystones, timer, affixes and HP/damage scaling for Classic, Outland and Northrend dungeons (normal and heroic rows, gated by individual-progression state), a Mythic+ raid mode for every raid from Molten Core to Ruby Sanctum, higher item level tier copies of dungeon/raid loot, and mod-random-enchants-style stat and proc bonuses in level bands up to 80, stored per item, with an editable bonus template. Keys go up to +50 and include the Classic leveling dungeons for twinks; stat bonuses roll an upgrade level 1-10, and the Keystone Keeper can upgrade other gear with Mythic Upgrade Shards. |
| [`world-quests/`](world-quests/) | C++ module `mod-world-quests`: daily World Quests (kill a rare, clear a camp, collect, defend a town) on Bounty Boards in every capital, a weekly Emissary bounty, Outland/Northrend pools (47 quests each, 9 defend events in total) unlocked by individual-progression state. Rewards gold, legendary-ranks materials of your current era, Mythic+ keystones (new key or +1 level) and Black Market Marks spent at a Black Market Fence that sells from the Black Market pool. |
| [`azshara-crater/`](azshara-crater/) | C++ module `mod-azshara-crater`: Azshara Crater (map 37) as an instanced 15v15 battleground with Eye of the Storm rules (4 bases, centre flag, 1600 to win). First version: positions must be recorded in game, and it needs a small core patch for the flag and a client DBC patch. Not run in game yet. |
| [`bot-learning/`](bot-learning/) | Patch for mod-playerbots: a first self-learning experiment. DPS bots learn which of four target policies (default rule, lowest health, threat gap, nearest) works best in each situation. Ships off (`Playerbots.Learning.Enable = 0`) and can be frozen after learning. Compiled and unit-tested offline, not run in game yet. |
| [`test-pack/`](test-pack/) | Test checklist for one session on the test realm (`START-HERE.md`, `TEST-CHECKLIST.md`, `MANIFEST.md`) plus a rebuilt `wow-mods-test-pack.zip` that bundles copies of every mod folder. Each mod is still installed separately; nothing is merged. |

Each folder has its own `README.md` and `tools/install_sql.sh` (backs up the databases, then imports). **[TESTING.md](TESTING.md)** describes running a second, test realm on Artix with runit (separate databases and ports, cloned world DB) and promoting tested changes to the live realm.

## Requirements

- AzerothCore **Playerbot fork** (not stock AzerothCore) with **mod-playerbots**.
- **mod-ale** (the current Lua scripting module) is required for the Black Market NPC and for Legendary Ranks (not for `mythic-plus-classic/` or `world-quests/`, which are C++ modules). Do not install the older **mod-eluna** alongside it.
- **mod-ah-bot** is required only for the auction-house half of the Black Market package. The NPC works without it.
- **mod-individual-progression** is assumed for era gating on the rank system (the script can fall back to level checks if IP is absent).

## Install order

1. **mod-ale** (and **mod-ah-bot** if you want AH listings).
2. **`kaelthas-weapons/`** — install this *before* legendary ranks. The rank system upgrades those weapons; if they still expire, you cannot keep or upgrade them.
3. **`blackmarket/`** and **`ashbringer/`** — independent of each other and of the rank system. Either order is fine.
4. **`legendary-ranks/`** last. If you already imported `ashbringer/` with `--with-stats`, run `legendary-ranks/optional/restore_stock_ashbringer_stats.sql` first so Ashbringer uses the full rank ladder instead of jumping to the top.
5. **`mythic-plus-classic/`** - independent of the others (own ID ranges: item 99000, NPCs 900010-900012, tier items 1116241-1545735 inside the reserved block 1000000-1999999, Keeper spawn guids 9900101-9900499). Its SQL 40 must be imported before 41 (the installer does this). Unlike the Lua packages it is a C++ module, so it needs a rebuild of the worldserver.
6. **`world-quests/`** after the others (C++ module `mod-world-quests`, needs a rebuild). It uses the other packages when they are present: legendary-ranks materials (with an era guard read from `custom_legendary_ranks`), mythic-plus-classic keystones and the Black Market pool, but it works with any subset of them. Own ID ranges: quests 911100-911399, defend events 1-99, NPCs 900020/900021 and 900050-900059, board object 900020, item 99100 (Black Market Mark), npc_text 900020-900022. **It needs the updated `mythic-plus-classic/mod-mythic-plus-classic/src/MythicPlusMgr.cpp`** (new keystone API) for keystone rewards, so rebuild both modules together.
7. **azshara-crater/** is not part of this order. It is a first version: test it separately, later, on the test realm.
8. **bot-learning/** is a patch to mod-playerbots itself, independent of the other packages. It ships off; test it on the test realm with its own test plan.

Install on the test realm first (TESTING.md), then repeat on live. After each SQL import, restart the worldserver. For item tooltip or icon changes, also delete the client's `Cache` (and `Cache/WDB`) folder.

Legendary Ranks ships a tool that builds `patch-L.MPQ` so upgraded weapons show the correct icons in the client. Built MPQ files are not in this repo; generate them on the server from your own `Item.dbc` (see `legendary-ranks/README.md`).

## Not in this repo

Research clones of AzerothCore, mod-playerbots, and related databases were kept out (hundreds of megabytes of upstream source and world-DB dumps). Use the official remotes for those.

## Safety notes (from the package READMEs)

- Mounts sold on the AH are switched to bind-on-equip so mod-ah-bot can list them.
- Playerbots do not bid on the Black Market or use the rank-up NPC. They can take and help with world quests (real quests) but get only the native gold and Mark rewards.
- After updating mod-individual-progression, re-run `blackmarket/sql/world/10_ahbot_rare_mounts.sql` (it is safe to run again).
- Legendary rank icons need the client patch described above; without it the new items work in combat but show as a red question mark.
