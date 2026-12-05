-- 11_ahbot_quotas.sql (acore_world) - OPTIONAL. Makes epics (where the mounts live) more common in the auction houses.
-- mod_auctionhousebot percentages must sum to 100 per auction house across the 14 columns; this moves 3 points
-- from green items to purple items (30/2 -> 27/5) and raises the target item count a bit.
-- Result with defaults: 250 items/AH * 5% = ~12 epic (non-trade-good) listings at a time, drawn from ~355 other BoE/no-bind epics
-- + 39 of the 40 mounts (~10% of the epic pool), i.e. ~1 mount listed per auction house at any moment
-- (price spread 66%..134% of the target). Raise percentpurpleitems / maxitems for more.
-- NOTE: Black Qiraji Resonating Crystal is Legendary (orange). percentorangeitems is 0 by default, so it is never
-- AH-listed -> effectively Black-Market-only. That is intentional.
UPDATE `mod_auctionhousebot`
SET `percentgreenitems` = 27, `percentpurpleitems` = 5, `minitems` = 400, `maxitems` = 400
WHERE `auctionhouse` IN (2, 6, 7);   -- 2 Alliance, 6 Horde, 7 Neutral (Booty Bay etc.)
-- sanity check (should return 100 for each row):
-- SELECT auctionhouse, percentgreytradegoods+percentwhitetradegoods+percentgreentradegoods+percentbluetradegoods+percentpurpletradegoods+percentorangetradegoods+percentyellowtradegoods+percentgreyitems+percentwhiteitems+percentgreenitems+percentblueitems+percentpurpleitems+percentorangeitems+percentyellowitems AS total FROM mod_auctionhousebot;
