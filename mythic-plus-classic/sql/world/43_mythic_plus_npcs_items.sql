-- mod-mythic-plus-classic : keystone item, Keystone Keeper NPC, affix helper NPCs
-- Import into acore_world. IDs: items 99000 (keystone) and 99001 (upgrade shard), creatures 900010-900012, npc_text 900010.

-- ---------------------------------------------------------------- Mythic Keystone (token; the real key lives in characters.mythic_plus_keystone)
DELETE FROM `item_template` WHERE `entry` = 99000;
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`, `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `ItemLevel`, `RequiredLevel`, `maxcount`, `stackable`, `bonding`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellcooldown_1`, `spellcategorycooldown_1`, `description`, `Material`, `ScriptName`, `VerifiedBuild`) VALUES
(99000, 15, 0, -1, 'Mythic Keystone', 24687, 4, 0, 1, 0, 0, 0, 60, 0, 1, 1, 1, 36177, 0, 0, -1, -1, 'Use it inside the matching dungeon to start the key. .mplus key shows dungeon, level and affixes.', 4, 'item_mythic_keystone', 12340);
DELETE FROM `item_dbc` WHERE `ID` = 99000;
INSERT INTO `item_dbc` (`ID`, `ClassID`, `SubclassID`, `Sound_Override_Subclassid`, `Material`, `DisplayInfoID`, `InventoryType`, `SheatheType`) VALUES
(99000, 15, 0, -1, 4, 24687, 0, 0);

-- ---------------------------------------------------------------- Mythic Upgrade Shard (soulbound currency for Keystone Keeper upgrades)
-- One per finished Mythic+ dungeon or raid for every human player inside. Soulbound (bonding 1) so it cannot be traded
-- or mailed to another character. Not usable on its own: the Keystone Keeper's "Upgrade a weapon or armor piece" uses it.
DELETE FROM `item_template` WHERE `entry` = 99001;
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`, `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `ItemLevel`, `RequiredLevel`, `maxcount`, `stackable`, `bonding`, `description`, `Material`, `VerifiedBuild`) VALUES
(99001, 15, 0, -1, 'Mythic Upgrade Shard', 37755, 4, 0, 1, 0, 0, 0, 60, 0, 0, 200, 1, 'Bring it to the Keystone Keeper to give one weapon or armor piece a random stat upgrade.', 2, 12340);
DELETE FROM `item_dbc` WHERE `ID` = 99001;
INSERT INTO `item_dbc` (`ID`, `ClassID`, `SubclassID`, `Sound_Override_Subclassid`, `Material`, `DisplayInfoID`, `InventoryType`, `SheatheType`) VALUES
(99001, 15, 0, -1, 2, 37755, 0, 0);

-- ---------------------------------------------------------------- creatures
DELETE FROM `creature_template`       WHERE `entry`      IN (900010, 900011, 900012);
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (900010, 900011, 900012);
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `IconName`, `gossip_menu_id`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `rank`, `unit_class`, `unit_flags`, `type`, `HealthModifier`, `DamageModifier`, `BaseAttackTime`, `RegenHealth`, `flags_extra`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
-- Keystone Keeper: friendly, unattackable, gossip-driven (spawn him with .npc add 900010 or 44_ spawn examples)
(900010, 'Keystone Keeper', 'Mythic+', 'Speak', 0, 60, 60, 35, 1, 1, 1.14286, 0, 1, 768, 7, 1, 1, 2000, 1, 2, '', 'npc_mythic_keystone_keeper', 12340),
-- Sanguine Ichor: harmless marker pool; the module does the healing / damage
(900011, 'Sanguine Ichor', '', '', 0, 60, 60, 35, 0, 0, 0, 0, 1, 33555202, 10, 1, 0, 2000, 0, 2, '', '', 12340),
-- Explosive Orb: hostile, rooted, does not melee; must be killed before its fuse ends
(900012, 'Explosive Orb', '', '', 0, 60, 60, 14, 0, 0, 0, 0, 1, 0, 10, 0.4, 0, 60000, 0, 0, '', '', 12340);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(900010, 0, 2719, 1, 1, 12340),   -- Anachronos (bronze dragonflight)
(900011, 0, 11138, 0.6, 1, 12340), -- crimson ooze puddle
(900012, 0, 277, 1.5, 1, 12340);   -- proximity bomb / orb

DELETE FROM `npc_text` WHERE `ID` = 900010;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`) VALUES
(900010, 'Time bends for those who race it, $n.$B$BTake a keystone, enter its dungeon and start the timer. Finish in time and your key grows stronger, and so does the loot.', 'Time bends for those who race it, $n.$B$BTake a keystone, enter its dungeon and start the timer. Finish in time and your key grows stronger, and so does the loot.', 1);
