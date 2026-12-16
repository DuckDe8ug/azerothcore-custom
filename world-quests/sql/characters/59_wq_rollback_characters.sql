-- 59_wq_rollback_characters.sql (characters DB).
DROP TABLE IF EXISTS wq_state, wq_reward_log, wq_fence_purchase;
-- Marks already in bags stay as items of entry 99100 (they vanish from the client once item_template 99100 is gone).
