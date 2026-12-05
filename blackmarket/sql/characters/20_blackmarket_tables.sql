-- 20_blackmarket_tables.sql  -> import into acore_characters (idempotent)
CREATE TABLE IF NOT EXISTS `custom_blackmarket_auction` (
  `id`           INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `item_entry`   INT UNSIGNED NOT NULL,
  `quantity`     SMALLINT UNSIGNED NOT NULL DEFAULT 1,
  `tier`         CHAR(1) NOT NULL DEFAULT 'B',
  `start_bid`    BIGINT UNSIGNED NOT NULL COMMENT 'copper',
  `current_bid`  BIGINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'copper, 0 = no bids',
  `bidder_guid`  INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'characters.guid of the leading bidder',
  `bidder_name`  VARCHAR(12) NOT NULL DEFAULT '',
  `bid_count`    INT UNSIGNED NOT NULL DEFAULT 0,
  `start_time`   INT UNSIGNED NOT NULL COMMENT 'unix time',
  `end_time`     INT UNSIGNED NOT NULL COMMENT 'unix time',
  `status`       TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 active, 1 sold+mailed, 2 expired unsold, 3 delivery failed (bidder refunded)',
  `settled_time` INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (`id`),
  KEY `idx_status_end` (`status`, `end_time`),
  KEY `idx_item_start` (`item_entry`, `start_time`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Black Market auctions (lua_scripts/blackmarket.lua)';

CREATE TABLE IF NOT EXISTS `custom_blackmarket_bid_log` (
  `id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `auction_id` INT UNSIGNED NOT NULL,
  `guid`       INT UNSIGNED NOT NULL,
  `name`       VARCHAR(12) NOT NULL,
  `amount`     BIGINT UNSIGNED NOT NULL COMMENT 'copper',
  `bid_time`   INT UNSIGNED NOT NULL,
  PRIMARY KEY (`id`),
  KEY `idx_auction` (`auction_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Every accepted Black Market bid';

CREATE TABLE IF NOT EXISTS `custom_blackmarket_state` (
  `k` VARCHAR(32) NOT NULL,
  `v` VARCHAR(64) NOT NULL,
  PRIMARY KEY (`k`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Black Market key/value state (last_rotation)';
