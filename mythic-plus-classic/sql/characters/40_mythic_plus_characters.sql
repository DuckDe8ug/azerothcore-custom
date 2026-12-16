-- mod-mythic-plus-classic : character tables. Import into acore_characters.

CREATE TABLE IF NOT EXISTS `mythic_plus_keystone` (
  `guid`       INT UNSIGNED     NOT NULL COMMENT 'characters.guid',
  `dungeon_id` INT UNSIGNED     NOT NULL,
  `level`      TINYINT UNSIGNED NOT NULL,
  `updated`    INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'unix time',
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: current key per character';

CREATE TABLE IF NOT EXISTS `mythic_plus_runs` (
  `id`             INT UNSIGNED      NOT NULL AUTO_INCREMENT,
  `instance_id`    INT UNSIGNED      NOT NULL DEFAULT 0,
  `map_id`         INT UNSIGNED      NOT NULL DEFAULT 0,
  `dungeon_id`     INT UNSIGNED      NOT NULL DEFAULT 0,
  `level`          TINYINT UNSIGNED  NOT NULL DEFAULT 0,
  `affixes`        VARCHAR(64)       NOT NULL DEFAULT '',
  `owner_guid`     INT UNSIGNED      NOT NULL DEFAULT 0,
  `members`        TEXT,
  `start_time`     BIGINT UNSIGNED   NOT NULL DEFAULT 0,
  `duration_sec`   INT UNSIGNED      NOT NULL DEFAULT 0,
  `time_limit_sec` INT UNSIGNED      NOT NULL DEFAULT 0,
  `deaths`         INT UNSIGNED      NOT NULL DEFAULT 0,
  `result`         TINYINT UNSIGNED  NOT NULL DEFAULT 0 COMMENT '1 timed, 2 overtime, 3 abandoned',
  `key_change`     TINYINT           NOT NULL DEFAULT 0,
  PRIMARY KEY (`id`),
  KEY `idx_owner` (`owner_guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: run history';

CREATE TABLE IF NOT EXISTS `mythic_item_bonus` (
  `item_guid`    INT UNSIGNED     NOT NULL COMMENT 'item_instance.guid',
  `bonus_id`     INT UNSIGNED     NOT NULL COMMENT 'world.mythic_plus_bonus_pool',
  `enchant_slot` TINYINT UNSIGNED NOT NULL DEFAULT 255 COMMENT 'stat bonuses: enchant slot used, 255 = none',
  `item_entry`   INT UNSIGNED     NOT NULL DEFAULT 0,
  `created`      INT UNSIGNED     NOT NULL DEFAULT 0,
  PRIMARY KEY (`item_guid`, `bonus_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: random bonuses per item';

CREATE TABLE IF NOT EXISTS `mythic_plus_raid_level` (
  `guid`        INT UNSIGNED     NOT NULL COMMENT 'characters.guid',
  `level`       TINYINT UNSIGNED NOT NULL DEFAULT 2 COMMENT 'raid level this character starts Mythic+ raids at (as raid leader)',
  `best_level`  TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'highest raid level completed in time; level may be set up to best_level + 1',
  `updated`     INT UNSIGNED     NOT NULL DEFAULT 0 COMMENT 'unix time',
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-mythic-plus-classic: Mythic+ raid level per character';
