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
--
-- UPGRADE LADDER (stat rows): a type 1 row with upgrade_stat > 0 ignores enchant_id for new rolls. When it rolls, it
-- also rolls an upgrade level 1..10 from the chance row of the key's tier and applies that level's amount from
-- mythic_plus_upgrade_ladder (sql/world/46_*.sql). Stat ids: 1 Strength, 2 Agility, 3 Stamina, 4 Intellect, 5 Spirit,
-- 6 Hit, 7 Crit, 8 Haste, 9 Resilience, 10 Armor Penetration, 11 Mana per 5 sec., 12 Spell Power,
-- 13 Spell Penetration, 14 Attack Power, 15 Defense, 16 Expertise, 17 Dodge, 18 Parry. On ladder rows enchant_id only describes bonuses rolled before the row
-- became a ladder row. The old fixed stat rows (22, 26, 31, 36, 50-65, 69-95, 201-251) are kept with enabled = 0 so
-- items that already carry them still show them, but they no longer roll. Proc rows and weapon enchants are unchanged.
-- Example - your own ladder row, Stamina on shields only:
--   INSERT INTO mythic_plus_bonus_pool (bonus_id,name,type,item_class,item_subclass_mask,weight,upgrade_stat) VALUES (120,'Stamina',1,4,64,100,3);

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
(13, 'Haste Rating', 'Random stat: Haste Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 4, 60, 1, 'LADDER haste, any'),
(14, 'Resilience Rating', 'Random stat: Resilience Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 0, 0, '', 0, 60, 1, 'LADDER resilience, armor'),
(15, 'Armor Penetration Rating', 'Random stat: Armor Penetration Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 303615, 0, '', 4, 60, 1, 'LADDER armor penetration, physical weapons'),
(16, 'Armor Penetration Rating', 'Random stat: Armor Penetration Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 28, 0, '', 4, 60, 1, 'LADDER armor penetration, leather/mail/plate'),
(17, 'Mana per 5 sec.', 'Random stat: Mana per 5 sec.. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 60, 1, 'LADDER mana regen, caster armor (cloth/leather/mail)'),
(18, 'Mana per 5 sec.', 'Random stat: Mana per 5 sec.. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 558096, 0, '', 0, 60, 1, 'LADDER mana regen, caster weapons'),
(19, 'Spell Penetration', 'Random stat: Spell Penetration. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 30, 1, 'LADDER spell penetration, caster armor'),
(20, 'Strength', 'Random stat: Strength. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 362, 0, 0, 0, 0, 0, 0, 1, 4, 24, 0, '', 0, 100, 1, 'LADDER plate + mail (enchant_id 362 = what this row rolled before the ladder)'),
(21, 'Strength', 'Random stat: Strength. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 362, 0, 0, 0, 0, 0, 0, 1, 2, 499, 0, '', 0, 100, 1, 'LADDER melee weapons (was +10 Strength)'),
(22, '+16 Strength', '+16 Strength (enchant 1043).', 1, 0, 1043, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 40, 0, 'OLD fixed roll, disabled: the Strength ladder covers it'),
(23, 'Agility', 'Random stat: Agility. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 358, 0, 0, 0, 0, 0, 0, 1, 4, 12, 0, '', 0, 100, 1, 'LADDER leather + mail (was +10 Agility)'),
(24, 'Agility', 'Random stat: Agility. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 358, 0, 0, 0, 0, 0, 0, 1, 2, 303503, 0, '', 0, 100, 1, 'LADDER agility weapons (was +10 Agility)'),
(25, 'Stamina', 'Random stat: Stamina. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 361, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 100, 1, 'LADDER any (was +10 Stamina)'),
(26, '+15 Stamina', '+15 Stamina (enchant 1068).', 1, 0, 1068, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 40, 0, 'OLD fixed roll, disabled: the Stamina ladder covers it'),
(27, 'Intellect', 'Random stat: Intellect. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 359, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 100, 1, 'LADDER cloth/leather/mail (was +10 Intellect)'),
(28, 'Spirit', 'Random stat: Spirit. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 360, 0, 0, 0, 0, 0, 0, 1, 4, 6, 0, '', 0, 80, 1, 'LADDER cloth + leather (was +10 Spirit)'),
(29, 'Spell Power', 'Random stat: Spell Power. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 432, 0, 0, 0, 0, 0, 0, 1, 4, 14, 0, '', 0, 80, 1, 'LADDER caster armor (was +12 Spell Power)'),
(30, 'Spell Power', 'Random stat: Spell Power. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 432, 0, 0, 0, 0, 0, 0, 1, 2, 558096, 0, '', 0, 80, 1, 'LADDER caster weapons (was +12 Spell Power)'),
(31, '+20 Spell Power', '+20 Spell Power (enchant 2323).', 1, 0, 2323, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 8, 30, 0, 'OLD fixed roll, disabled: the Spell Power ladder covers it'),
(32, 'Attack Power', 'Random stat: Attack Power. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 1591, 0, 0, 0, 0, 0, 0, 1, 4, 28, 0, '', 0, 80, 1, 'LADDER leather/mail/plate (was +20 Attack Power)'),
(33, 'Attack Power', 'Random stat: Attack Power. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 1596, 0, 0, 0, 0, 0, 0, 1, 2, 303615, 0, '', 0, 80, 1, 'LADDER physical weapons (was +30 Attack Power at +8 keys)'),
(34, 'Critical Strike Rating', 'Random stat: Critical Strike Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 195, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 4, 60, 1, 'LADDER any (was +14 Critical Strike Rating)'),
(35, 'Hit Rating', 'Random stat: Hit Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 3218, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 4, 60, 1, 'LADDER any (was +12 Hit Rating)'),
(36, '+10 Defense Rating', '+10 Defense Rating (enchant 3130).', 1, 0, 3130, 0, 0, 0, 0, 0, 0, 1, 4, 80, 0, '', 0, 60, 0, 'OLD fixed roll, disabled: Defense is not on the upgrade sheet'),
(37, 'Spell Penetration', 'Random stat: Spell Penetration. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 558096, 0, '', 0, 30, 1, 'LADDER spell penetration, caster weapons'),
(40, 'Crusader', 'Crusader (enchant 1900).', 1, 0, 1900, 0, 0, 0, 0, 0, 0, 1, 2, 499, 0, '', 7, 15, 1, 'classic weapon enchant proc'),
(41, 'Fiery Weapon', 'Fiery Weapon (enchant 803).', 1, 0, 803, 0, 0, 0, 0, 0, 0, 1, 2, 41459, 0, '', 7, 15, 1, 'classic weapon enchant proc'),
(42, 'Lifestealing', 'Lifestealing (enchant 1898).', 1, 0, 1898, 0, 0, 0, 0, 0, 0, 1, 2, 41459, 0, '', 10, 10, 1, 'classic weapon enchant proc'),
(38, 'Defense Rating', 'Random stat: Defense Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 60, 1, 'LADDER defense rating, any weapon or armor (incl. cloth)'),
(39, 'Expertise Rating', 'Random stat: Expertise Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 60, 1, 'LADDER expertise rating, any weapon or armor (incl. cloth)'),
(43, 'Dodge Rating', 'Random stat: Dodge Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 60, 1, 'LADDER dodge rating, any weapon or armor (incl. cloth)'),
(44, 'Parry Rating', 'Random stat: Parry Rating. Amount set by its upgrade level 1-10 (mythic_plus_upgrade_ladder).', 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, -1, 0, 0, '', 0, 60, 1, 'LADDER parry rating, any weapon or armor (incl. cloth)');

-- ---------------------------------------------------------------- .mplus testkit
-- Each row: give item_entry (tier 0 = the original item, 1..9 = its Mythic+ tier copy) with bonus_id already applied.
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

-- ===== Outland / Northrend bands (added for Burning Crusade / Wrath scaling) =====
-- Stat rows now come in item-level bands, chosen by the item's RequiredLevel (tier copies keep the base item's):
--   min_req_level / max_req_level  0 = no bound.  Classic rows 20-36: up to 60, Outland rows 50-68: 61-70,
--   Northrend rows 69-99: 71-80.  Your own rows (100+) without a band roll on everything, as before.
-- ilvl_scaling = 1: flat_value is multiplied by (item level / MythicPlus.Bonus.ProcReferenceItemLevel), capped by
--   MythicPlus.Bonus.ProcScaleMax, so the same proc row hits harder on an ilvl 226 item than on an ilvl 63 one.
-- (Rows 20-37 are upgrade-ladder rows now and roll on every item level, so the old 20-36 level bands are not set.)
-- Classic leveling dungeons (twink brackets): the level-60 sized stat rows (+16 Str, +20 SP, +30 AP...) would dwarf a
-- level 13-50 item, so they only roll on items that need level 40+. Leveling-dungeon loot below that rolls the
-- smaller stat rows 201-251 at the end of this file, plus the proc rows (< 20), the Classic weapon enchants 40-42
-- and its tier stat multiplier.
UPDATE `mythic_plus_bonus_pool` SET `max_req_level` = 60, `min_req_level` = 40 WHERE `bonus_id` IN (22, 26, 31, 36);
UPDATE `mythic_plus_bonus_pool` SET `max_req_level` = 70 WHERE `bonus_id` BETWEEN 40 AND 42;
UPDATE `mythic_plus_bonus_pool` SET `ilvl_scaling` = 1 WHERE `bonus_id` < 20 AND `type` IN (2, 3, 6);
INSERT INTO `mythic_plus_bonus_pool` (`bonus_id`, `name`, `description`, `type`, `enchant_id`, `item_class`, `item_subclass_mask`, `min_key_level`, `weight`, `min_req_level`, `max_req_level`, `comment`) VALUES
(50, '+15 Strength', 'Random stat: +15 Strength.', 1, 684, 4, 0, 0, 100, 61, 70, 'Outland band'),
(51, '+15 Strength', 'Random stat: +15 Strength.', 1, 684, 2, 0, 0, 100, 61, 70, 'Outland band'),
(52, '+15 Agility', 'Random stat: +15 Agility.', 1, 883, 4, 0, 0, 100, 61, 70, 'Outland band'),
(53, '+15 Agility', 'Random stat: +15 Agility.', 1, 883, 2, 0, 0, 100, 61, 70, 'Outland band'),
(54, '+18 Stamina', 'Random stat: +18 Stamina.', 1, 1071, -1, 0, 0, 100, 61, 70, 'Outland band'),
(55, '+15 Intellect', 'Random stat: +15 Intellect.', 1, 1118, 4, 0, 0, 100, 61, 70, 'Outland band'),
(56, '+15 Spirit', 'Random stat: +15 Spirit.', 1, 1144, 4, 0, 0, 100, 61, 70, 'Outland band'),
(57, '+20 Spell Power', 'Random stat: +20 Spell Power.', 1, 2323, -1, 0, 0, 100, 61, 70, 'Outland band'),
(58, '+30 Attack Power', 'Random stat: +30 Attack Power.', 1, 1596, -1, 0, 0, 100, 61, 70, 'Outland band'),
(59, '+16 Critical Strike Rating', 'Random stat: +16 Critical Strike Rating.', 1, 2773, -1, 0, 4, 100, 61, 70, 'Outland band'),
(60, '+15 Hit Rating', 'Random stat: +15 Hit Rating.', 1, 2935, -1, 0, 4, 100, 61, 70, 'Outland band'),
(61, '+15 Haste Rating', 'Random stat: +15 Haste Rating.', 1, 3825, -1, 0, 4, 100, 61, 70, 'Outland band'),
(62, '+15 Expertise Rating', 'Random stat: +15 Expertise Rating.', 1, 3231, -1, 0, 4, 100, 61, 70, 'Outland band'),
(63, '+15 Resilience Rating', 'Random stat: +15 Resilience Rating.', 1, 2933, 4, 0, 0, 100, 61, 70, 'Outland band'),
(64, '+15 Defense Rating', 'Random stat: +15 Defense Rating.', 1, 1950, 4, 88, 0, 100, 61, 70, 'Outland band'),
(65, '+14 Armor Penetration Rating', 'Random stat: +14 Armor Penetration Rating.', 1, 3652, -1, 0, 4, 100, 61, 70, 'Outland band'),
(66, 'Mongoose', 'Weapon enchant Mongoose (Agility and attack speed proc).', 1, 2673, 2, 0, 7, 100, 61, 70, 'Outland band'),
(67, 'Executioner', 'Weapon enchant Executioner (armor penetration proc).', 1, 3225, 2, 0, 7, 100, 61, 70, 'Outland band'),
(68, 'Spellsurge', 'Weapon enchant Spellsurge (party mana proc).', 1, 2674, 2, 0, 7, 100, 61, 70, 'Outland band'),
(69, '+25 Strength', 'Random stat: +25 Strength.', 1, 1052, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(70, '+25 Strength', 'Random stat: +25 Strength.', 1, 1052, 2, 0, 0, 100, 71, 80, 'Northrend band'),
(71, '+25 Agility', 'Random stat: +25 Agility.', 1, 1102, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(72, '+25 Agility', 'Random stat: +25 Agility.', 1, 1102, 2, 0, 0, 100, 71, 80, 'Northrend band'),
(73, '+30 Stamina', 'Random stat: +30 Stamina.', 1, 1083, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(74, '+25 Intellect', 'Random stat: +25 Intellect.', 1, 1128, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(75, '+25 Spirit', 'Random stat: +25 Spirit.', 1, 1154, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(76, '+30 Spell Power', 'Random stat: +30 Spell Power.', 1, 2332, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(77, '+50 Attack Power', 'Random stat: +50 Attack Power.', 1, 1606, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(78, '+20 Critical Strike Rating', 'Random stat: +20 Critical Strike Rating.', 1, 3527, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(79, '+20 Hit Rating', 'Random stat: +20 Hit Rating.', 1, 3234, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(80, '+20 Haste Rating', 'Random stat: +20 Haste Rating.', 1, 3531, -1, 0, 0, 100, 71, 80, 'Northrend band'),
(81, '+20 Armor Penetration Rating', 'Random stat: +20 Armor Penetration Rating.', 1, 3525, -1, 0, 4, 100, 71, 80, 'Northrend band'),
(82, '+20 Expertise Rating', 'Random stat: +20 Expertise Rating.', 1, 3524, -1, 0, 4, 100, 71, 80, 'Northrend band'),
(83, '+20 Resilience Rating', 'Random stat: +20 Resilience Rating.', 1, 3245, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(84, '+20 Defense Rating', 'Random stat: +20 Defense Rating.', 1, 1952, 4, 88, 0, 100, 71, 80, 'Northrend band'),
(85, '+20 Dodge Rating', 'Random stat: +20 Dodge Rating.', 1, 3522, 4, 0, 0, 100, 71, 80, 'Northrend band'),
(86, '+20 Parry Rating', 'Random stat: +20 Parry Rating.', 1, 3523, 4, 88, 0, 100, 71, 80, 'Northrend band'),
(87, '+34 Critical Strike Rating', 'Random stat: +34 Critical Strike Rating.', 1, 3738, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(88, '+34 Haste Rating', 'Random stat: +34 Haste Rating.', 1, 3739, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(89, '+34 Hit Rating', 'Random stat: +34 Hit Rating.', 1, 3742, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(90, '+34 Armor Penetration Rating', 'Random stat: +34 Armor Penetration Rating.', 1, 3745, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(91, '+40 Strength', 'Random stat: +40 Strength.', 1, 1067, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(92, '+40 Agility', 'Random stat: +40 Agility.', 1, 1117, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(93, '+40 Intellect', 'Random stat: +40 Intellect.', 1, 1143, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(94, '+50 Spell Power', 'Random stat: +50 Spell Power.', 1, 3830, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(95, '+70 Attack Power', 'Random stat: +70 Attack Power.', 1, 1616, -1, 0, 10, 100, 71, 80, 'Northrend band'),
(96, 'Berserking', 'Weapon enchant Berserking (attack power proc).', 1, 3789, 2, 0, 7, 100, 71, 80, 'Northrend band'),
(97, 'Black Magic', 'Weapon enchant Black Magic (haste proc on spells).', 1, 3790, 2, 0, 7, 100, 71, 80, 'Northrend band'),
(98, 'Icebreaker', 'Weapon enchant Icebreaker (fire damage proc).', 1, 3239, 2, 0, 7, 100, 71, 80, 'Northrend band'),
(99, 'Blood Draining', 'Weapon enchant Blood Draining (heal proc at low health).', 1, 3870, 2, 0, 10, 100, 71, 80, 'Northrend band');

-- ===== Classic leveling bands (items whose RequiredLevel is below 40) =====
-- NOTE: since the upgrade ladder these rows are switched off (enabled = 0, see the end of this file); leveling items
-- roll the same ladder rows as everything else. They stay in the table so items that already have them still show them.
-- Ids 201-251 are reserved for these rows (the file deletes exactly bonus_id < 100 and 201-251 on re-import, so your
-- own rows 100-200 and 252+ are kept; please do not use 201-251 for your own bonuses).
-- Same 17 rolls as Classic rows 20-36 with the same item class / subclass filters, min_key_level and weight, but
-- smaller amounts from real SpellItemEnchantment ids:
--   201-217  required level 1-19   +2 (+3) primary stats, +2 (+4) SP, +4 (+6) AP, +2 crit, +2 hit, +2 defense
--   218-234  required level 20-29  +3 (+5) primary stats, +4 (+6) SP, +6 (+10) AP, +4 crit, +4 hit, +4 defense
--   235-251  required level 30-39  +5 (+7) primary stats, +7 (+9) SP, +10 (+14) AP, +6 crit, +6 hit, +6 defense
--   "(+N)" = the bigger roll, gated at key +8 like the Classic bigger rolls (22, 26, 31, 33).
DELETE FROM `mythic_plus_bonus_pool` WHERE `bonus_id` BETWEEN 201 AND 251;
INSERT INTO `mythic_plus_bonus_pool` (`bonus_id`, `name`, `description`, `type`, `enchant_id`, `item_class`, `item_subclass_mask`, `min_key_level`, `weight`, `min_req_level`, `max_req_level`, `comment`) VALUES
-- required level 1-19
(201, '+2 Strength', '+2 Strength (enchant 69).', 1, 69, 4, 24, 0, 100, 0, 19, 'like 20, required level 1-19'),
(202, '+2 Strength', '+2 Strength (enchant 69).', 1, 69, 2, 499, 0, 100, 0, 19, 'like 21, required level 1-19'),
(203, '+3 Strength', '+3 Strength (enchant 70).', 1, 70, -1, 0, 8, 40, 0, 19, 'like 22, required level 1-19, bigger roll'),
(204, '+2 Agility', '+2 Agility (enchant 75).', 1, 75, 4, 12, 0, 100, 0, 19, 'like 23, required level 1-19'),
(205, '+2 Agility', '+2 Agility (enchant 75).', 1, 75, 2, 303503, 0, 100, 0, 19, 'like 24, required level 1-19'),
(206, '+2 Stamina', '+2 Stamina (enchant 72).', 1, 72, -1, 0, 0, 100, 0, 19, 'like 25, required level 1-19'),
(207, '+3 Stamina', '+3 Stamina (enchant 73).', 1, 73, -1, 0, 8, 40, 0, 19, 'like 26, required level 1-19, bigger roll'),
(208, '+2 Intellect', '+2 Intellect (enchant 80).', 1, 80, 4, 14, 0, 100, 0, 19, 'like 27, required level 1-19'),
(209, '+2 Spirit', '+2 Spirit (enchant 83).', 1, 83, 4, 6, 0, 80, 0, 19, 'like 28, required level 1-19'),
(210, '+2 Spell Power', '+2 Spell Power (enchant 207).', 1, 207, 4, 14, 0, 80, 0, 19, 'like 29, required level 1-19'),
(211, '+2 Spell Power', '+2 Spell Power (enchant 207).', 1, 207, 2, 558096, 0, 80, 0, 19, 'like 30, required level 1-19'),
(212, '+4 Spell Power', '+4 Spell Power (enchant 208).', 1, 208, -1, 0, 8, 30, 0, 19, 'like 31, required level 1-19, bigger roll'),
(213, '+4 Attack Power', '+4 Attack Power (enchant 1583).', 1, 1583, 4, 28, 0, 80, 0, 19, 'like 32, required level 1-19'),
(214, '+6 Attack Power', '+6 Attack Power (enchant 1584).', 1, 1584, 2, 303615, 8, 30, 0, 19, 'like 33, required level 1-19, bigger roll'),
(215, '+2 Critical Strike Rating', '+2 Critical Strike Rating (enchant 2857).', 1, 2857, -1, 0, 4, 60, 0, 19, 'like 34, required level 1-19'),
(216, '+2 Hit Rating', '+2 Hit Rating (enchant 2886).', 1, 2886, -1, 0, 4, 60, 0, 19, 'like 35, required level 1-19'),
(217, '+2 Defense Rating', '+2 Defense Rating (enchant 111).', 1, 111, 4, 80, 0, 60, 0, 19, 'like 36, required level 1-19'),
-- required level 20-29
(218, '+3 Strength', '+3 Strength (enchant 70).', 1, 70, 4, 24, 0, 100, 20, 29, 'like 20, required level 20-29'),
(219, '+3 Strength', '+3 Strength (enchant 70).', 1, 70, 2, 499, 0, 100, 20, 29, 'like 21, required level 20-29'),
(220, '+5 Strength', '+5 Strength (enchant 107).', 1, 107, -1, 0, 8, 40, 20, 29, 'like 22, required level 20-29, bigger roll'),
(221, '+3 Agility', '+3 Agility (enchant 76).', 1, 76, 4, 12, 0, 100, 20, 29, 'like 23, required level 20-29'),
(222, '+3 Agility', '+3 Agility (enchant 76).', 1, 76, 2, 303503, 0, 100, 20, 29, 'like 24, required level 20-29'),
(223, '+3 Stamina', '+3 Stamina (enchant 73).', 1, 73, -1, 0, 0, 100, 20, 29, 'like 25, required level 20-29'),
(224, '+5 Stamina', '+5 Stamina (enchant 103).', 1, 103, -1, 0, 8, 40, 20, 29, 'like 26, required level 20-29, bigger roll'),
(225, '+3 Intellect', '+3 Intellect (enchant 81).', 1, 81, 4, 14, 0, 100, 20, 29, 'like 27, required level 20-29'),
(226, '+3 Spirit', '+3 Spirit (enchant 84).', 1, 84, 4, 6, 0, 80, 20, 29, 'like 28, required level 20-29'),
(227, '+4 Spell Power', '+4 Spell Power (enchant 208).', 1, 208, 4, 14, 0, 80, 20, 29, 'like 29, required level 20-29'),
(228, '+4 Spell Power', '+4 Spell Power (enchant 208).', 1, 208, 2, 558096, 0, 80, 20, 29, 'like 30, required level 20-29'),
(229, '+6 Spell Power', '+6 Spell Power (enchant 210).', 1, 210, -1, 0, 8, 30, 20, 29, 'like 31, required level 20-29, bigger roll'),
(230, '+6 Attack Power', '+6 Attack Power (enchant 1584).', 1, 1584, 4, 28, 0, 80, 20, 29, 'like 32, required level 20-29'),
(231, '+10 Attack Power', '+10 Attack Power (enchant 1586).', 1, 1586, 2, 303615, 8, 30, 20, 29, 'like 33, required level 20-29, bigger roll'),
(232, '+4 Critical Strike Rating', '+4 Critical Strike Rating (enchant 2864).', 1, 2864, -1, 0, 4, 60, 20, 29, 'like 34, required level 20-29'),
(233, '+4 Hit Rating', '+4 Hit Rating (enchant 2873).', 1, 2873, -1, 0, 4, 60, 20, 29, 'like 35, required level 20-29'),
(234, '+4 Defense Rating', '+4 Defense Rating (enchant 113).', 1, 113, 4, 80, 0, 60, 20, 29, 'like 36, required level 20-29'),
-- required level 30-39
(235, '+5 Strength', '+5 Strength (enchant 107).', 1, 107, 4, 24, 0, 100, 30, 39, 'like 20, required level 30-39'),
(236, '+5 Strength', '+5 Strength (enchant 107).', 1, 107, 2, 499, 0, 100, 30, 39, 'like 21, required level 30-39'),
(237, '+7 Strength', '+7 Strength (enchant 109).', 1, 109, -1, 0, 8, 40, 30, 39, 'like 22, required level 30-39, bigger roll'),
(238, '+5 Agility', '+5 Agility (enchant 91).', 1, 91, 4, 12, 0, 100, 30, 39, 'like 23, required level 30-39'),
(239, '+5 Agility', '+5 Agility (enchant 91).', 1, 91, 2, 303503, 0, 100, 30, 39, 'like 24, required level 30-39'),
(240, '+5 Stamina', '+5 Stamina (enchant 103).', 1, 103, -1, 0, 0, 100, 30, 39, 'like 25, required level 30-39'),
(241, '+7 Stamina', '+7 Stamina (enchant 105).', 1, 105, -1, 0, 8, 40, 30, 39, 'like 26, required level 30-39, bigger roll'),
(242, '+5 Intellect', '+5 Intellect (enchant 95).', 1, 95, 4, 14, 0, 100, 30, 39, 'like 27, required level 30-39'),
(243, '+5 Spirit', '+5 Spirit (enchant 99).', 1, 99, 4, 6, 0, 80, 30, 39, 'like 28, required level 30-39'),
(244, '+7 Spell Power', '+7 Spell Power (enchant 211).', 1, 211, 4, 14, 0, 80, 30, 39, 'like 29, required level 30-39'),
(245, '+7 Spell Power', '+7 Spell Power (enchant 211).', 1, 211, 2, 558096, 0, 80, 30, 39, 'like 30, required level 30-39'),
(246, '+9 Spell Power', '+9 Spell Power (enchant 430).', 1, 430, -1, 0, 8, 30, 30, 39, 'like 31, required level 30-39, bigger roll'),
(247, '+10 Attack Power', '+10 Attack Power (enchant 1586).', 1, 1586, 4, 28, 0, 80, 30, 39, 'like 32, required level 30-39'),
(248, '+14 Attack Power', '+14 Attack Power (enchant 1588).', 1, 1588, 2, 303615, 8, 30, 30, 39, 'like 33, required level 30-39, bigger roll'),
(249, '+6 Critical Strike Rating', '+6 Critical Strike Rating (enchant 2695).', 1, 2695, -1, 0, 4, 60, 30, 39, 'like 34, required level 30-39'),
(250, '+6 Hit Rating', '+6 Hit Rating (enchant 2697).', 1, 2697, -1, 0, 4, 60, 30, 39, 'like 35, required level 30-39'),
(251, '+6 Defense Rating', '+6 Defense Rating (enchant 115).', 1, 115, 4, 80, 0, 60, 30, 39, 'like 36, required level 30-39');

-- ===== Upgrade ladder (replaces the fixed stat amounts) =====
-- Stat rows take their amount from mythic_plus_upgrade_ladder by upgrade level 1..10 (see the header). Twink /
-- leveling items get the same ladder amounts as level 80 items; the smaller leveling rows 201-251 and the
-- Outland / Northrend fixed rows are switched off so drops never mix the old fixed amounts with the ladder.
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 0 WHERE `bonus_id` < 100 OR `bonus_id` BETWEEN 201 AND 251;
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 1  WHERE `bonus_id` IN (20, 21);     -- Strength
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 2  WHERE `bonus_id` IN (23, 24);     -- Agility
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 3  WHERE `bonus_id` = 25;            -- Stamina
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 4  WHERE `bonus_id` = 27;            -- Intellect
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 5  WHERE `bonus_id` = 28;            -- Spirit
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 6  WHERE `bonus_id` = 35;            -- Hit Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 7  WHERE `bonus_id` = 34;            -- Critical Strike Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 8  WHERE `bonus_id` = 13;            -- Haste Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 9  WHERE `bonus_id` = 14;            -- Resilience Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 10 WHERE `bonus_id` IN (15, 16);     -- Armor Penetration Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 11 WHERE `bonus_id` IN (17, 18);     -- Mana per 5 sec.
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 12 WHERE `bonus_id` IN (29, 30);     -- Spell Power
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 13 WHERE `bonus_id` IN (19, 37);     -- Spell Penetration
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 14 WHERE `bonus_id` IN (32, 33);     -- Attack Power
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 15 WHERE `bonus_id` = 38;            -- Defense Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 16 WHERE `bonus_id` = 39;            -- Expertise Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 17 WHERE `bonus_id` = 43;            -- Dodge Rating
UPDATE `mythic_plus_bonus_pool` SET `upgrade_stat` = 18 WHERE `bonus_id` = 44;            -- Parry Rating
UPDATE `mythic_plus_bonus_pool` SET `min_req_level` = 0, `max_req_level` = 0 WHERE `upgrade_stat` > 0 AND `bonus_id` < 100;
-- old fixed stat rows: kept for items that already have them, never rolled again
UPDATE `mythic_plus_bonus_pool` SET `enabled` = 0
 WHERE `bonus_id` IN (22, 26, 31, 36) OR `bonus_id` BETWEEN 50 AND 65 OR `bonus_id` BETWEEN 69 AND 95 OR `bonus_id` BETWEEN 201 AND 251;
