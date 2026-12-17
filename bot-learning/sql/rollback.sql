-- bot-learning: rollback (run against the playerbots database, usually acore_playerbots)
-- Stop the worldserver first, otherwise it may write the table again on its next save.
-- This deletes everything the bots learned. Export it first if you want to keep it:
--   mysqldump acore_playerbots playerbots_learning_target > learning-backup.sql

DROP TABLE IF EXISTS `playerbots_learning_target`;
