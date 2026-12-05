# Tuning Legendary Ascension

There are two kinds of knobs:

1. **Balance, costs and gates** live in `config/*.csv`. After editing, regenerate and re-import:
   ```
   python3 tools/gen_ranks.py                       # writes sql/world/30,31,39 + sql/characters/39 + RANKS.md + data/rank_items.csv
   mysql -uacore -p acore_world < sql/world/30_legendary_rank_items.sql
   mysql -uacore -p acore_world < sql/world/31_legendary_rank_table.sql
   ```
   Then restart the worldserver and delete the client's `Cache/WDB`. If you only changed costs, gates or labels (the `31` file), `.lr reload` is enough and no restart is needed. Re-run `tools/make_client_patch.py` only if you added items.
2. **Behaviour** lives in the `CONFIG` table at the top of `lua_scripts/legendary_ranks.lua`. After editing, run `.reload ale` or restart.

## config/rank_tiers.csv: the ladders

One line per rank. `template` groups them into ladders, and each weapon picks one ladder.

| column | meaning |
|---|---|
| `template`, `rank` | ladder name (`vanilla`, `tbc`, `valanyr`, or your own) and rank number (1..N; rank 0 is always the stock item) |
| `ilvl` | item level of the rank; picks the DPS and stat budget from `data/budgets.csv` |
| `req_level` | level needed to equip it (the item's RequiredLevel), also checked by the NPC in IP mode |
| `req_ip_state` | mod-individual-progression state the character must have reached (see the table below) |
| `fallback_level` | level needed instead of the IP state in level-only mode |
| `gold` | gold cost |
| `materials` | `entryxcount;entryxcount` (up to 4). New item IDs must also be added to `MATERIALS` in `tools/derive_budgets.py`, which writes their names to `data/materials.csv`; or add a line to `data/materials.csv` by hand. |
| `label` | text shown in the gossip and RANKS.md |
| `bonus_scale` | share of the weapon's legendary premium applied on this rank (1 = full, 0 = none; the 277 ranks use 0 so Shadowmourne stays on top) |

IP progression states, each awarded by IP on the kill shown (from IP's source):

| state | reached by killing | what opens |
|---|---|---|
| 7 | Kel'Thuzad (Naxxramas 40) | |
| 8 | (IP's pre-TBC step) | Outland, Karazhan, Gruul, Magtheridon |
| 9 | Prince Malchezaar | Serpentshrine Cavern, Tempest Keep |
| 10 | Kael'thas | Hyjal, Black Temple |
| 12 | Illidan | Sunwell Plateau |
| 13 | Kil'jaeden | Northrend, Naxxramas, Eye of Eternity, Obsidian Sanctum (Death Knights start here) |
| 14 | Kel'Thuzad (Northrend) | Ulduar |
| 15 | Yogg-Saron | Trial of the Crusader |
| 16 | Anub'arak | Icecrown Citadel |
| 17 | The Lich King | Ruby Sanctum |
| 18 | Halion | |

To check a character in game, run `.lr status <name>`. For testing, IP's own GM commands `.ip get [player]` and `.ip set [player] <state>` read and set the state.

## config/weapons.csv: one line per legendary

| column | meaning |
|---|---|
| `ladder` | key used by `.lr setrank` and the log |
| `base_entry` | the stock legendary (rank 0) |
| `entry_base` | rank N = entry_base + N. **Never change this once players own rank items** (their items keep the old entry). Default 98000..98342 (20 per weapon). |
| `enabled` | 0 removes the weapon from the generated SQL. Before disabling a weapon players already ranked, run the characters rollback lines for it. |
| `template` | which ladder from rank_tiers.csv |
| `category` | `melee1h` `melee2h` `caster1h` `caster2h` `ranged` `shield`: which curve in `data/budgets.csv` to use |
| `stat_profile` | `stat:ratio` list. Ratios are relative stat values (`str:1,sta:1,crit:0.5`: crit is half of str). The total is scaled to the stat budget of the ilvl. Keys: `str agi sta int spi hit crit haste exp arp ap rap sp mp5 def dodge parry block blockvalue resil`. Caster categories automatically also get the weapon spell power of that ilvl, so don't add `sp`. |
| `dps_premium`, `stat_premium` | legendary bonus over the median epic (1.05 = +5%) |
| `drop_spells` | base-item spell IDs NOT copied to the ranks (`a|b`). Pure stat auras (e.g. "+44 attack power") are dropped because real stats replace them; procs and auras are kept unless listed. |
| `sockets_from_rank`, `socket_colors`, `socket_bonus` | from which rank sockets appear; colours `1` meta `2` red `4` yellow `8` blue (`2|8`); socket bonus = SpellItemEnchantment ID, taken from real ICC weapons with the same main stat (3357 Str 2H, 3356 AP 2H, 3602 caster staff, 3752 caster 1H, 2877 Agi, 2936 AP 1H, 2871 tank). Keep sockets the same or growing from rank to rank so gems are never lost. |
| `cost_mult` | multiplies that weapon's gold and materials (Warglaives 0.6 each, Kael'thas 0.75) |
| `dps_mult_always` | DPS factor on every rank regardless of bonus_scale (Thori'dal 1.25: it never uses ammo) |
| `note` | free text for RANKS.md |

**Adding a ladder**, for example Shadowmourne:
1. Add the base entry to `LADDER_BASES` in `tools/derive_budgets.py` and re-run it, or add the row to `data/base_items.csv` by hand.
2. Add a line to `weapons.csv` with a free `entry_base` such as 98360.
3. Add a ladder to `rank_tiers.csv` if you need a new one.
4. Run `gen_ranks.py` and re-import.

## Lua CONFIG (top of legendary_ranks.lua)

| key | default | meaning |
|---|---|---|
| `NPC_ENTRY`, `NPC_TEXT_ID`, `NPC_TEXT_HELP` | 900002 / 900002 / 900003 | must match `sql/world/32_*.sql` |
| `GATING` | `"auto"` | `"auto"` = IP if its quests 66001..66018 exist, else level; `"ip"`; `"level"`. If you turn IP off in its .conf but keep its DB rows, set `"level"`. |
| `LEVEL_ALSO_IN_IP` | true | in IP mode also require the rank's `req_level` |
| `COST_MULT` | 1.0 | global cost multiplier (0 = free) |
| `KEEP_ENCHANTS`, `KEEP_GEMS` | true | carry the permanent enchant and gems over |
| `ALLOW_BOTS` | false | let bot characters use it (they never open gossip on their own anyway) |
| `GM_RANK` | 2 | account level for `.lr` |
| `ANNOUNCE` | true | server message when a weapon reaches its final rank |

## Re-deriving the budgets (optional)

`data/budgets.csv` is shipped precomputed from stock AzerothCore. To derive it from your own database, for example after adding custom epics:
```
MYSQL="mysql -uacore -pPASS -h127.0.0.1" WORLD_DB=acore_world python3 tools/derive_budgets.py
python3 tools/gen_ranks.py
```
The method: epic weapons and shields only, grouped by category. Stats include "Equip: +N" spells from `data/equip_spell_stats.csv`, a table of 267 spells built from wowhead.com/wotlk tooltips. The budget formula is `B = (sum (value*cost)^1.5)^(2/3)` with WotLK stat costs: Stamina 2/3, AP 0.5, SP 0.86, MP5 2, everything else 1. Spell power is tracked separately as flat weapon SP (every ilvl 264 caster weapon has exactly +741). For each ilvl the median is taken, smoothed to a non-decreasing curve with weighted isotonic regression, and interpolated.

Sanity check against real ilvl 264 two-handers: the curve gives 294.6 DPS and a budget of 324. Shadow's Edge is 294.7 DPS with a budget of 317.
