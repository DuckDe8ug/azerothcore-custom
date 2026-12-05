-- 10_ahbot_rare_mounts.sql  (acore_world)
-- Makes the 40 curated rare mounts eligible for mod-ah-bot. Re-runnable (idempotent).
-- Why each step is needed (verified against azerothcore/mod-ah-bot src/AuctionHouseBotConfig.cpp InitializeBins):
--   1) bot skips items whose SellPrice == 0 (UseBuyPriceForSeller=0) -> give mounts a SellPrice
--   2) bot skips BoP items unless AuctionHouseBot.Bind_When_Picked_Up=1 (which would also dump ~3,700 BoP raid epics)
--      -> flip the BoP mounts to BoE (Bonding 2) so the default bind filters pass
--   3) with Other_Items=0 / Vendor_Items=0 an item must appear in some *_loot_template -> put them in an UNUSED
--      reference_loot_template entry (990001). Nothing references it, so no creature drops them. The core logs one
--      harmless "reference_loot_template entry 990001 isn't used" line at startup.
--   4) remove them from mod_auctionhousebot_disabled_items (z_filter_disabled_and_trash.sql matches names like %brew%)
-- IMPORTANT: re-run this file after any AzerothCore / mod-individual-progression SQL update that touches item_template
-- (MIP rewrites price/quality of several vanilla mounts, e.g. 13335, 19902, 21176).

