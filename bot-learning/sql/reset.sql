-- bot-learning: forget what was learned but keep the table.
-- Stop the worldserver first (it keeps the table in memory and would save it back).
TRUNCATE TABLE `playerbots_learning_target`;
