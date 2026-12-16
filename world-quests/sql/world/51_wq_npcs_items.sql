-- 51_wq_npcs_items.sql (world DB).
-- IDs: item 99100, creatures 900020 (clerk), 900021 (fence), 900050-900059 (emissary credit dummies, never spawned),
-- gameobject_template 900020 (board), npc_text 900020-900022.

-- ---------------------------------------------------------------- Black Market Mark (currency for the Black Market Fence)
DELETE FROM item_template WHERE entry = 99100;
INSERT INTO item_template (entry, class, subclass, SoundOverrideSubclass, name, displayid, Quality, Flags, BuyCount, BuyPrice, SellPrice, InventoryType, ItemLevel, RequiredLevel, maxcount, stackable, bonding, description, Material, ScriptName, VerifiedBuild) VALUES
(99100, 12, 0, -1, 'Black Market Mark', 33022, 3, 0, 1, 0, 0, 0, 60, 0, 0, 1000, 1, 'Earned from world quests. The Black Market Fence takes them, no questions asked.', 4, '', 12340);
DELETE FROM item_dbc WHERE ID = 99100;
INSERT INTO item_dbc (ID, ClassID, SubclassID, Sound_Override_Subclassid, Material, DisplayInfoID, InventoryType, SheatheType) VALUES
(99100, 12, 0, -1, 4, 33022, 0, 0);

-- ---------------------------------------------------------------- creatures
DELETE FROM creature_template       WHERE entry IN (900020, 900021) OR entry BETWEEN 900050 AND 900059;
DELETE FROM creature_template_model WHERE CreatureID IN (900020, 900021) OR CreatureID BETWEEN 900050 AND 900059;
INSERT INTO creature_template (entry, name, subname, IconName, gossip_menu_id, minlevel, maxlevel, faction, npcflag, speed_walk, speed_run, unit_class, unit_flags, type, HealthModifier, DamageModifier, BaseAttackTime, RegenHealth, flags_extra, AIName, ScriptName, VerifiedBuild) VALUES
(900020, 'Bounty Board Clerk', 'World Quests', 'Speak', 0, 70, 70, 35, 3, 1, 1.14286, 1, 768, 7, 1, 1, 2000, 1, 2, '', 'npc_wq_bounty_clerk', 12340),
(900021, 'Black Market Fence', 'Marks Accepted', 'Speak', 0, 70, 70, 35, 1, 1, 1.14286, 1, 768, 7, 1, 1, 2000, 1, 2, '', 'npc_wq_blackmarket_fence', 12340),
(900050, 'World Quest Credit: Eastern Kingdoms', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340),
(900051, 'World Quest Credit: Kalimdor', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340),
(900052, 'World Quest Credit: Western Outland', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340),
(900053, 'World Quest Credit: Eastern Outland', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340),
(900054, 'World Quest Credit: Southern Northrend', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340),
(900055, 'World Quest Credit: Northern Northrend', '', '', 0, 1, 1, 35, 0, 1, 1, 1, 33555200, 10, 1, 1, 2000, 1, 130, '', '', 12340);
INSERT INTO creature_template_model (CreatureID, Idx, CreatureDisplayID, DisplayScale, Probability, VerifiedBuild) VALUES
(900020, 0, 4998, 1, 1, 12340),   -- human in plain clothes (model of Grimand Elmore)
(900021, 0, 10754, 1, 1, 12340),  -- goblin (model of Auctioneer Kresky)
(900050, 0, 11686, 1, 1, 12340), (900051, 0, 11686, 1, 1, 12340), (900052, 0, 11686, 1, 1, 12340),
(900053, 0, 11686, 1, 1, 12340), (900054, 0, 11686, 1, 1, 12340), (900055, 0, 11686, 1, 1, 12340); -- invisible trigger model

-- ---------------------------------------------------------------- Bounty Board (quest giver game object, same model as the "Wanted" boards)
DELETE FROM gameobject_template WHERE entry = 900020;
INSERT INTO gameobject_template (entry, type, displayId, name, IconName, castBarCaption, unk1, size, Data0, Data1, Data2, Data3, AIName, ScriptName, VerifiedBuild) VALUES
(900020, 2, 2491, 'Bounty Board', '', '', '', 1, 0, 0, 3, 0, '', '', 12340);

-- ---------------------------------------------------------------- gossip texts
DELETE FROM npc_text WHERE ID BETWEEN 900020 AND 900022;
INSERT INTO npc_text (ID, text0_0, text0_1, Probability0) VALUES
(900020, 'Fresh bounties every day, $n. Rares, raiders, supplies and towns that need defending - pick one and get paid as soon as the job is done.$B$BThis week''s Emissary pays extra for four jobs in one region.', 'Fresh bounties every day, $n. Rares, raiders, supplies and towns that need defending - pick one and get paid as soon as the job is done.$B$BThis week''s Emissary pays extra for four jobs in one region.', 1),
(900021, 'Marks, $c. Not gold - gold leaves a trail. Bring me Black Market Marks from the bounty boards and I''ll let you have a few things the auctioneer never sees.$B$BNew stock every week. Delivery by mail.', 'Marks, $c. Not gold - gold leaves a trail. Bring me Black Market Marks from the bounty boards and I''ll let you have a few things the auctioneer never sees.$B$BNew stock every week. Delivery by mail.', 1),
(900022, 'Nothing for sale right now. Come back after the weekly reset.', 'Nothing for sale right now. Come back after the weekly reset.', 1);
