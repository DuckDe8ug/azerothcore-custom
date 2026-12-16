-- mod-mythic-plus-classic : world tables + seed data (affixes, weekly rotation, loot tiers)
-- Import into acore_world FIRST (before 41..45). Re-runnable: tables are created if missing, seed rows replaced.

CREATE TABLE IF NOT EXISTS `mythic_plus_dungeons` (
  `id`             INT UNSIGNED     NOT NULL,
  `name`           VARCHAR(64)      NOT NULL DEFAULT '',
  `map_id`         INT UNSIGNED     NOT NULL,
  `end_boss_entry` INT UNSIGNED     NOT NULL COMMENT 'killing this creature completes the key',
  `timer_sec`      INT UNSIGNED     NOT NULL DEFAULT 1800,
  `boss_entries`   VARCHAR(255)     NOT NULL DEFAULT '' COMMENT 'comma list, informational (.mplus status)',
  `enabled`        TINYINT UNSIGNED NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_loot_pool` (
  `dungeon_id`   INT UNSIGNED     NOT NULL,
  `base_entry`   INT UNSIGNED     NOT NULL COMMENT 'original item_template entry',
  `extra1_type`  TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'ItemModType of the equip-spell stat (45 SP, 38 AP, 31 hit...) used by 42_ to scale it',
  `extra1_value` INT              NOT NULL DEFAULT 0,
  `extra2_type`  TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `extra2_value` INT              NOT NULL DEFAULT 0,
  `comment`      VARCHAR(255)     NOT NULL DEFAULT '',
  PRIMARY KEY (`dungeon_id`, `base_entry`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_affixes` (
  `id`          INT UNSIGNED     NOT NULL COMMENT 'hard-wired in code: 1..9',
  `name`        VARCHAR(32)      NOT NULL,
  `description` VARCHAR(255)     NOT NULL DEFAULT '',
  `min_level`   TINYINT UNSIGNED NOT NULL DEFAULT 2,
  `enabled`     TINYINT UNSIGNED NOT NULL DEFAULT 1,
  `param1`      FLOAT            NOT NULL DEFAULT 0,
  `param2`      FLOAT            NOT NULL DEFAULT 0,
  `param3`      FLOAT            NOT NULL DEFAULT 0,
  `spell_id`    INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'optional visual',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_affix_rotation` (
  `week_index` TINYINT UNSIGNED NOT NULL,
  `affix1`     INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'from +2',
  `affix2`     INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'from +4 (affix min_level)',
  `affix3`     INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'from +7 (affix min_level)',
  PRIMARY KEY (`week_index`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_loot_tiers` (
  `tier`          TINYINT UNSIGNED NOT NULL COMMENT '1..9, tier item entry = 1000000 + base*10 + tier',
  `min_key_level` TINYINT UNSIGNED NOT NULL,
  `ilvl_add`      INT              NOT NULL DEFAULT 0,
  `stat_mult`     FLOAT            NOT NULL DEFAULT 1,
  PRIMARY KEY (`tier`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_bonus_pool` (
  `bonus_id`            INT UNSIGNED     NOT NULL,
  `name`                VARCHAR(64)      NOT NULL,
  `description`         VARCHAR(255)     NOT NULL DEFAULT '' COMMENT 'shown in chat / .mplus bonus',
  `type`                TINYINT UNSIGNED NOT NULL COMMENT '1 stat enchant, 2 proc when struck, 3 proc on spell cast, 4 extra melee swing, 5 double special attack, 6 proc on melee hit',
  `spell_id`            INT UNSIGNED     NOT NULL DEFAULT 0,
  `enchant_id`          INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'type 1: SpellItemEnchantment.dbc id',
  `proc_chance`         FLOAT            NOT NULL DEFAULT 0 COMMENT 'percent',
  `icd_ms`              INT UNSIGNED     NOT NULL DEFAULT 0,
  `scaling_stat`        TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 none, 1 AP, 2 SP, 3 max(AP,SP), 4 ranged AP',
  `coefficient`         FLOAT            NOT NULL DEFAULT 0,
  `flat_value`          INT              NOT NULL DEFAULT 0,
  `bp_effect`           TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'spell effect index (0..2) that receives flat + coefficient*stat',
  `target`              TINYINT UNSIGNED NOT NULL DEFAULT 1 COMMENT '0 self (AoE around you), 1 enemy',
  `item_class`          INT              NOT NULL DEFAULT -1 COMMENT '-1 any, 2 weapon, 4 armor',
  `item_subclass_mask`  INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'bit (1<<subclass), 0 = any',
  `inventory_type_mask` INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'bit (1<<InventoryType), 0 = any',
  `item_entries`        VARCHAR(1024)    NOT NULL DEFAULT '' COMMENT 'comma list of base or tier entries; if set ONLY these items',
  `min_key_level`       TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `weight`              INT UNSIGNED     NOT NULL DEFAULT 100,
  `enabled`             TINYINT UNSIGNED NOT NULL DEFAULT 1,
  `comment`             VARCHAR(255)     NOT NULL DEFAULT '',
  PRIMARY KEY (`bonus_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

CREATE TABLE IF NOT EXISTS `mythic_plus_testkit` (
  `sort`       TINYINT UNSIGNED NOT NULL,
  `item_entry` INT UNSIGNED     NOT NULL,
  `tier`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 = the original item, 1..5 = the tier copy',
  `bonus_id`   INT UNSIGNED     NOT NULL DEFAULT 0,
  `comment`    VARCHAR(255)     NOT NULL DEFAULT '',
  PRIMARY KEY (`sort`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: items handed out by .mplus testkit';

DELETE FROM `mythic_plus_affixes`;
INSERT INTO `mythic_plus_affixes` (`id`, `name`, `description`, `min_level`, `enabled`, `param1`, `param2`, `param3`, `spell_id`) VALUES
(1, 'Fortified',  'Non-boss enemies have param1% more health and deal param2% more damage.',                     2, 1, 20, 30, 0, 0),
(2, 'Tyrannical', 'Bosses have param1% more health and deal param2% more damage.',                               2, 1, 30, 15, 0, 0),
(3, 'Bolstering', 'When a non-boss dies, allies within param2 yd gain param1% health and damage (stacks).',      4, 1, 20, 30, 0, 0),
(4, 'Raging',     'Non-boss enemies enrage below param1% health, dealing param2% more damage.',                  4, 1, 30, 50, 0, 0),
(5, 'Sanguine',   'Slain non-bosses leave ichor for param3 s: heals enemies param1%/s, hurts players param2%/s.',4, 1, 5, 3, 20, 0),
(6, 'Bursting',   'Each slain non-boss makes the group lose param1% max health over 4 s (stacks).',              4, 1, 8, 0, 0, 0),
(7, 'Explosive',  'Every param1 s an orb spawns near the group; kill it within param3 s or it hits all for param2%.', 4, 1, 12, 25, 8, 0),
(8, 'Grievous',   'Players below param2% health lose param1% max health every 3 s until healed above it.',       7, 1, 1.5, 90, 0, 0),
(9, 'Quaking',    'Every param1 s the ground quakes: param2% max health to every player.',                       7, 1, 20, 10, 0, 0);

DELETE FROM `mythic_plus_affix_rotation`;
INSERT INTO `mythic_plus_affix_rotation` (`week_index`, `affix1`, `affix2`, `affix3`) VALUES
(0, 1, 3, 8), (1, 2, 4, 9), (2, 1, 5, 9), (3, 2, 6, 8), (4, 1, 7, 9),
(5, 2, 3, 8), (6, 1, 4, 8), (7, 2, 5, 9), (8, 1, 6, 9), (9, 2, 7, 8);

DELETE FROM `mythic_plus_loot_tiers`;
INSERT INTO `mythic_plus_loot_tiers` (`tier`, `min_key_level`, `ilvl_add`, `stat_mult`) VALUES
(1,  2,  6, 1.08),
(2,  5, 12, 1.16),
(3,  8, 18, 1.25),
(4, 11, 24, 1.34),
(5, 15, 30, 1.45);
