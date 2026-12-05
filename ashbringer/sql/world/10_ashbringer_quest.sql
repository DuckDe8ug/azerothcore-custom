-- =============================================================================
-- Ashbringer purification quest for AzerothCore 3.3.5a
-- Idempotent: safe to re-run. Does not change item stats (see 11_ashbringer_stats.sql).
-- =============================================================================
-- Config: edit these, then import. Switching the NPC is the same file re-run
-- after changing @NPC_ENTRY (or the one-block SQL in README.md).
-- =============================================================================

-- Quest ID in the custom 9100xx range (stock AC quest IDs top out around 26034).
SET @QUEST_ID        := 910001;

-- Who holds the quest. Default: 1855, the exile Tirion Fordring at Throndroril
-- River in Eastern Plaguelands. Why this one, and the alternatives: README.md.
SET @NPC_ENTRY       := 1855;

SET @CORRUPTED_ITEM  := 22691;   -- Corrupted Ashbringer (consumed)
SET @ASHBRINGER_ITEM := 13262;   -- Ashbringer (the orange legendary)

-- Who can accept the quest (quest_template_addon.AllowableClasses). 0 = any class.
-- Recommended default: 35 = Warrior (1) + Paladin (2) + Death Knight (32).
-- Those are the classes that can wield a 2H sword. The original lore is paladin
-- (Alexandros, Tirion), but the Corrupted Ashbringer already drops for and can
-- be used by warriors, and Darion Mograine (a death knight) wielded it too.
-- Paladin-only (strict lore):  SET @QUEST_CLASSES := 2;
-- Any class (collector / "I looted it on a priest"):  SET @QUEST_CLASSES := 0;
SET @QUEST_CLASSES   := 35;


-- ---------------------------------------------------------------------------
-- Quest: The Purification of Ashbringer
-- ---------------------------------------------------------------------------
DELETE FROM `quest_template` WHERE `ID` = @QUEST_ID;
INSERT INTO `quest_template` (
  `ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`,
  `RewardXPDifficulty`, `Flags`,
  `RewardItem1`, `RewardAmount1`,
  `POIContinent`, `POIx`, `POIy`,
  `AllowableRaces`,
  `LogTitle`, `LogDescription`, `QuestDescription`,
  `AreaDescription`, `QuestCompletionLog`,
  `RequiredItemId1`, `RequiredItemCount1`,
  `VerifiedBuild`
) VALUES (
  @QUEST_ID,
  2,          -- enabled, normal objectives
  60,         -- quest level: matches Naxx 40 / RequiredLevel of both blades
  60,         -- min level (Corrupted Ashbringer requires 60)
  139,        -- Eastern Plaguelands
  7,          -- XP difficulty (a token amount at 60; nothing meaningful at 80)
  0,          -- not shareable (unique legendary)
  @ASHBRINGER_ITEM, 1,
  0, 2672.04, -2478.26,   -- map ping at Tirion 1855 (EK). Harmless if you switch NPC.
  0,          -- all races
  'The Purification of Ashbringer',
  'Bring the Corrupted Ashbringer to Tirion Fordring at Throndroril River in the Eastern Plaguelands.',
  'I felt it before I saw it, $N. That blade you carry is a wound in the Light itself.$B$BAlexandros Mograine — the Ashbringer — poured his life and his faith into this sword. When he was betrayed, the blade was broken in spirit, and it has whispered with his anguish ever since. I have heard those whispers on the wind from Naxxramas. I know whose hand first held it, and I know what it was meant to be.$B$BThe Light has not abandoned this weapon. Mograine\'s spirit still clings to it, waiting to be redeemed — as my own family once waited.$B$BBring me the Corrupted Ashbringer. Together we shall call upon the Light, and we shall wash the shadow from the steel. What was profaned shall be made holy once more.',
  '',
  'Return to Tirion Fordring at Throndroril River in the Eastern Plaguelands.',
  @CORRUPTED_ITEM, 1,
  0
);

