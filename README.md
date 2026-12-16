# AzerothCore custom packages (WotLK 3.3.5a)

Custom content for an AzerothCore Playerbot-fork server (mod-playerbots, typically with mod-individual-progression), packaged so you can drop each folder onto the server independently.

These packages were written and tested offline (SQL on MariaDB, Lua against a mock ALE API). **Nothing here has been tested on a live server yet.** Take a database backup before importing, and expect a small fix on first load.

## Packages

| Folder | What it does |
|---|---|
| [`blackmarket/`](blackmarket/) | 40 rare Wrath-client mounts sold through **mod-ah-bot** and a Black Market goblin NPC (rotating gold bids, mail delivery). |
| [`ashbringer/`](ashbringer/) | Tirion Fordring quest that trades the Corrupted Ashbringer for the pure orange Ashbringer, plus an optional stat rescale and a stats-editing guide. |
| [`kaelthas-weapons/`](kaelthas-weapons/) | Makes Kael'thas's seven Tempest Keep legendaries (and the longbow's ammo) permanent: no 15-minute timer, no instance-only restriction, encounter no longer destroys them. |
| [`legendary-ranks/`](legendary-ranks/) | Legion-style rank upgrades for the legendaries, via a Keeper of Legends NPC. Ranks unlock as individual-progression marks raid bosses cleared. |
| [`mythic-plus-classic/`](mythic-plus-classic/) | C++ module `mod-mythic-plus-classic`: Mythic+ keystones, timer, affixes and HP/damage scaling for the level 60 dungeons (BRD, LBRS/UBRS, Stratholme, Scholomance, Dire Maul), higher item level tier copies of dungeon loot, and mod-random-enchants-style stat and AP/SP-scaled proc bonuses stored per item, with an editable bonus template. |

Each folder has its own `README.md` and `tools/install_sql.sh` (backs up the databases, then imports).

## Requirements

- AzerothCore **Playerbot fork** (not stock AzerothCore) with **mod-playerbots**.
- **mod-ale** (the current Lua scripting module) is required for the Black Market NPC and for Legendary Ranks (not for `mythic-plus-classic/`, which is a C++ module). Do not install the older **mod-eluna** alongside it.
- **mod-ah-bot** is required only for the auction-house half of the Black Market package. The NPC works without it.
- **mod-individual-progression** is assumed for era gating on the rank system (the script can fall back to level checks if IP is absent).

## Install order

1. **mod-ale** (and **mod-ah-bot** if you want AH listings).
2. **`kaelthas-weapons/`** — install this *before* legendary ranks. The rank system upgrades those weapons; if they still expire, you cannot keep or upgrade them.
3. **`blackmarket/`** and **`ashbringer/`** — independent of each other and of the rank system. Either order is fine.
4. **`legendary-ranks/`** last. If you already imported `ashbringer/` with `--with-stats`, run `legendary-ranks/optional/restore_stock_ashbringer_stats.sql` first so Ashbringer uses the full rank ladder instead of jumping to the top.
5. **`mythic-plus-classic/`** - independent of the others (own ID ranges: item 99000, NPCs 900010-900012, tier items 1000000+). Unlike the Lua packages it is a C++ module, so it needs a rebuild of the worldserver.

After each SQL import, restart the worldserver. For item tooltip or icon changes, also delete the client's `Cache` (and `Cache/WDB`) folder.

Legendary Ranks ships a tool that builds `patch-L.MPQ` so upgraded weapons show the correct icons in the client. Built MPQ files are not in this repo; generate them on the server from your own `Item.dbc` (see `legendary-ranks/README.md`).

## Not in this repo

Research clones of AzerothCore, mod-playerbots, and related databases were kept out (hundreds of megabytes of upstream source and world-DB dumps). Use the official remotes for those.

## Safety notes (from the package READMEs)

- Mounts sold on the AH are switched to bind-on-equip so mod-ah-bot can list them.
- Playerbots do not bid on the Black Market or use the rank-up NPC.
- After updating mod-individual-progression, re-run `blackmarket/sql/world/10_ahbot_rare_mounts.sql` (it is safe to run again).
- Legendary rank icons need the client patch described above; without it the new items work in combat but show as a red question mark.
