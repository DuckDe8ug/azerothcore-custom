-- bot-learning: install (run against the playerbots database, usually acore_playerbots)
-- The worldserver also runs CREATE TABLE IF NOT EXISTS for this table the first
-- time the feature is enabled, so this script is optional but makes the table
-- visible before the first run.

CREATE TABLE IF NOT EXISTS `playerbots_learning_target` (
  `situation`    TINYINT UNSIGNED NOT NULL COMMENT '0-11 = enemy_bucket*4 + ranged*2 + target_alive',
  `enemy_bucket` TINYINT UNSIGNED NOT NULL COMMENT '0 = 2 enemies, 1 = 3-4, 2 = 5+',
  `ranged`       TINYINT UNSIGNED NOT NULL COMMENT '0 = melee, 1 = ranged/caster',
  `target_alive` TINYINT UNSIGNED NOT NULL COMMENT '0 = current target dead/none, 1 = alive',
  `policy`       TINYINT UNSIGNED NOT NULL COMMENT '0 default rule, 1 lowest health, 2 threat gap, 3 nearest',
  `uses`         INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'scored fights that used this policy here',
  `avg_score`    DOUBLE NOT NULL DEFAULT 0 COMMENT 'running average fight score, higher is better',
  `updated_at`   TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`situation`, `policy`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
