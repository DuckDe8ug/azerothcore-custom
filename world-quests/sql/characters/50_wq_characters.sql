-- 50_wq_characters.sql (characters DB). Safe to re-run.
CREATE TABLE IF NOT EXISTS wq_state (
  k VARCHAR(32) NOT NULL,
  v BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (k)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests key/value state (salt = GM reroll counter)';

CREATE TABLE IF NOT EXISTS wq_reward_log (
  id           INT UNSIGNED NOT NULL AUTO_INCREMENT,
  guid         INT UNSIGNED NOT NULL,
  quest_id     INT UNSIGNED NOT NULL,
  era          TINYINT UNSIGNED NOT NULL DEFAULT 0,
  reward_state TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'progression state used for the material roll',
  extras       VARCHAR(255) NOT NULL DEFAULT '',
  keystone     TINYINT UNSIGNED NOT NULL DEFAULT 0,
  rewarded_at  INT UNSIGNED NOT NULL,
  PRIMARY KEY (id),
  KEY idx_guid (guid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: one row per rewarded world quest / emissary';

CREATE TABLE IF NOT EXISTS wq_fence_purchase (
  guid        INT UNSIGNED NOT NULL,
  week_key    BIGINT UNSIGNED NOT NULL COMMENT 'next weekly reset timestamp at purchase time',
  item_entry  INT UNSIGNED NOT NULL,
  marks       INT UNSIGNED NOT NULL,
  bought_at   INT UNSIGNED NOT NULL,
  PRIMARY KEY (guid, week_key, item_entry)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: Black Market Fence purchases';
