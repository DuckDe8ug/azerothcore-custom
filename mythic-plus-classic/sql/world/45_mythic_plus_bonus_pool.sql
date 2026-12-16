-- mod-mythic-plus-classic : RANDOM BONUS POOL  -  this is the file to tinker with.
-- Import into acore_world, then in game:  .mplus reload   (no restart needed for this table)
--
-- Every row is one bonus that can roll on an item. Bonuses are stored per item GUID in
-- acore_characters.mythic_item_bonus, so two copies of the same item can carry different bonuses.
--
-- type
--   1 STAT_ENCHANT   enchant_id = SpellItemEnchantment.dbc id; written into a free enchant slot -> real tooltip line
--   2 ON_HIT_TAKEN   when you are struck in melee/ranged: proc_chance% to cast spell_id
--   3 ON_SPELL_CAST  when you cast a harmful magic spell on an enemy: proc_chance% to cast spell_id at it
--   4 EXTRA_SWING    melee hit: proc_chance% to get one extra auto attack (Hand of Justice style)
--   5 DOUBLE_SPECIAL melee/ranged special attack: proc_chance% to add coefficient*100% damage (1.0 = double)
--   6 ON_MELEE_HIT   melee hit: proc_chance% to cast spell_id
-- scaling_stat  0 none, 1 melee AP, 2 spell power (school of spell_id), 3 max(AP,SP), 4 ranged AP
-- value given to the spell = flat_value + coefficient * stat, put into effect bp_effect (0..2) of spell_id.
--   (Frost Nova 10230 / Fireball 10151 / Thunder Clap 11581: damage is effect 0; Frostbolt 10181: effect 1)
--   NOTE: the core still adds the caster's own spell power bonus to SP-type spells on top of this value.
-- target        0 = cast on yourself (point-blank AoE like Frost Nova / Thunder Clap), 1 = cast on the enemy
-- item filters  item_class (-1 any, 2 weapon, 4 armor), item_subclass_mask = SUM(1<<subclass), inventory_type_mask = SUM(1<<InventoryType)
--               weapon subclass: 0 axe 1 axe2H 2 bow 3 gun 4 mace 5 mace2H 6 polearm 7 sword 8 sword2H 10 staff 13 fist 15 dagger 16 thrown 18 crossbow 19 wand
--               armor subclass : 1 cloth 2 leather 3 mail 4 plate 6 shield
--               masks used here: swords/axes/maces 435, + polearm 499, staff+wand 525312, plate+mail 24, cloth 2
-- item_entries  comma list; if not empty the bonus ONLY rolls on those entries (base entry or tier copy entry)
--               and (MythicPlus.Bonus.ExplicitItemsRollAnywhere = 1) also when that item drops outside Mythic+.
-- min_key_level the key level needed for it to roll on Mythic+ loot; weight = relative chance among eligible rows.
--
-- HOW TO ADD YOUR OWN
--   1. Copy a row below, give it a new bonus_id (use 100+ for your own so updates of this file never collide).
--   2. Pick the spell (wowhead.com/wotlk/spell=ID, check which effect index is the damage), set chance/icd/scaling.
--   3. Restrict it with item_entries (e.g. '22940,1229403') or the class/subclass masks.
--   4. Import, .mplus reload, then on an equipped item: .mplus addbonus <bonus_id> [slot]   (check with .mplus bonus)
--   Example - Shadow Bolt (rank 9, 11661) echo on Witchblade (13964) and its tier copies:
--   INSERT INTO mythic_plus_bonus_pool (bonus_id,name,description,type,spell_id,proc_chance,icd_ms,scaling_stat,coefficient,flat_value,bp_effect,target,item_class,item_entries,weight)
--   VALUES (100,'Shadow Echo','On cast: 10% chance for an extra Shadow Bolt.',3,11661,10,5000,2,0.5,100,0,1,2,'13964',100);
--   Example - a +16 Agility stat roll for leather only:  type 1, enchant_id 983, item_class 4, item_subclass_mask 4.