-- 1+2) price (SellPrice = target AH buyout / mean AH-bot quality multiplier) and BoP -> BoE
UPDATE `item_template` SET `SellPrice` = 44117647, `bonding` = 2 WHERE `entry` = 50818; -- Invincible's Reins (target ~150,000g)
UPDATE `item_template` SET `SellPrice` = 35294118, `bonding` = 2 WHERE `entry` = 32458; -- Ashes of Al'ar (target ~120,000g)
UPDATE `item_template` SET `SellPrice` = 29411765, `bonding` = 2 WHERE `entry` = 45693; -- Mimiron's Head (target ~100,000g)
UPDATE `item_template` SET `SellPrice` = 20454545, `bonding` = 2 WHERE `entry` = 21176; -- Black Qiraji Resonating Crystal (target ~90,000g)
UPDATE `item_template` SET `SellPrice` = 17647059, `bonding` = 2 WHERE `entry` = 49636; -- Reins of the Onyxian Drake (target ~60,000g)
UPDATE `item_template` SET `SellPrice` = 16176471, `bonding` = 2 WHERE `entry` = 44168; -- Reins of the Time-Lost Proto-Drake (target ~55,000g)
UPDATE `item_template` SET `SellPrice` = 16176471, `bonding` = 2 WHERE `entry` = 44175; -- Reins of the Plagued Proto-Drake (target ~55,000g)
UPDATE `item_template` SET `SellPrice` = 14705882, `bonding` = 2 WHERE `entry` = 13335; -- Deathcharger's Reins (target ~50,000g)
UPDATE `item_template` SET `SellPrice` = 13235294, `bonding` = 2 WHERE `entry` = 19902; -- Swift Zulian Tiger (target ~45,000g)
UPDATE `item_template` SET `SellPrice` = 13235294, `bonding` = 2 WHERE `entry` = 19872; -- Swift Razzashi Raptor (target ~45,000g)
UPDATE `item_template` SET `SellPrice` = 11764706, `bonding` = 2 WHERE `entry` = 32768; -- Reins of the Raven Lord (target ~40,000g)
UPDATE `item_template` SET `SellPrice` = 11764706, `bonding` = 2 WHERE `entry` = 30480; -- Fiery Warhorse's Reins (target ~40,000g)
UPDATE `item_template` SET `SellPrice` = 10294118 WHERE `entry` = 49286; -- X-51 Nether-Rocket X-TREME (target ~35,000g)
UPDATE `item_template` SET `SellPrice` = 11764706, `bonding` = 2 WHERE `entry` = 45801; -- Reins of the Ironbound Proto-Drake (target ~40,000g)
UPDATE `item_template` SET `SellPrice` = 9411765, `bonding` = 2 WHERE `entry` = 45802; -- Reins of the Rusted Proto-Drake (target ~32,000g)
UPDATE `item_template` SET `SellPrice` = 8235294, `bonding` = 2 WHERE `entry` = 43986; -- Reins of the Black Drake (target ~28,000g)
UPDATE `item_template` SET `SellPrice` = 7352941, `bonding` = 2 WHERE `entry` = 43954; -- Reins of the Twilight Drake (target ~25,000g)
UPDATE `item_template` SET `SellPrice` = 6470588, `bonding` = 2 WHERE `entry` = 43952; -- Reins of the Azure Drake (target ~22,000g)
UPDATE `item_template` SET `SellPrice` = 6470588, `bonding` = 2 WHERE `entry` = 43953; -- Reins of the Blue Drake (target ~22,000g)
UPDATE `item_template` SET `SellPrice` = 6470588, `bonding` = 2 WHERE `entry` = 44160; -- Reins of the Red Proto-Drake (target ~22,000g)
UPDATE `item_template` SET `SellPrice` = 6470588, `bonding` = 2 WHERE `entry` = 44151; -- Reins of the Blue Proto-Drake (target ~22,000g)
UPDATE `item_template` SET `SellPrice` = 6470588, `bonding` = 2 WHERE `entry` = 44164; -- Reins of the Black Proto-Drake (target ~22,000g)
UPDATE `item_template` SET `SellPrice` = 5294118, `bonding` = 2 WHERE `entry` = 44178; -- Reins of the Albino Drake (target ~18,000g)
UPDATE `item_template` SET `SellPrice` = 4705882 WHERE `entry` = 49284; -- Reins of the Swift Spectral Tiger (target ~16,000g)
UPDATE `item_template` SET `SellPrice` = 4705882 WHERE `entry` = 49290; -- Magic Rooster Egg (target ~16,000g)
UPDATE `item_template` SET `SellPrice` = 4117647 WHERE `entry` = 54068; -- Wooly White Rhino (target ~14,000g)
UPDATE `item_template` SET `SellPrice` = 5294118 WHERE `entry` = 54069; -- Blazing Hippogryph (target ~18,000g)
UPDATE `item_template` SET `SellPrice` = 5294118, `bonding` = 2 WHERE `entry` = 54811; -- Celestial Steed (target ~18,000g)
UPDATE `item_template` SET `SellPrice` = 4411765, `bonding` = 2 WHERE `entry` = 54860; -- X-53 Touring Rocket (target ~15,000g)
UPDATE `item_template` SET `SellPrice` = 5294118, `bonding` = 2 WHERE `entry` = 30609; -- Swift Nether Drake (target ~18,000g)
UPDATE `item_template` SET `SellPrice` = 5294118, `bonding` = 2 WHERE `entry` = 46708; -- Deadly Gladiator's Frost Wyrm (target ~18,000g)
UPDATE `item_template` SET `SellPrice` = 2666667 WHERE `entry` = 49283; -- Reins of the Spectral Tiger (target ~4,000g)
UPDATE `item_template` SET `SellPrice` = 1470588 WHERE `entry` = 49282; -- Big Battle Bear (target ~5,000g)
UPDATE `item_template` SET `SellPrice` = 1470588, `bonding` = 2 WHERE `entry` = 37719; -- Swift Zhevra (target ~5,000g)
UPDATE `item_template` SET `SellPrice` = 1764706, `bonding` = 2 WHERE `entry` = 50250; -- Big Love Rocket (target ~6,000g)
UPDATE `item_template` SET `SellPrice` = 1764706, `bonding` = 2 WHERE `entry` = 33809; -- Amani War Bear (target ~6,000g)
UPDATE `item_template` SET `SellPrice` = 1764706, `bonding` = 2 WHERE `entry` = 37012; -- The Horseman's Reins (target ~6,000g)
UPDATE `item_template` SET `SellPrice` = 2666667, `bonding` = 2 WHERE `entry` = 46109; -- Sea Turtle (target ~4,000g)
UPDATE `item_template` SET `SellPrice` = 1176471 WHERE `entry` = 41508; -- Mechano-hog (target ~4,000g)
UPDATE `item_template` SET `SellPrice` = 1176471 WHERE `entry` = 44413; -- Mekgineer's Chopper (target ~4,000g)

