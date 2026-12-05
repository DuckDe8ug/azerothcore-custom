#!/usr/bin/env python3
"""Curated rare-mount list (source of truth) -> data/mounts.csv + SQL.

Row: entry, tier, min_bid_gold (Black Market opening bid), ah_gold (typical AH-bot buyout, centre of range),
     bm_weight (relative chance to be picked by the Black Market), source/notes (hand-written, hedged where unsure).
Everything else (name, quality, bonding, riding skill, level, class/race mask, mount spell, drop sources) is read
from AzerothCore's item_template + loot tables by gen_data.py so it can never drift from the DB.
"""
# tier: S = Mythic, A = Legendary, B = Epic-rare, C = Rare-curio
MOUNTS = [
 # entry, tier, min_bid_g, ah_g, weight, note
 (50818,'S',120000,150000, 1,"ICC: The Lich King (25 heroic). Drops from the Lich King in AC loot tables."),
 (32458,'S', 90000,120000, 1,"Tempest Keep: Kael'thas Sunstrider. Flying (Outland/Northrend only)."),
 (45693,'S', 75000,100000, 1,"Ulduar: Yogg-Saron (0 keepers). Flying (Outland/Northrend only)."),
 (21176,'S', 60000, 90000, 1,"Black Qiraji Resonating Crystal - AQ gate-opening reward (no loot-table source). Ground mount."),
 (49636,'A', 45000, 60000, 2,"Onyxia (WotLK 10/25 version). Flying."),
 (44168,'A', 40000, 55000, 2,"Time-Lost Proto-Drake - Storm Peaks rare spawn (AC loot table: 'Time-Lost Proto Drake'). Flying."),
 (44175,'A', 40000, 55000, 2,"Plagued Proto-Drake - raid achievement reward (not in AC loot tables; confirm source on Wowhead). Flying."),
 (13335,'A', 40000, 50000, 2,"Baron Rivendare (Stratholme). Ground. MIP rewrites price/quality of this item - re-run our SQL after MIP SQL updates."),
 (19902,'A', 35000, 45000, 2,"High Priest Thekal (Zul'Gurub). Ground. MIP gates Zul'Gurub progression."),
 (19872,'A', 35000, 45000, 2,"Bloodlord Mandokir (Zul'Gurub). Ground."),
 (32768,'A', 30000, 40000, 2,"Anzu (Sethekk Halls heroic). Ground mount."),
 (30480,'A', 30000, 40000, 2,"Attumen the Huntsman (Karazhan). Ground."),
 (49286,'A', 25000, 35000, 3,"X-51 Nether-Rocket X-TREME (TCG; this entry is the no-bind variant). Flying."),
 (45801,'A', 30000, 40000, 2,"Ironbound Proto-Drake - Ulduar achievement reward (not in AC loot tables; confirm on Wowhead). Flying."),
 (45802,'B', 25000, 32000, 3,"Rusted Proto-Drake - Ulduar achievement reward (not in AC loot tables; confirm on Wowhead). Flying."),
 (43986,'B', 20000, 28000, 3,"Black Drake - Obsidian Sanctum (3 drakes up); in AC as reference loot. Flying."),
 (43954,'B', 18000, 25000, 3,"Twilight Drake - Sartharion (3D). Flying."),
 (43952,'B', 15000, 22000, 3,"Azure Drake - Eye of Eternity (Malygos), AC gameobject loot. Flying."),
 (43953,'B', 15000, 22000, 3,"Blue Drake - Eye of Eternity (Malygos), AC item loot. Flying."),
 (44160,'B', 15000, 22000, 3,"Red Proto-Drake - achievement reward (not in AC loot tables; confirm on Wowhead). Flying."),
 (44151,'B', 15000, 22000, 3,"Blue Proto-Drake - Skadi the Ruthless (Utgarde Pinnacle heroic). Flying."),
 (44164,'B', 15000, 22000, 3,"Black Proto-Drake - achievement reward (not in AC loot tables; confirm on Wowhead). Flying."),
 (44178,'B', 12000, 18000, 3,"Albino Drake - source not in AC loot tables; confirm on Wowhead. Flying."),
 (49284,'B', 10000, 16000, 4,"Swift Spectral Tiger (TCG). Ground."),
 (49290,'B', 10000, 16000, 4,"Magic Rooster Egg (TCG). Ground."),
 (54068,'B',  9000, 14000, 4,"Wooly White Rhino (TCG, patch 3.3.5). Ground."),
 (54069,'B', 12000, 18000, 4,"Blazing Hippogryph (TCG, patch 3.3.3). Flying (Outland/Northrend)."),
 (54811,'B', 12000, 18000, 4,"Celestial Steed (TCG, patch 3.3.3). Flying."),
 (54860,'B', 10000, 15000, 4,"X-53 Touring Rocket (TCG, patch 3.3.3). Flying, 2 passengers."),
 (30609,'B', 12000, 18000, 3,"Swift Nether Drake - Arena Season 1 reward (removed). Flying. Check 'Arena' progression gating in MIP."),
 (46708,'B', 12000, 18000, 3,"Deadly Gladiator's Frost Wyrm - Arena Season 5 reward (removed). Flying."),
 (49283,'C',  2500,  4000, 5,"Spectral Tiger (TCG). Ground."),
 (49282,'C',  3000,  5000, 5,"Big Battle Bear (TCG). Ground."),
 (37719,'C',  3000,  5000, 5,"Swift Zhevra - promo mount. Ground."),
 (50250,'C',  4000,  6000, 5,"Big Love Rocket (Love is in the Air, patch 3.3.2; wowhead name: X-45 Heartbreaker). Flying."),
 (33809,'C',  4000,  6000, 5,"Amani War Bear - Zul'Aman timed run reward. Ground."),
 (37012,'C',  4000,  6000, 5,"The Horseman's Reins - Headless Horseman (Hallow's End). Ground."),
 (46109,'C',  2500,  4000, 5,"Sea Turtle (Riding Turtle) - fishing drop. Water mount, ground-speed."),
 (41508,'C',  2500,  4000, 4,"Mechano-hog (Horde, Engineering/vendor). Ground."),
 (44413,'C',  2500,  4000, 4,"Mekgineer's Chopper (Alliance). Ground."),
]
