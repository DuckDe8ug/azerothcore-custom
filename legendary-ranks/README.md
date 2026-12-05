# Legendary Ascension: rank upgrades for legendary weapons

This is a Legion-artifact-style upgrade system for AzerothCore 3.3.5a with the Playerbot fork, mod-playerbots, mod-individual-progression (IP) and mod-ale. Every legendary gets ranks that unlock as you move through the eras. Each rank lifts the weapon to the power of that era's raid gear, so nothing is overpowered early and nothing goes stale later.

| Weapons | Rank 0 | Ranks | Top rank |
|---|---|---|---|
| Thunderfury, Sulfuras, Atiesh (all 4 versions), Ashbringer | stock (level 60) | 4 Outland ranks (ilvl 115/128/141/154) + 6 Northrend ranks (200/213/226/245/264/277) | ilvl 277 |
| Warglaives of Azzinoth (each hand), Thori'dal, Kael'thas's 7 Tempest Keep weapons | stock (level 70) | 6 Northrend ranks (200 to 277) | ilvl 277 |
| Val'anyr | stock (ilvl 245) | 2 ranks (258, 277) | ilvl 277 |
| Shadowmourne | not laddered | already the strongest item in 3.3.5 (ilvl 284) | |

`RANKS.md` lists every rank of every weapon with its item ID, ilvl, DPS, stats, sockets, unlock condition and cost.

## How it works

- **Item swap.** Each rank is its own item entry (98001 to 98342), cloned from the stock legendary. It has the same model, icon source, name, slot and procs, and new stats. Ranking up swaps your weapon for the next entry. The stock items are never modified.
- **Stats come from real items.** `tools/derive_budgets.py` measured 1,488 real epic weapons and shields in AzerothCore's `item_template`. For each category and ilvl it found the median DPS, the stat budget and the weapon spell power. Equip-spell stats are counted too, because many TBC items keep their spell power or attack power in an "Equip:" spell. A rank is that epic median plus a small legendary premium (5% DPS, 5 to 8% stats). The stats are spread by a per-weapon profile, for example `str:1|sta:1|crit:0.55|haste:0.45` for Ashbringer. The ilvl 277 ranks carry no premium, which keeps Shadowmourne on top. A rank is always at least 2% better than the one before it.
- **Gating.** With `GATING = "auto"` the script uses IP when IP is installed. IP stores progression as hidden rewarded quests: state N means quest 66000+N is rewarded, which is exactly what IP's own `GetPlayerProgressionFromQuests()` checks. The Lua reads the same flags with `player:GetQuestRewardStatus()`. Each rank needs the IP state that IP awards on the boss kill that ends a tier: Prince Malchezaar (9), Kael'thas (10), Illidan (12), Kil'jaeden (13), Kel'Thuzad (14), Yogg-Saron (15), Anub'arak (16), the Lich King (17) and Halion (18). Rank 1 of the vanilla weapons needs state 8, the Dark Portal opening. Northrend ranks also need level 80. Without IP, or with `GATING = "level"`, each rank needs its `fallback_level` instead, and the materials become the real gate.
- **Cost.** Each rank costs gold plus materials from its era: Badges of Justice, Primal Nether, Nether Vortex and Heart of Darkness in Outland; Emblems of Heroism, Valor, Conquest, Triumph and Frost, Frozen Orb, Runed Orb, Primordial Saronite and Abyss Crystal in Northrend. All of these IDs were checked in `item_template`. The paired Warglaives cost 60% each and Kael'thas's weapons cost 75%.
- **The NPC.** "Keeper of Legends" (creature 900002) uses Chromie's bronze-dragonflight gnome model. Her gossip lists the legendaries you carry, the next rank, every requirement marked `[ok]` or `[x]`, and a confirm box that shows the gold cost.
- **Safe swap.** These are the steps:
  1. The new rank goes into your bags, and the permanent enchant and gems are copied onto it.
  2. The old weapon is destroyed, then gold and materials are taken.
  3. The new weapon is re-equipped into the same slot.
  4. `player:SaveToDB()` runs.

  The core writes the inventory, item deletions and money in that one save transaction, so a crash before it leaves the old weapon and your gold, and a crash after it leaves the new weapon, paid for. It never leaves both weapons or neither. If the old weapon can't be removed, the new one is destroyed again and nothing is charged. If your bags are full, nothing happens. Every attempt is logged in `characters.custom_legendary_rank_log`.