DELETE FROM `mythic_plus_bonus_pool` WHERE `bonus_id` < 100;
INSERT INTO `mythic_plus_bonus_pool` (`bonus_id`, `name`, `description`, `type`, `spell_id`, `enchant_id`, `proc_chance`, `icd_ms`, `scaling_stat`, `coefficient`, `flat_value`, `bp_effect`, `target`, `item_class`, `item_subclass_mask`, `inventory_type_mask`, `item_entries`, `min_key_level`, `weight`, `enabled`, `comment`) VALUES
(1, 'Glacial Ward', 'When struck: 12% chance to cast Frost Nova (60 + 35% of attack power Frost damage, roots nearby enemies). 8 s cooldown.', 2, 10230, 0, 12, 8000, 1, 0.35, 60, 0, 0, 4, 0, 0, '22940', 0, 100, 1, 'TEST: Icebane Pauldrons, plate tank / warrior'),
(2, 'Glacial Ward (Arcane)', 'When struck: 12% chance to cast Frost Nova (60 + 50% of spell power Frost damage, roots nearby enemies). 8 s cooldown.', 2, 10230, 0, 12, 8000, 2, 0.5, 60, 0, 0, 4, 0, 0, '23032', 0, 100, 1, 'TEST: Glacial Headdress, cloth / mage'),
(3, 'Fireball Echo', 'On harmful spell cast: 15% chance to hurl an extra Fireball at the target (120 + 60% of spell power). 4 s cooldown.', 3, 10151, 0, 15, 4000, 2, 0.6, 120, 0, 1, 2, 0, 0, '13000,19356', 0, 100, 1, 'TEST: fire staves'),
(4, 'Flurry Strike', 'On melee hit: 8% chance to make an extra auto attack. 2 s cooldown.', 4, 0, 0, 8, 2000, 0, 0, 0, 0, 1, 2, 0, 0, '12940,12798', 0, 100, 1, 'TEST: sword + axe'),
(5, 'Echoing Blow', 'Your special attacks (Mortal Strike, Sinister Strike, Crusader Strike...) have a 10% chance to deal double damage. 3 s cooldown.', 5, 0, 0, 10, 3000, 0, 1, 0, 0, 1, 2, 0, 0, '11684,18717,13505', 0, 100, 1, 'TEST: maces + 2H sword. coefficient 1.0 = +100% damage'),
(6, 'Frostbound Plating', 'When struck: 8% chance to cast Frost Nova (50 + 25% of attack power). 10 s cooldown.', 2, 10230, 0, 8, 10000, 1, 0.25, 50, 0, 0, 4, 24, 0, '', 4, 40, 1, 'plate + mail armor'),
(7, 'Frostbound Weave', 'When struck: 8% chance to cast Frost Nova (50 + 40% of spell power). 10 s cooldown.', 2, 10230, 0, 8, 10000, 2, 0.4, 50, 0, 0, 4, 2, 0, '', 4, 40, 1, 'cloth armor'),
(8, 'Ember Echo', 'On harmful spell cast: 10% chance to cast an extra Fireball (80 + 45% of spell power). 5 s cooldown.', 3, 10151, 0, 10, 5000, 2, 0.45, 80, 0, 1, 2, 525312, 0, '', 4, 60, 1, 'staves + wands'),
(9, 'Rime Echo', 'On harmful spell cast: 10% chance to cast an extra Frostbolt (80 + 45% of spell power). 5 s cooldown.', 3, 10181, 0, 10, 5000, 2, 0.45, 80, 1, 1, 2, 525312, 0, '', 4, 40, 1, 'Frostbolt damage is effect #1 -> bp_effect 1'),
(10, 'Flurry', 'On melee hit: 5% chance to make an extra auto attack. 2 s cooldown.', 4, 0, 0, 5, 2000, 0, 0, 0, 0, 1, 2, 435, 0, '', 4, 60, 1, 'swords, axes, maces'),
(11, 'Echoing Strikes', 'Special attacks: 7% chance to deal double damage. 3 s cooldown.', 5, 0, 0, 7, 3000, 0, 1, 0, 0, 1, 2, 435, 0, '', 4, 60, 1, 'swords, axes, maces'),
(12, 'Thunderous Blows', 'On melee hit: 6% chance to cast Thunder Clap around you (50 + 20% of attack power). 6 s cooldown.', 6, 11581, 0, 6, 6000, 1, 0.2, 50, 0, 0, 2, 499, 0, '', 7, 40, 1, 'melee weapons incl. polearms'),
(20, '+10 Strength', '+10 Strength (enchant 362).', 1, 0, 362, 0, 0, 0, 0, 0, 0, 1, 4, 24, 0, '', 0, 100, 1, 'plate + mail'),
(21, '+10 Strength', '+10 Strength (enchant 362).', 1, 0, 362, 0, 0, 0, 0, 0, 0, 1, 2, 499, 0, '', 0, 100, 1, 'melee weapons'),
(22, '+16 Strength', '+16 Strength (enchant 1043).', 1, 0, 1043, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 40, 1, 'any, +8 keys'),
(23, '+10 Agility', '+10 Agility (enchant 358).', 1, 0, 358, 0, 0, 0, 0, 0, 0, 1, 4, 12, 0, '', 0, 100, 1, 'leather + mail'),
(24, '+10 Agility', '+10 Agility (enchant 358).', 1, 0, 358, 0, 0, 0, 0, 0, 0, 1, 2, 303503, 0, '', 0, 100, 1, 'agility weapons'),
(25, '+10 Stamina', '+10 Stamina (enchant 361).', 1, 0, 361, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 100, 1, 'any'),
(26, '+15 Stamina', '+15 Stamina (enchant 1068).', 1, 0, 1068, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 40, 1, 'any, +8 keys'),
(27, '+10 Intellect', '+10 Intellect (enchant 359).', 1, 0, 359, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 100, 1, 'cloth/leather/mail'),
(28, '+10 Spirit', '+10 Spirit (enchant 360).', 1, 0, 360, 0, 0, 0, 0, 0, 0, 1, 4, 6, 0, '', 0, 80, 1, 'cloth + leather'),
(29, '+12 Spell Power', '+12 Spell Power (enchant 432).', 1, 0, 432, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 80, 1, 'caster armor'),
(30, '+12 Spell Power', '+12 Spell Power (enchant 432).', 1, 0, 432, 0, 0, 0, 0, 0, 0, 1, 2, 558096, 0, '', 0, 80, 1, 'caster weapons'),
(31, '+20 Spell Power', '+20 Spell Power (enchant 2323).', 1, 0, 2323, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 30, 1, 'any, +8 keys'),
(32, '+20 Attack Power', '+20 Attack Power (enchant 1591).', 1, 0, 1591, 0, 0, 0, 0, 0, 0, 1, 4, 28, 0, '', 0, 80, 1, 'leather/mail/plate'),
(33, '+30 Attack Power', '+30 Attack Power (enchant 1596).', 1, 0, 1596, 0, 0, 0, 0, 0, 0, 1, 2, 303615, 0, '', 8, 30, 1, 'physical weapons, +8 keys'),
(34, '+14 Critical Strike Rating', '+14 Critical Strike Rating (enchant 195).', 1, 0, 195, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 4, 60, 1, 'any'),
(35, '+12 Hit Rating', '+12 Hit Rating (enchant 3218).', 1, 0, 3218, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 4, 60, 1, 'any'),
(36, '+10 Defense Rating', '+10 Defense Rating (enchant 3130).', 1, 0, 3130, 0, 0, 0, 0, 0, 0, 1, 4, 80, 0, '', 0, 60, 1, 'plate + shields'),
(40, 'Crusader', 'Crusader (enchant 1900).', 1, 0, 1900, 0, 0, 0, 0, 0, 0, 1, 2, 499, 0, '', 7, 15, 1, 'classic weapon enchant proc'),
(41, 'Fiery Weapon', 'Fiery Weapon (enchant 803).', 1, 0, 803, 0, 0, 0, 0, 0, 0, 1, 2, 41459, 0, '', 7, 15, 1, 'classic weapon enchant proc'),
(42, 'Lifestealing', 'Lifestealing (enchant 1898).', 1, 0, 1898, 0, 0, 0, 0, 0, 0, 1, 2, 41459, 0, '', 10, 10, 1, 'classic weapon enchant proc');