-- 3) pool injection
DELETE FROM `reference_loot_template` WHERE `Entry` = 990001;
INSERT INTO `reference_loot_template` (`Entry`,`Item`,`Reference`,`Chance`,`QuestRequired`,`LootMode`,`GroupId`,`MinCount`,`MaxCount`,`Comment`) VALUES
(990001,50818,0,0,0,1,1,1,1,'AHBot rare mount pool: Invincibles Reins'),
(990001,32458,0,0,0,1,1,1,1,'AHBot rare mount pool: Ashes of Alar'),
(990001,45693,0,0,0,1,1,1,1,'AHBot rare mount pool: Mimirons Head'),
(990001,21176,0,0,0,1,1,1,1,'AHBot rare mount pool: Black Qiraji Resonating Crystal'),
(990001,49636,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Onyxian Drake'),
(990001,44168,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Time-Lost Proto-Drake'),
(990001,44175,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Plagued Proto-Drake'),
(990001,13335,0,0,0,1,1,1,1,'AHBot rare mount pool: Deathchargers Reins'),
(990001,19902,0,0,0,1,1,1,1,'AHBot rare mount pool: Swift Zulian Tiger'),
(990001,19872,0,0,0,1,1,1,1,'AHBot rare mount pool: Swift Razzashi Raptor'),
(990001,32768,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Raven Lord'),
(990001,30480,0,0,0,1,1,1,1,'AHBot rare mount pool: Fiery Warhorses Reins'),
(990001,49286,0,0,0,1,1,1,1,'AHBot rare mount pool: X-51 Nether-Rocket X-TREME'),
(990001,45801,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Ironbound Proto-Drake'),
(990001,45802,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Rusted Proto-Drake'),
(990001,43986,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Black Drake'),
(990001,43954,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Twilight Drake'),
(990001,43952,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Azure Drake'),
(990001,43953,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Blue Drake'),
(990001,44160,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Red Proto-Drake'),
(990001,44151,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Blue Proto-Drake'),
(990001,44164,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Black Proto-Drake'),
(990001,44178,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Albino Drake'),
(990001,49284,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Swift Spectral Tiger'),
(990001,49290,0,0,0,1,1,1,1,'AHBot rare mount pool: Magic Rooster Egg'),
(990001,54068,0,0,0,1,1,1,1,'AHBot rare mount pool: Wooly White Rhino'),
(990001,54069,0,0,0,1,1,1,1,'AHBot rare mount pool: Blazing Hippogryph'),
(990001,54811,0,0,0,1,1,1,1,'AHBot rare mount pool: Celestial Steed'),
(990001,54860,0,0,0,1,1,1,1,'AHBot rare mount pool: X-53 Touring Rocket'),
(990001,30609,0,0,0,1,1,1,1,'AHBot rare mount pool: Swift Nether Drake'),
(990001,46708,0,0,0,1,1,1,1,'AHBot rare mount pool: Deadly Gladiators Frost Wyrm'),
(990001,49283,0,0,0,1,1,1,1,'AHBot rare mount pool: Reins of the Spectral Tiger'),
(990001,49282,0,0,0,1,1,1,1,'AHBot rare mount pool: Big Battle Bear'),
(990001,37719,0,0,0,1,1,1,1,'AHBot rare mount pool: Swift Zhevra'),
(990001,50250,0,0,0,1,1,1,1,'AHBot rare mount pool: Big Love Rocket'),
(990001,33809,0,0,0,1,1,1,1,'AHBot rare mount pool: Amani War Bear'),
(990001,37012,0,0,0,1,1,1,1,'AHBot rare mount pool: The Horsemans Reins'),
(990001,46109,0,0,0,1,1,1,1,'AHBot rare mount pool: Sea Turtle'),
(990001,41508,0,0,0,1,1,1,1,'AHBot rare mount pool: Mechano-hog'),
(990001,44413,0,0,0,1,1,1,1,'AHBot rare mount pool: Mekgineers Chopper');

-- 4) un-blacklist (table exists only if mod-ah-bot SQL was imported)
DELETE FROM `mod_auctionhousebot_disabled_items` WHERE `item` IN (50818,32458,45693,21176,49636,44168,44175,13335,19902,19872,32768,30480,49286,45801,45802,43986,43954,43952,43953,44160,44151,44164,44178,49284,49290,54068,54069,54811,54860,30609,46708,49283,49282,37719,50250,33809,37012,46109,41508,44413);