DELETE FROM `quest_template_addon` WHERE `ID` = @QUEST_ID;
INSERT INTO `quest_template_addon` (
  `ID`, `MaxLevel`, `AllowableClasses`, `SourceSpellID`,
  `PrevQuestID`, `NextQuestID`, `ExclusiveGroup`, `BreadcrumbForQuestId`,
  `RewardMailTemplateID`, `RewardMailDelay`,
  `RequiredSkillID`, `RequiredSkillPoints`,
  `RequiredMinRepFaction`, `RequiredMaxRepFaction`,
  `RequiredMinRepValue`, `RequiredMaxRepValue`,
  `ProvidedItemCount`, `SpecialFlags`
) VALUES (
  @QUEST_ID, 0, @QUEST_CLASSES, 0,
  0, 0, 0, 0,
  0, 0,
  0, 0,
  0, 0,
  0, 0,
  0, 0          -- SpecialFlags 0: not repeatable
);

DELETE FROM `quest_request_items` WHERE `ID` = @QUEST_ID;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
VALUES (
  @QUEST_ID, 1, 1,
  'You have brought it. I can feel Alexandros even now... a faint warmth beneath all that corruption. Give me the blade, $N, and stand with me in the Light.',
  0
);

DELETE FROM `quest_offer_reward` WHERE `ID` = @QUEST_ID;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `Emote2`, `Emote3`, `Emote4`, `EmoteDelay1`, `EmoteDelay2`, `EmoteDelay3`, `EmoteDelay4`, `RewardText`, `VerifiedBuild`)
VALUES (
  @QUEST_ID, 1, 0, 0, 0, 0, 0, 0, 0,
  'The Light hears us.$B$BBegone, shadow. Let the soul of Alexandros Mograine find peace, and let this blade remember the purpose for which it was born.$B$BIt is done. Ashbringer is whole once more — not as an instrument of hatred, but as a weapon of the Light. Wield it with honor, $N. Do not let his sacrifice be forgotten.',
  0
);

DELETE FROM `quest_details` WHERE `ID` = @QUEST_ID;
INSERT INTO `quest_details` (`ID`, `Emote1`, `Emote2`, `Emote3`, `Emote4`, `EmoteDelay1`, `EmoteDelay2`, `EmoteDelay3`, `EmoteDelay4`, `VerifiedBuild`)
VALUES (@QUEST_ID, 1, 0, 0, 0, 0, 0, 0, 0, 0);

-- Only offer the quest if the player is carrying the Corrupted Ashbringer
-- (inventory or equipped; not the bank). Stops a legendary '!' sitting on
-- Tirion for every qualifying character.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 19 AND `SourceEntry` = @QUEST_ID;
INSERT INTO `conditions` (
  `SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
  `ConditionTypeOrReference`, `ConditionTarget`,
  `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
  `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`
) VALUES (
  19, 0, @QUEST_ID, 0, 0,
  2, 0,
  @CORRUPTED_ITEM, 1, 0,
  0, 0, 0, '',
  'The Purification of Ashbringer: show/accept only if the player has Corrupted Ashbringer (22691) in inventory'
);


-- ---------------------------------------------------------------------------
-- Questgiver / ender + npcflag
-- ---------------------------------------------------------------------------
DELETE FROM `creature_queststarter` WHERE `quest` = @QUEST_ID;
DELETE FROM `creature_questender`   WHERE `quest` = @QUEST_ID;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES (@NPC_ENTRY, @QUEST_ID);
INSERT INTO `creature_questender`   (`id`, `quest`) VALUES (@NPC_ENTRY, @QUEST_ID);

-- UNIT_NPC_FLAG_QUESTGIVER = 2. 1855 and 31044 already have it; this is a
-- safety net if you point @NPC_ENTRY at someone who does not.
UPDATE `creature_template` SET `npcflag` = `npcflag` | 2 WHERE `entry` = @NPC_ENTRY;
