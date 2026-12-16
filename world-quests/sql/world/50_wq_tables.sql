-- 50_wq_tables.sql (world DB). mod-world-quests template tables. Safe to re-run (CREATE IF NOT EXISTS).

CREATE TABLE IF NOT EXISTS wq_quest_pool (
  quest_id        INT UNSIGNED NOT NULL COMMENT '911100-911299 (vanilla 911100-911199, Outland 911200-911249, Northrend 911250-911299)',
  enabled         TINYINT UNSIGNED NOT NULL DEFAULT 1,
  era             TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 vanilla, 1 Outland, 2 Northrend',
  zone_id         INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'AreaTable zone id (also the quest log header)',
  zone_name       VARCHAR(64) NOT NULL DEFAULT '',
  zone_group      VARCHAR(16) NOT NULL DEFAULT '' COMMENT 'emissary group (wq_emissary.zone_group)',
  type            VARCHAR(8) NOT NULL DEFAULT 'kill' COMMENT 'kill | camp | collect | defend',
  title           VARCHAR(100) NOT NULL DEFAULT '' COMMENT 'quest title is "World Quest: <title>"',
  objective       TEXT COMMENT 'quest log objective line',
  details         TEXT COMMENT 'quest text shown at the board',
  objective_label VARCHAR(100) NOT NULL DEFAULT '' COMMENT 'camp: counter label, e.g. "Winterfall Furbolgs slain"',
  target_entries  VARCHAR(255) NOT NULL DEFAULT '' COMMENT 'kill: the rare; camp: comma list, the FIRST entry is the counter, the rest credit through the module',
  target_count    INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'camp: kills needed (kill type always 1)',
  item_entry      INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'collect: item to bring',
  item_count      INT UNSIGNED NOT NULL DEFAULT 0,
  event_id        INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'defend: wq_defend_event.event_id',
  min_level       TINYINT UNSIGNED NOT NULL DEFAULT 55,
  reward_gold     INT UNSIGNED NOT NULL DEFAULT 10 COMMENT 'gold (quest_template.RewardMoney)',
  reward_marks    INT UNSIGNED NOT NULL DEFAULT 3 COMMENT 'Black Market Marks (item 99100) as a fixed quest reward',
  keystone_chance FLOAT NOT NULL DEFAULT 4 COMMENT 'percent: new Mythic+ key or +1 level (mod-mythic-plus-classic)',
  reward_group    INT UNSIGNED NOT NULL DEFAULT 1 COMMENT 'wq_reward_pool.reward_group for era materials',
  weight          INT UNSIGNED NOT NULL DEFAULT 100 COMMENT 'rotation weight',
  suggested_group TINYINT UNSIGNED NOT NULL DEFAULT 0,
  comment         VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (quest_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: editable world quest pool';

CREATE TABLE IF NOT EXISTS wq_emissary (
  quest_id        INT UNSIGNED NOT NULL COMMENT '911300-911309',
  enabled         TINYINT UNSIGNED NOT NULL DEFAULT 1,
  era             TINYINT UNSIGNED NOT NULL DEFAULT 0,
  zone_group      VARCHAR(16) NOT NULL DEFAULT '',
  title           VARCHAR(100) NOT NULL DEFAULT '',
  zones_text      VARCHAR(255) NOT NULL DEFAULT '',
  credit_entry    INT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'dummy creature 900050-900059',
  required        INT UNSIGNED NOT NULL DEFAULT 4,
  min_level       TINYINT UNSIGNED NOT NULL DEFAULT 55,
  reward_gold     INT UNSIGNED NOT NULL DEFAULT 60,
  reward_marks    INT UNSIGNED NOT NULL DEFAULT 15,
  keystone_chance FLOAT NOT NULL DEFAULT 100,
  reward_group    INT UNSIGNED NOT NULL DEFAULT 2,
  comment         VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (quest_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: weekly emissary bounties';

CREATE TABLE IF NOT EXISTS wq_reward_pool (
  id              INT UNSIGNED NOT NULL AUTO_INCREMENT,
  reward_group    INT UNSIGNED NOT NULL DEFAULT 1 COMMENT '1 daily, 2 emissary (free to add more)',
  min_ip_state    TINYINT UNSIGNED NOT NULL DEFAULT 0,
  max_ip_state    TINYINT UNSIGNED NOT NULL DEFAULT 18,
  item_entry      INT UNSIGNED NOT NULL,
  count_min       INT UNSIGNED NOT NULL DEFAULT 1,
  count_max       INT UNSIGNED NOT NULL DEFAULT 1,
  chance          FLOAT NOT NULL DEFAULT 100 COMMENT 'percent, rolled per row',
  enabled         TINYINT UNSIGNED NOT NULL DEFAULT 1,
  comment         VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (id),
  KEY idx_group (reward_group)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: extra rewards by progression state';

CREATE TABLE IF NOT EXISTS wq_defend_event (
  event_id        INT UNSIGNED NOT NULL,
  enabled         TINYINT UNSIGNED NOT NULL DEFAULT 1,
  name            VARCHAR(64) NOT NULL DEFAULT '',
  map             INT UNSIGNED NOT NULL DEFAULT 0,
  pos_x           FLOAT NOT NULL DEFAULT 0,
  pos_y           FLOAT NOT NULL DEFAULT 0,
  pos_z           FLOAT NOT NULL DEFAULT 0,
  radius          FLOAT NOT NULL DEFAULT 40 COMMENT 'players inside with the quest start the event and get credit',
  spawn_radius    FLOAT NOT NULL DEFAULT 50 COMMENT 'attackers appear on this ring and run to the centre',
  waves           INT UNSIGNED NOT NULL DEFAULT 3,
  mobs_per_wave   INT UNSIGNED NOT NULL DEFAULT 5,
  mob_entries     VARCHAR(255) NOT NULL DEFAULT '' COMMENT 'comma list of creature entries (existing hostile mobs)',
  wave_interval   INT UNSIGNED NOT NULL DEFAULT 90 COMMENT 'seconds; a cleared wave sends the next one early',
  time_limit      INT UNSIGNED NOT NULL DEFAULT 600,
  cooldown        INT UNSIGNED NOT NULL DEFAULT 300,
  comment         VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (event_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='mod-world-quests: defend-the-town wave events';
