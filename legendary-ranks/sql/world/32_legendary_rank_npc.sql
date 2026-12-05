-- 32_legendary_rank_npc.sql  -> import into acore_world (idempotent)
-- NPC 900002 "Keeper of Legends" (Legendary Ascension), gossip only, neutral (faction 35), level 80.
-- Model: the bronze dragonflight gnome look Chromie uses (display 10008) - an agent of the timeways who "re-tunes"
-- legendaries to the era you are in. Only columns present in every recent creature_template layout are used.
DELETE FROM `creature_template`       WHERE `entry` = 900002;
DELETE FROM `creature_template_model` WHERE `CreatureID` = 900002;
INSERT INTO `creature_template`
  (`entry`, `name`, `subname`, `IconName`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`,
   `unit_class`, `unit_flags`, `type`, `flags_extra`, `RegenHealth`, `AIName`, `ScriptName`)
VALUES
  (900002, 'Keeper of Legends', 'Legendary Ascension', 'Speak', 80, 80, 35, 1, 1, 1.14286,
   1, 768, 7, 2, 1, '', '');
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
VALUES (900002, 0, 10008, 1, 1);

DELETE FROM `npc_text` WHERE `ID` IN (900002, 900003);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`) VALUES
(900002,
 'Every age has its weapons, $n, and every legend fades when a new age dawns. Not these. Bring me a legendary and proof of what you have conquered, and I will tune it to the age you stand in.',
 'Every age has its weapons, $n, and every legend fades when a new age dawns. Not these. Bring me a legendary and proof of what you have conquered, and I will tune it to the age you stand in.', 1),
(900003,
 'Each legendary climbs a ladder of ranks. A rank opens when you have defeated the foe that ends an age - Prince Malchezaar, Kael''thas, Illidan, Kil''jaeden, Kel''Thuzad, Yogg-Saron, Anub''arak, the Lich King, Halion - and it costs gold and the materials of that age.$B$BAscending replaces your weapon with a stronger copy of itself. It keeps its enchantment and its gems, and it stays bound to you. Bring it equipped or in your bags, not in the bank, and keep one bag slot free.',
 'Each legendary climbs a ladder of ranks. A rank opens when you have defeated the foe that ends an age - Prince Malchezaar, Kael''thas, Illidan, Kil''jaeden, Kel''Thuzad, Yogg-Saron, Anub''arak, the Lich King, Halion - and it costs gold and the materials of that age.$B$BAscending replaces your weapon with a stronger copy of itself. It keeps its enchantment and its gems, and it stays bound to you. Bring it equipped or in your bags, not in the bank, and keep one bag slot free.', 1);
