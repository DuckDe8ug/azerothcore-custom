-- 30_legendary_rank_log.sql  -> import into acore_characters (idempotent)
-- Audit log of every rank-up attempt (lua_scripts/legendary_ranks.lua). The inventory itself is NOT stored here:
-- the swap is committed by player:SaveToDB() in the core's own single transaction.
CREATE TABLE IF NOT EXISTS `custom_legendary_rank_log` (
  `id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `guid`       INT UNSIGNED NOT NULL COMMENT 'characters.guid',
  `name`       VARCHAR(12)  NOT NULL DEFAULT '',
  `ladder`     VARCHAR(32)  NOT NULL,
  `from_rank`  TINYINT UNSIGNED NOT NULL,
  `to_rank`    TINYINT UNSIGNED NOT NULL,
  `old_entry`  INT UNSIGNED NOT NULL,
  `new_entry`  INT UNSIGNED NOT NULL,
  `status`     TINYINT UNSIGNED NOT NULL COMMENT '1 upgraded, 2 failed (nothing changed), 3 GM setrank',
  `cost_gold`  INT UNSIGNED NOT NULL DEFAULT 0,
  `materials`  VARCHAR(255) NOT NULL DEFAULT '' COMMENT 'entryxcount;...',
  `note`       VARCHAR(255) NOT NULL DEFAULT '',
  `ts`         INT UNSIGNED NOT NULL COMMENT 'unix time',
  PRIMARY KEY (`id`),
  KEY `idx_guid` (`guid`),
  KEY `idx_ladder` (`ladder`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Legendary Ascension rank-up log';