-- ---------------------------------------------------------------- .mplus testkit
-- Each row: give item_entry (tier 0 = the original item, 1..5 = its Mythic+ tier copy) with bonus_id already applied.
-- Change entries / bonuses freely; tier copies only exist for items in mythic_plus_loot_pool (run 42_ again after adding).
DELETE FROM `mythic_plus_testkit`;
INSERT INTO `mythic_plus_testkit` (`sort`, `item_entry`, `tier`, `bonus_id`, `comment`) VALUES
(1, 22940, 0, 1, 'Icebane Pauldrons + Glacial Ward (AP)'),
(2, 23032, 0, 2, 'Glacial Headdress + Glacial Ward (SP)'),
(3, 13000, 0, 3, 'Staff of Hale Magefire + Fireball Echo'),
(4, 19356, 0, 3, 'Staff of the Shadow Flame + Fireball Echo'),
(5, 12940, 0, 4, 'Dal\'Rend\'s Sacred Charge + Flurry Strike'),
(6, 12798, 0, 4, 'Annihilator + Flurry Strike'),
(7, 11684, 0, 5, 'Ironfoe + Echoing Blow'),
(8, 18717, 3, 5, 'Hammer of the Grand Crusader TIER 3 (1187173) + Echoing Blow'),
(9, 13505, 0, 5, 'Runeblade of Baron Rivendare + Echoing Blow');
