# Template: add your own bonus items

Everything is in `sql/world/45_mythic_plus_bonus_pool.sql`. The header of that file documents every column; this page
walks through the examples.

## The columns that matter

| Column | Meaning |
|---|---|
| `bonus_id` | unique number. **Use 100+ for your own**, because the file deletes and re-inserts ids below 100 (and 201-251, the leveling-dungeon stat bands) |
| `name`, `description` | shown by `.mplus bonus` (procs don't appear in the tooltip) |
| `type` | 1 stat enchant, 2 proc when you are struck, 3 proc when you cast a harmful spell, 4 extra melee swing, 5 double damage on special attacks, 6 proc on melee hit |
| `spell_id` | spell cast by types 2, 3, 6 |
| `enchant_id` | type 1: SpellItemEnchantment id (362 = +10 Strength, 432 = +12 Spell Power, …) |
| `proc_chance` | percent |
| `icd_ms` | internal cooldown in milliseconds |
| `scaling_stat` | 0 none, 1 attack power, 2 spell power, 3 the higher of AP/SP, 4 ranged AP |
| `coefficient`, `flat_value` | proc value = flat_value + coefficient × stat. Type 5: coefficient 1.0 = +100 % damage |
| `bp_effect` | which effect of the spell gets that value (Frost Nova 10230, Fireball 10151, Thunder Clap 11581: 0; Frostbolt 10181: 1) |
| `target` | 0 = cast on yourself (Frost Nova, Thunder Clap), 1 = cast on the enemy (Fireball) |
| `item_class` | −1 any, 2 weapon, 4 armor |
| `item_subclass_mask` | sum of 1 << subclass; 0 = any. Weapons: 0 axe, 1 axe 2H, 4 mace, 5 mace 2H, 6 polearm, 7 sword, 8 sword 2H, 10 staff, 13 fist, 15 dagger, 19 wand. Armor: 1 cloth, 2 leather, 3 mail, 4 plate, 6 shield |
| `inventory_type_mask` | sum of 1 << InventoryType; 0 = any |
| `item_entries` | comma list of item ids (base or tier copy). If set, **only** these items get the bonus |
| `min_req_level`, `max_req_level` | level band: the item's RequiredLevel (owner's level if the item has none) must be inside. 0 = no limit. Shipped: Classic stat rows 0-60, Outland rows 61-70, Northrend rows 71-80 |
| `ilvl_scaling` | 1 = multiply `flat_value` by item level / `Bonus.ProcReferenceItemLevel` (70), clamped to 1 ... `Bonus.ProcScaleMax`. Used by the generic procs so they keep up at level 80 |
| `min_key_level` | lowest key level at which it can roll on Mythic+ loot |
| `weight` | relative chance among the eligible bonuses |
| `enabled` | 0 turns the bonus off |

## The shipped examples

```sql
-- Icebane Pauldrons (22940): Frost Nova when struck, scaled with attack power
(1, 'Glacial Ward', '...', 2, 10230, 0, 12, 8000, 1, 0.35, 60, 0, 0, 4, 0, 0, '22940', 0, 100, 1, 'TEST: Icebane Pauldrons'),
-- Glacial Headdress (23032): the same, scaled with spell power
(2, 'Glacial Ward (Arcane)', '...', 2, 10230, 0, 12, 8000, 2, 0.5, 60, 0, 0, 4, 0, 0, '23032', 0, 100, 1, 'TEST: Glacial Headdress'),
-- fire staves (13000, 19356): extra Fireball on spell cast
(3, 'Fireball Echo', '...', 3, 10151, 0, 15, 4000, 2, 0.6, 120, 0, 1, 2, 0, 0, '13000,19356', 0, 100, 1, 'TEST: fire staves'),
-- sword 12940 and axe 12798: extra auto attack
(4, 'Flurry Strike', '...', 4, 0, 0, 8, 2000, 0, 0, 0, 0, 1, 2, 0, 0, '12940,12798', 0, 100, 1, 'TEST: sword + axe'),
-- maces 11684, 18717 and 2H sword 13505: special attacks deal double damage
(5, 'Echoing Blow', '...', 5, 0, 0, 10, 3000, 0, 1, 0, 0, 1, 2, 0, 0, '11684,18717,13505', 0, 100, 1, 'TEST: maces + 2H sword'),
```

## Put a bonus on a different item

Change the `item_entries` list. Example: move the extra swing from Dal'Rend's Sacred Charge to Doombringer (13053):

```sql
UPDATE mythic_plus_bonus_pool SET item_entries = '13053,12798' WHERE bonus_id = 4;
```

Tier copies are matched by their base item, so `'18717'` also covers 1187171 … 1187179.

Then import the file and type `.mplus reload` in game (no restart needed).

## Add a new bonus

Copy a row and give it an id of 100 or more. Example: Witchblade (13964) gets a 10 % chance to echo a Shadow Bolt:

```sql
INSERT INTO mythic_plus_bonus_pool
  (bonus_id, name, description, type, spell_id, proc_chance, icd_ms, scaling_stat, coefficient, flat_value, bp_effect, target, item_class, item_entries, weight)
VALUES
  (100, 'Shadow Echo', 'On cast: 10% chance for an extra Shadow Bolt.', 3, 11661, 10, 5000, 2, 0.5, 100, 0, 1, 2, '13964', 100);
```

Example: a "+16 Agility" stat roll on leather only (enchant 983):

```sql
INSERT INTO mythic_plus_bonus_pool (bonus_id, name, description, type, enchant_id, item_class, item_subclass_mask, weight)
VALUES (101, '+16 Agility', '+16 Agility (enchant 983).', 1, 983, 4, 4, 60);
```

Example: a generic "on hit: extra swing" for all swords, axes and maces is already bonus 10 (`item_subclass_mask` 435
= 1+2+16+32+128+256). Change the mask to add polearms (64).

Test it on an equipped item: `.mplus addbonus 100 15` (15 = main hand), then `.mplus bonus`.

## Change the test kit

The bottom of the same file, table `mythic_plus_testkit`: each row gives `item_entry` (with `tier` 0 for the
original or 1–5 for its tier copy) with `bonus_id` applied when you type `.mplus testkit`. Tier copies exist only
for items in `mythic_plus_loot_pool`; add the item there and re-run `sql/world/42_mythic_plus_tier_items.sql` if needed.

## Updating the package later

`tools/install_sql.sh --keep-bonus-pool` re-imports everything except file 45, so your edited bonuses stay.

## Level 70 / 80 bonuses

Rows 50-68 (Outland) and 69-99 (Northrend) are appended at the end of 45_mythic_plus_bonus_pool.sql, after the
"-- ===== Outland / Northrend bands" marker. They use the real Wrath enchant IDs, so the tooltip shows them. Example,
your own +34 haste bonus (the same enchant as shipped row 88) that only rolls on level 80 rings from key +8:

```sql
INSERT INTO mythic_plus_bonus_pool (bonus_id, name, description, type, enchant_id, item_class, inventory_type_mask,
  min_key_level, weight, min_req_level, max_req_level, comment)
VALUES (120, '+34 Haste (rings)', 'Random stat: +34 Haste Rating.', 1, 3739, 4, 2048, 8, 100, 80, 80, 'my ring bonus');
```
Inventory type 11 = finger, so the mask is 1 << 11 = 2048. Columns you leave out take their defaults (no proc, any
subclass, enabled). Then `.mplus reload`.
