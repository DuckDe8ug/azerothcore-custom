-- mod-mythic-plus-classic : world tables + seed data (affixes, weekly rotation, loot tiers)
-- Import into acore_world FIRST (before 41..45). Re-runnable: tables are created if missing, seed rows replaced.

CREATE TABLE IF NOT EXISTS `mythic_plus_dungeons` (
  `id`              INT UNSIGNED     NOT NULL COMMENT '1-199 generated (41_*.sql), 200+ your own rows',
  `name`            VARCHAR(64)      NOT NULL DEFAULT '',
  `map_id`          INT UNSIGNED     NOT NULL,
  `end_boss_entry`  INT UNSIGNED     NOT NULL COMMENT 'killing this creature completes the run; 0 = complete on the last-encounter event (scripted endings)',
  `timer_sec`       INT UNSIGNED     NOT NULL DEFAULT 1800 COMMENT '0 = no timer (raids)',
  `boss_entries`    VARCHAR(512)     NOT NULL DEFAULT '' COMMENT 'comma list: Tyrannical targets, boss counter',
  `enabled`         TINYINT UNSIGNED NOT NULL DEFAULT 1,
  `kind`            TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 dungeon (keystone), 1 raid (raid level)',
  `difficulty_mask` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'bit 1<<map difficulty: 1 normal/10N, 2 heroic/25N, 4 10H, 8 25H; 0 = any',
  `bracket`         TINYINT UNSIGNED NOT NULL DEFAULT 60 COMMENT 'keystone bracket = top of its level band: 19/29/39/49 Classic leveling, 60 Classic, 70 Outland, 80 Northrend',
  `req_ip_state`    TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'mod-individual-progression state needed (IP gating mode)',
  `min_level`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'character level needed for a key / raid start',
  `scale_level`     TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'raise lower-level enemies to this level (health/damage follow); 0 = keep',
  `hp_mult`         FLOAT            NOT NULL DEFAULT 1 COMMENT 'extra health multiplier for this row (on top of the level scaling)',
  `dmg_mult`        FLOAT            NOT NULL DEFAULT 1 COMMENT 'extra damage multiplier for this row',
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
  `min_req_level`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'only items whose RequiredLevel is >= this (0 = no bound)',
  `max_req_level`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'only items whose RequiredLevel is <= this (0 = no bound)',
  `ilvl_scaling`        TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '1 = flat_value is multiplied by item level / MythicPlus.Bonus.ProcReferenceItemLevel',
  `upgrade_stat`        TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'type 1: > 0 = amount from mythic_plus_upgrade_ladder (stat id), upgrade level 1..10 rolled from the tier chance row',
  `min_key_level`       TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `weight`              INT UNSIGNED     NOT NULL DEFAULT 100,
  `enabled`             TINYINT UNSIGNED NOT NULL DEFAULT 1,
  `comment`             VARCHAR(255)     NOT NULL DEFAULT '',
  PRIMARY KEY (`bonus_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic';

-- Stat amounts per upgrade level (1..10). Filled by sql/world/46_mythic_plus_upgrade_ladder.sql.
CREATE TABLE IF NOT EXISTS `mythic_plus_upgrade_ladder` (
  `stat`       TINYINT UNSIGNED NOT NULL COMMENT 'stat id, referenced by mythic_plus_bonus_pool.upgrade_stat',
  `level`      TINYINT UNSIGNED NOT NULL COMMENT 'upgrade level 1..10',
  `stat_name`  VARCHAR(64)      NOT NULL DEFAULT '',
  `item_mod`   INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'ItemModType the enchant applies (checked at startup)',
  `amount`     INT UNSIGNED     NOT NULL DEFAULT 0,
  `enchant_id` INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'SpellItemEnchantment id (client dbc, or a server-only spellitemenchantment_dbc row)',
  `custom`     TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '1 = server-only enchant row: the stat applies, the 3.3.5 client tooltip may not show it',
  `fallback_enchant_id` INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'server-only row used if enchant_id fails the startup check',
  PRIMARY KEY (`stat`, `level`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: upgrade-level stat ladders';

CREATE TABLE IF NOT EXISTS `mythic_plus_testkit` (
  `sort`       TINYINT UNSIGNED NOT NULL,
  `item_entry` INT UNSIGNED     NOT NULL,
  `tier`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 = the original item, 1..9 = the tier copy',
  `bonus_id`   INT UNSIGNED     NOT NULL DEFAULT 0,
  `comment`    VARCHAR(255)     NOT NULL DEFAULT '',
  PRIMARY KEY (`sort`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: items handed out by .mplus testkit';

-- ---------------------------------------------------------------------------------------------------
-- UPGRADE from the Classic-only version: add the new columns to existing tables (idempotent, MySQL 8 and
-- MariaDB). Fresh installs already have them from the CREATE TABLE statements above, so these do nothing.
-- ---------------------------------------------------------------------------------------------------
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `kind` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'kind');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `difficulty_mask` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'difficulty_mask');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `bracket` TINYINT UNSIGNED NOT NULL DEFAULT 60', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'bracket');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `req_ip_state` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'req_ip_state');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `min_level` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'min_level');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `scale_level` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'scale_level');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `hp_mult` FLOAT NOT NULL DEFAULT 1', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'hp_mult');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_dungeons` ADD COLUMN `dmg_mult` FLOAT NOT NULL DEFAULT 1', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_dungeons' AND COLUMN_NAME = 'dmg_mult');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_bonus_pool` ADD COLUMN `min_req_level` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_bonus_pool' AND COLUMN_NAME = 'min_req_level');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_bonus_pool` ADD COLUMN `max_req_level` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_bonus_pool' AND COLUMN_NAME = 'max_req_level');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_bonus_pool` ADD COLUMN `ilvl_scaling` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_bonus_pool' AND COLUMN_NAME = 'ilvl_scaling');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_bonus_pool` ADD COLUMN `upgrade_stat` TINYINT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_bonus_pool' AND COLUMN_NAME = 'upgrade_stat');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
SET @s = (SELECT IF(COUNT(*) = 0, 'ALTER TABLE `mythic_plus_upgrade_ladder` ADD COLUMN `fallback_enchant_id` INT UNSIGNED NOT NULL DEFAULT 0', 'DO 0') FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'mythic_plus_upgrade_ladder' AND COLUMN_NAME = 'fallback_enchant_id');
PREPARE mp_st FROM @s; EXECUTE mp_st; DEALLOCATE PREPARE mp_st;
ALTER TABLE `mythic_plus_dungeons` MODIFY `boss_entries` VARCHAR(512) NOT NULL DEFAULT '';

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
(5, 15, 30, 1.45),
-- keys +31 .. +50 (MythicPlus.MaxLevel 50): one more tier every 5 key levels, +6 item level each, stat steps keep growing.
-- Tier 9 is the last possible tier (entry = 1000000 + base * 10 + tier has one digit for the tier).
(6, 31, 36, 1.57),
(7, 36, 42, 1.70),
(8, 41, 48, 1.84),
(9, 46, 54, 2.00);
