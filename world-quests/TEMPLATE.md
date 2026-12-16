# Editing the World Quest template

Everything players see comes from four world tables. Edit them with SQL, HeidiSQL or Keira3, then:

1. If you changed **`wq_quest_pool` or `wq_emissary`**, run `sql/world/53_wq_generate_quests.sql`. It rebuilds `quest_template` for 911100-911399 and the board relations.
2. Restart the worldserver. `quest_template` is only read at startup.
   - Reward pool and defend event changes: `.wq reload` is enough.

Keep your own rows safe from updates. `52_wq_pool_seed.sql` resets the shipped rows when it is run again. Re-run the installer with `--keep-pool` to skip it. You can also put your own quests at IDs the seed does not use; it only deletes the 911100-911299 rows it ships, so use free IDs inside that range carefully, or edit the seed file itself.

## wq_quest_pool: one row per world quest

| Column | Meaning |
|---|---|
| `quest_id` | 911100-911199 vanilla, 911200-911249 Outland, 911250-911299 Northrend. Must be unique. Shipped rows use 911101-911142, 911201-911248 and 911251-911299, so free ones are 911143-911199 (vanilla), 911200 and 911249 (Outland), 911250 (Northrend); for more, use 911310-911399 (outside the emissary rows) and set `era` accordingly. |
| `enabled` | 0 removes it from rotation and from `quest_template` (after 53) |
| `era` | 0 Azeroth (lvl 60), 1 Outland, 2 Northrend: decides gating and which daily slots it competes for |
| `zone_id` / `zone_name` | AreaTable zone id (quest log header) and the name used in texts and `.wq status` |
| `zone_group` | Emissary region: must match a `wq_emissary.zone_group` of the same era to count for it |
| `type` | `kill`, `camp`, `collect` or `defend` |
| `title` | Shown as "World Quest: <title>" |
| `objective` / `details` | Quest log line and board text (`$n`, `$c`, `$B` work as usual) |
| `objective_label` | camp: the counter text, e.g. "Winterfall furbolgs slain" |
| `target_entries` | kill: the rare's creature entry. camp: comma list where the **first** entry is the counter and the rest also count (module credit) |
| `target_count` | camp: kills needed |
| `item_entry` / `item_count` | collect: the item and amount (removed on turn-in) |
| `event_id` | defend: row in `wq_defend_event` (shipped 1-9; the seed resets 1-99, so use 100+ for your own) |
| `min_level` | normal quest min level (era gating comes on top) |
| `reward_gold` | gold, paid by the quest itself |
| `reward_marks` | Black Market Marks (item 99100), paid by the quest itself |
| `keystone_chance` | % chance for a new Mythic+ key / +1 level (times `WorldQuests.Keystone.ChanceMultiplier`) |
| `reward_group` | which `wq_reward_pool` rows roll (1 daily, 2 emissary, or your own number) |
| `weight` | rotation weight (100 = normal, 200 = twice as likely, 0 is treated as 1; use `enabled` to remove) |
| `suggested_group` | "Suggested players" in the quest window (3 for rare elites and defends) |

### Examples

A new camp quest in Winterspring:

```sql
INSERT INTO wq_quest_pool (quest_id, enabled, era, zone_id, zone_name, zone_group, type, title, objective, details, objective_label,
  target_entries, target_count, min_level, reward_gold, reward_marks, keystone_chance, reward_group, weight)
VALUES (911150, 1, 0, 618, 'Winterspring', 'KAL60', 'camp', 'Shardtooth Bears',
  'Slay 10 Shardtooth bears in Winterspring.', 'The bears of Winterspring are attacking travellers. Thin them out, $n.',
  'Shardtooth bears slain', '7444,7445,7446', 10, 55, 12, 3, 4, 1, 100);
SOURCE sql/world/53_wq_generate_quests.sql;
```

Check that every entry in `target_entries` really spawns in that zone:

```sql
SELECT id1, COUNT(*) FROM creature WHERE id1 IN (7444,7445,7446) GROUP BY id1;
```

A collect quest: use a trade good that zone mobs drop without a quest. Look for `QuestRequired = 0` and a decent `Chance`:

```sql
SELECT ct.entry, ct.name, l.Chance FROM creature_loot_template l JOIN creature_template ct ON ct.lootid = l.Entry
WHERE l.Item = 14047 AND l.QuestRequired = 0 ORDER BY l.Chance DESC LIMIT 20;
```

## wq_emissary: one row per weekly region

One row per region. Each week the module picks one row **per era**. `credit_entry` must be a dummy creature from 900050-900059 (900056-900059 are free for new regions; add a `creature_template` row like those in `51_wq_npcs_items.sql`). `required` is how many world quests of that `zone_group` are needed. `reward_group` = 2 selects the bigger material rolls.

## wq_reward_pool: extras by progression state

Each row is rolled on its own when a quest of its `reward_group` is rewarded and the player's state is within `min_ip_state..max_ip_state`:

- **State** means the mod-individual-progression state (0-18).
- Without IP, the state comes from `WorldQuests.Rewards.NoIpStateByLevel`.

| Column | Meaning |
|---|---|
| `item_entry`, `count_min`, `count_max` | what and how many (random in range) |
| `chance` | % chance for this row |
| `enabled` | 0 = off |

Legendary-ranks materials and the first state they are used at:

| State | Materials |
|---|---|
| 8 | 29434 Badge of Justice, 23572 Primal Nether |
| 9 | 30183 Nether Vortex |
| 12 | 32428 Heart of Darkness |
| 13 | 40752 Emblem of Heroism, 43102 Frozen Orb |
| 14 | 40753 Emblem of Valor |
| 15 | 45624 Emblem of Conquest, 45087 Runed Orb |
| 16 | 47241 Emblem of Triumph |
| 17 | 49426 Emblem of Frost, 49908 Primordial Saronite |
| 18 | 34057 Abyss Crystal |

The module enforces this list even if you write a lower `min_ip_state` (`WorldQuests.Rewards.LegendaryEraGuard`). Any other item (consumables, cloth, mounts) is given exactly as the row says. To give vanilla players something extra, add rows for states 0-7 with non-legendary items.

## wq_defend_event: defend-the-town waves

| Column | Meaning |
|---|---|
| `map`, `pos_x/y/z` | centre of the town (stand there and use `.gps`) |
| `radius` | players with the quest inside this radius start the event and get credit |
| `spawn_radius` | attackers spawn on this ring and run to the centre |
| `waves`, `mobs_per_wave`, `mob_entries` | wave composition: random picks from the comma list of existing hostile creatures |
| `wave_interval` | seconds between waves; a cleared wave brings the next one after 5 s |
| `time_limit` | the event fails after this many seconds |
| `cooldown` | seconds before the next start (half that after a failure) |

The event also fails if nobody is near it for 60 s. Use `.wq defend <id>` while standing there to test a new event.
