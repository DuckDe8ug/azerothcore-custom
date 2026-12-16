-- ROLLBACK (acore_characters). Removes keys, run history and all rolled bonuses (stat enchants stay on items until removed by .mplus clearbonus BEFORE rollback).
DROP TABLE IF EXISTS `mythic_plus_keystone`;
DROP TABLE IF EXISTS `mythic_plus_runs`;
DROP TABLE IF EXISTS `mythic_item_bonus`;
DROP TABLE IF EXISTS `mythic_plus_raid_level`;