- **Enchants and gems.** The permanent enchant is always kept. Gems are kept in every socket the new rank also has, and the socket bonus is kept when the socket layout is identical. By default sockets only appear at ilvl 264 and stay the same at 277, so you can't lose a gem by ranking up. Temporary enchants such as poisons, oils and stones are dropped, and the confirm box warns you first.
- **Bots.** mod-playerbots bots never open gossip menus, so they don't use this, and bot characters are refused anyway (`ALLOW_BOTS = false`).

## GM commands (account level 2+)

```
.lr list                          ladders, item ranges, gating mode
.lr status [player]               a player's IP state and the legendaries they carry, with ranks
.lr setrank <ladder> <rank> [p]   free swap of the held legendary to that rank (any direction, keeps enchant/gems);
                                  gives the item if they hold none.  e.g.  .lr setrank thunderfury 5
.lr reload                        re-read world.custom_legendary_ranks after re-importing 31_*.sql
```
Without a name the command targets your selected player, or yourself. It also works from the worldserver console.

## Install (Artix / runit, same flow as the Black Market and Ashbringer packages)

1. **Requirements:** mod-ale (the same one the Black Market uses; don't install it alongside the old mod-eluna). IP is optional. **For Kael'thas's weapons you need the `wow-kaelthas-weapons` package.** Without it the stock weapons vanish after 15 minutes or when you leave Tempest Keep, so they can never reach the NPC. This package only reads their IDs and never edits their duration or map columns.
2. **Import the SQL.** This backs up all three databases first:
   ```
   cd wow-legendary-ranks
   MYSQL_OPTS="-uacore -pYOURPASS -h127.0.0.1" ./tools/install_sql.sh --with-spawns
   ```
   The import order is:
   1. `sql/characters/30_legendary_rank_log.sql` (characters)
   2. `sql/world/30_legendary_rank_items.sql` (132 items, plus `item_dbc` rows)
   3. `sql/world/31_legendary_rank_table.sql` (the ladders)
   4. `sql/world/32_legendary_rank_npc.sql` (the NPC)
   5. `sql/world/33_legendary_rank_spawn_examples.sql`, only with `--with-spawns`. It spawns the NPC next to Khadgar in Shattrath, Elizabeth Ross in Dalaran and Lord Maxwell Tyrosus at Light's Hope Chapel.

   The script refuses to run if something else already uses item IDs 98001 to 98342 or creature 900002.
3. Copy `lua_scripts/legendary_ranks.lua` into the worldserver's `lua_scripts/` folder, next to `blackmarket.lua`.
4. **Restart the worldserver.** Item templates only load at startup. Shut it down from the tmux session with `.server shutdown 10`, or run `sv restart worldserver` if it's a runit service. The log should show `[Legendary] loaded 18 ladders, 150 items` and the gating mode.
5. On every client, **delete `Cache/WDB`**.
6. Optional client patch, for bag icons and the sheathed weapon model. Custom item IDs aren't in the client's `Item.dbc`, so without the patch the ranks show a red "?" icon in your bags and are invisible while sheathed. Stats, tooltip and combat all work regardless. To build the patch:
   ```
   python3 tools/make_client_patch.py ~/azerothcore/env/dist/data/dbc/Item.dbc   # your server's DataDir/dbc/Item.dbc
   ```
   Copy `client-patch/patch-L.MPQ` into `<WoW>/Data/` and delete `<WoW>/Cache`. If you already use a custom patch that contains `Item.dbc`, feed that patch's `Item.dbc` in instead and keep a single patch. The server side is already covered by `world.item_dbc`.
7. **Test** with a GM character:
   - Run `.additem 19019`, then `.go creature id 900002` (or `.npc add 900002`) and talk to her.
   - Run `.lr status`.
   - Run `.lr setrank thunderfury 9`, then check the tooltip and that it's equipped.
   - On a test character, check that one upgrade really takes the gold and materials.

## Living with the other packages

- **wow-ashbringer.** The quest (910001) still turns the Corrupted Ashbringer into 13262, which is Rank 0 here. The Corrupted Ashbringer itself isn't laddered; purify it first. **Its optional `11_ashbringer_stats.sql` is replaced by this system.** If you already imported it, the script notices that 13262 is ilvl 264 and skips every rank that wouldn't be an upgrade, which leaves only Rank 10. To get the full ladder back without losing the quest, import `optional/restore_stock_ashbringer_stats.sql`, restart and clear the cache.
- **wow-kaelthas-weapons.** It's required for those 7 weapons, and there are no overlapping edits. The rank copies are permanent anyway: duration 0, no map lock, the real-time flag cleared, and Bind on Pickup. Kael'thas's weapon-destroying spells only target the stock entries. Two encounter abilities are left off the ranks by default because they break raids: the Phaseshift Bulwark's 100k absorb every 30 seconds, and the Infinity Blade's +5% magic damage taken stacking 5 times. The Cosmic Infuser's 50% fire and shadow reduction on heal targets is also left off. Each can be put back in `config/weapons.csv`.
- **IP updates.** IP only touches BuyPrice and SellPrice on some stock items, and the clones never read those back, so there's no conflict. If you ever set IP's `ProgressionLimit`, ranks above that limit can't be unlocked, which is intended.
- **mod-ah-bot / Black Market.** The ranks are Bind on Pickup, so they're never auctioned. Nothing is shared with the Black Market.

## Rollback

Do it in this order, with the worldserver stopped:
1. Import `sql/characters/39_rollback_items_to_base.sql` into characters. It turns every rank item back into its stock legendary, enchants and gems included.
2. Import `sql/world/39_rollback_legendary_ranks.sql` into world. It removes the items, `item_dbc` rows, ladder table, NPC and spawns.
3. Optionally, import `sql/characters/39_rollback_log_table.sql`.
4. Remove the Lua file, restart, and delete `patch-L.MPQ` from clients.

Step 1 matters: the core deletes items whose template is missing.

## What's in the box

```
lua_scripts/legendary_ranks.lua        the NPC, the swap, GM commands (CONFIG block at the top)
sql/world/30..33, 39                   items, ladder table, NPC, spawns, rollback   (30, 31, 39 are GENERATED)
sql/characters/30, 39                  log table, rollback helpers                  (39_items_to_base is GENERATED)
config/weapons.csv, rank_tiers.csv     the tuning knobs -> see CONFIG.md
tools/gen_ranks.py                     CSV -> SQL + RANKS.md (no DB needed)
tools/derive_budgets.py                re-derive data/budgets.csv from your own item_template (optional)
tools/make_client_patch.py             optional Item.dbc client patch (MPQ writer, pure Python)
tools/install_sql.sh                   backup + import
optional/restore_stock_ashbringer_stats.sql
data/                                  budgets, base-item snapshot, equip-spell stat map, material names
test/                                  offline Lua tests (mock ALE + scratch MariaDB)
RANKS.md, CONFIG.md
```

## Verified vs not verified

Verified here:
- All item IDs exist in AzerothCore's `item_template`: the 18 base legendaries (Atiesh 22589, 22630, 22631, 22632; Warglaives 32837 and 32838; Kael'thas 30311, 30312, 30313, 30314, 30316, 30317, 30318), Shadowmourne 49623, Corrupted Ashbringer 22691, and the 13 materials.
- All SQL imports cleanly, twice in a row, on MariaDB against the AzerothCore schema, including the `item_dbc` and `item_instance` tables. Rollback leaves nothing behind and turns items back into base items.
- `install_sql.sh` makes its backup and refuses on an ID conflict.
- Lua passes `luac -p` and 71 offline tests with a mocked ALE API on Lua 5.4, 5.3 and LuaJIT. The tests cover gating, cost, enchants and gems, full bags, bank items, failed removal, bots, GM commands, level-only mode and Ashbringer coexistence.
- The client patch MPQ reads back byte-identical with an independent MPQ reader (mpyq).
- The ALE methods used were checked in mod-ale's source.
- IP's progression storage was read in IP's source (current master, Dec 2026).

Not verified:
- Nothing has run on a live worldserver or a 3.3.5a client.
- MySQL 8.4 wasn't tested; the SQL is plain and portable.
- The MPQ hasn't been loaded by the real WoW client.
- Balance is a formula, not a playtest.

Expect a small fix on first load, the same as with the Black Market.
