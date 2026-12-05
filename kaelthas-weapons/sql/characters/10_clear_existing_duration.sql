-- =============================================================================
-- OPTIONAL. Zero the leftover duration on already-looted copies of these items.
-- Usually unnecessary: after the world SQL is imported and worldserver restarts,
-- Item::LoadFromDB copies item_template.duration (now 0) onto any instance
-- whose duration is non-zero, on the next login.
-- Run against acore_characters only if you want the column cleaned without
-- waiting for every character to log in.
-- Idempotent. Does not change soulbound flags on already-looted unbound copies.
-- =============================================================================
UPDATE `item_instance`
SET `duration` = 0
WHERE `itemEntry` IN (30311, 30312, 30313, 30314, 30316, 30317, 30318, 30319, 30320)
  AND `duration` <> 0;
