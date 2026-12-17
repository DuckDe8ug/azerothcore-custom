#!/usr/bin/env python3
"""Generates sql/world/41_mythic_plus_dungeons_pool.sql (Classic, Outland, Northrend dungeons and raids) and sql/world/44_mythic_plus_spawn_examples.sql.

Reads AzerothCore's base world dumps (the .sql files in <azerothcore>/data/sql/base/db_world/) - no database needed.
    python3 tools/gen_loot_pool.py /path/to/azerothcore-wotlk

What it does
  * DUNGEONS below defines the Mythic+ dungeons: map, end boss (killing it completes the key), timer and boss list.
  * For every boss it walks creature_loot_template -> reference_loot_template and collects the rare/epic
    weapons and armor (drop chance >= MIN_CHANCE %, required level >= the row's minreq, default MIN_REQ_LEVEL;
    the level 13-50 Classic leveling dungeons use 0 so their own low-level blues are pooled). That list becomes
    world.mythic_plus_loot_pool - the items the end-of-run chest can give, as tiered copies.
  * extra_stat columns: many Classic items keep spell power / attack power / hit / crit in an "Equip:" spell, which
    cannot be scaled. The generator looks those spells up in data/equip_spell_stats.csv (3.3.5 tooltips) and stores
    the value, so 42_mythic_plus_tier_items.sql can add the *scaled difference* as a native 3.3.5 stat (stat_type 45 =
    spell power, 38 = attack power, 31 = hit rating, 32 = crit rating, ...) in stat slots 9/10.
"""
import collections, csv, os, re, sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BT = chr(96)
MIN_CHANCE = 2.0
MIN_REQ_LEVEL = 45
TIERS = 9          # mythic_plus_loot_tiers rows 1..9 (one digit of the tier entry 1000000 + base * 10 + tier)

# ---------------------------------------------------------------------------------------------------------------
# DUNGEONS: one row per Mythic+ "dungeon" (a keystone target) or raid (kind 1, started with the raid level).
#   id, name, map, end boss (0 = complete on the core's "last encounter done" event, for scripted endings),
#   timer s (0 = no timer, raids only), boss entries (Tyrannical + loot pool),
#   kind (0 dungeon, 1 raid), difficulty mask (bit 1<<map difficulty: 1 normal/10N, 2 heroic/25N, 4 10H, 8 25H; 0 any),
#   loot difficulty (0 = creature_template.lootid of the boss, 1/2/3 = lootid of difficulty_entry_1/2/3),
#   bracket (60/70/80), req_ip_state (mod-individual-progression state), min_level, scale_level (0 = keep),
#   chests (gameobject entries whose loot is added, filtered to the item levels of the row's boss loot),
#   minreq (lowest RequiredLevel of a pooled item, default MIN_REQ_LEVEL)
# ID blocks: 1-19 Classic level 60 dungeons, 21-36 Outland normal, 41-56 Outland heroic, 61-76 Northrend normal,
#            81-96 Northrend heroic, 101-109 Classic raids, 111-119 Outland raids, 121-139 Northrend raids,
#            141-169 Classic leveling dungeons (twink brackets 19 / 29 / 39 / 49).
# min_level of a row = the core's own dungeon_access_template.min_level for that map (below it you cannot enter anyway).
# ---------------------------------------------------------------------------------------------------------------
V = dict(kind=0, mask=0, ldiff=0, bracket=60, ip=0, minlvl=0, scale=0, chests=(), minreq=MIN_REQ_LEVEL)
DUNGEONS = [
    dict(V, id=1, name="Blackrock Depths", minlvl=40, map=230, end=9019, timer=2700, bosses=[9025, 9018, 9016, 9017, 9056, 9041, 8983, 9537, 9502, 9499, 9156, 9033, 9938, 8929, 9019]),
    dict(V, id=2, name="Lower Blackrock Spire", minlvl=45, map=229, end=9568, timer=2100, bosses=[9196, 9236, 9237, 10596, 9736, 10220, 10268, 9568]),
    dict(V, id=3, name="Upper Blackrock Spire", minlvl=45, map=229, end=10363, timer=2400, bosses=[9816, 10264, 10509, 10899, 10429, 10430, 10363]),
    dict(V, id=4, name="Stratholme: Main Gate", minlvl=45, map=329, end=10813, timer=2100, bosses=[10393, 10558, 10516, 10808, 10997, 10811, 10813]),
    dict(V, id=5, name="Stratholme: Service Gate", minlvl=45, map=329, end=10440, timer=2100, bosses=[10435, 10436, 10437, 10438, 10439, 10440]),
    dict(V, id=6, name="Scholomance", minlvl=45, map=289, end=1853, timer=2400, bosses=[10506, 10503, 11622, 10433, 10432, 10508, 10901, 10507, 10505, 10504, 1853]),
    dict(V, id=7, name="Dire Maul: East", minlvl=45, map=429, end=11492, timer=1500, bosses=[14327, 13280, 11490, 11492]),
    dict(V, id=8, name="Dire Maul: West", minlvl=45, map=429, end=11486, timer=1800, bosses=[11489, 11488, 11487, 11496, 11486]),
    dict(V, id=9, name="Dire Maul: North", minlvl=45, map=429, end=11501, timer=1500, bosses=[14326, 14322, 14323, 14325, 14324, 11501]),
]
# Classic leveling dungeons (WotLK 3.3.5 creature levels) for twink / leveling Mythic+. They keep their NATIVE creature
# level (scale_level 0) so level 10-19 / 20-29 / 30-39 / 40-49 characters can run them as an alternative to battlegrounds.
# bracket = top of the level band (19 = levels 10-19 ...). min_level = dungeon_access_template.min_level of the map.
# (id, name, map, end boss, timer s, bosses, bracket, min_level)
CLASSIC_LOW = [
    (141, "Ragefire Chasm", 389, 11520, 1200, [11517, 11518, 11519, 11520], 19, 8),
    (142, "Wailing Caverns", 43, 3654, 1800, [3671, 3669, 3670, 3673, 3653, 3674, 5775, 3654], 19, 10),
    (143, "The Deadmines", 36, 639, 1800, [644, 642, 643, 1763, 646, 647, 639, 645], 19, 10),
    (144, "Shadowfang Keep", 33, 4275, 1800, [3914, 3886, 3887, 4278, 4279, 4274, 3927, 4275], 19, 14),
    (145, "Blackfathom Deeps", 48, 4829, 1800, [4887, 4831, 6243, 12902, 12876, 4832, 4830, 4829], 29, 19),
    (146, "The Stockade", 34, 1716, 1200, [1696, 1666, 1717, 1663, 1720, 1716], 29, 15),
    (147, "Gnomeregan", 90, 7800, 2100, [7361, 7079, 6235, 6229, 6228, 7800], 29, 15),
    (148, "Razorfen Kraul", 47, 4421, 1800, [4424, 4428, 4420, 4422, 6168, 4842, 4425, 4421], 29, 17),
    (149, "Scarlet Monastery: Graveyard", 189, 4543, 1200, [3983, 6489, 6490, 6488, 4543], 39, 20),
    (150, "Scarlet Monastery: Library", 189, 6487, 1200, [3974, 6487], 39, 20),
    (151, "Scarlet Monastery: Armory", 189, 3975, 1200, [3975], 39, 20),
    (152, "Scarlet Monastery: Cathedral", 189, 3977, 1500, [4542, 3976, 3977], 39, 20),
    (153, "Razorfen Downs", 129, 7358, 1800, [7355, 7357, 8567, 7354, 7356, 7358], 39, 25),
    (154, "Uldaman", 70, 2748, 2400, [6910, 6906, 6907, 6908, 7228, 7023, 7206, 7291, 4854, 2748], 39, 30),
    (155, "Zul'Farrak", 209, 7267, 2100, [8127, 7272, 7271, 7796, 7275, 7795, 7273, 7797, 10081, 10080, 7267], 49, 35),
    (156, "Maraudon", 349, 12201, 2700, [13282, 12258, 12236, 12225, 12203, 13601, 13596, 12237, 12201], 49, 30),
    (157, "Sunken Temple", 109, 5709, 2400, [8580, 5721, 5720, 5710, 5711, 5719, 5722, 8443, 5713, 5714, 5715, 5712, 5717, 5716, 5709], 49, 35),
]
for did, name, mp, end, timer, bosses, bracket, minlvl in CLASSIC_LOW:
    DUNGEONS.append(dict(V, id=did, name=name, map=mp, end=end, timer=timer, bosses=bosses, bracket=bracket, minlvl=minlvl, scale=0, minreq=0))

# Outland 5-mans: normal = id, heroic = id + 20. Normal mode is raised to level 70 (scale_level) so both are endgame.
TBC5 = [
    (21, "Hellfire Ramparts", 543, 0, 1500, [17306, 17308, 17537, 17536], 8, ()),
    (22, "The Blood Furnace", 542, 17377, 1500, [17381, 17380, 17377], 8, ()),
    (23, "The Shattered Halls", 540, 16808, 2100, [16807, 20923, 16809, 16808], 8, ()),
    (24, "The Slave Pens", 547, 17942, 1500, [17941, 17991, 17942], 8, ()),
    (25, "The Underbog", 546, 17882, 1800, [17770, 18105, 17826, 17882], 8, ()),
    (26, "The Steamvault", 545, 17798, 2100, [17797, 17796, 17798], 8, ()),
    (27, "Mana-Tombs", 557, 18344, 1800, [18341, 18343, 22930, 18344], 8, ()),
    (28, "Auchenai Crypts", 558, 18373, 1500, [18371, 18373], 8, ()),
    (29, "Sethekk Halls", 556, 18473, 1800, [18472, 23035, 18473], 8, ()),
    (30, "Shadow Labyrinth", 555, 18708, 2400, [18731, 18667, 18732, 18708], 8, ()),
    (31, "The Mechanar", 554, 19220, 1800, [19219, 19221, 19220], 8, ()),
    (32, "The Botanica", 553, 17977, 2100, [17976, 17975, 17978, 17980, 17977], 8, ()),
    (33, "The Arcatraz", 552, 20912, 2100, [20870, 20885, 20886, 20912], 8, ()),
    (34, "Old Hillsbrad Foothills", 560, 18096, 2400, [17848, 17862, 18096], 8, ()),
    (35, "The Black Morass", 269, 17881, 1800, [17879, 17880, 17881], 8, ()),
    (36, "Magisters' Terrace", 585, 24664, 2100, [24723, 24744, 24560, 24664], 12, ()),
]
WOTLK5 = [
    (61, "Utgarde Keep", 574, 0, 1800, [23953, 24201, 23954], 13, ()),
    (62, "Utgarde Pinnacle", 575, 26861, 2100, [26668, 26687, 26693, 26861], 13, ()),
    (63, "The Nexus", 576, 26723, 2100, [26731, 26763, 26794, 26723], 13, ()),
    (64, "The Oculus", 578, 27656, 2400, [27654, 27447, 27655, 27656], 13, ()),
    (65, "Halls of Stone", 599, 27978, 2100, [27977, 27975, 27978], 13, ()),
    (66, "Halls of Lightning", 602, 28923, 2100, [28586, 28587, 28546, 28923], 13, ()),
    (67, "Drak'Tharon Keep", 600, 0, 1800, [26630, 26631, 27483, 26632], 13, ()),
    (68, "Azjol-Nerub", 601, 29120, 1500, [28684, 28921, 29120], 13, ()),
    (69, "Ahn'kahet: The Old Kingdom", 619, 29311, 2100, [29309, 29308, 29310, 30258, 29311], 13, ()),
    (70, "Gundrak", 604, 29306, 2100, [29304, 29305, 29932, 29306], 13, ()),
    (71, "The Violet Hold", 608, 31134, 1800, [29315, 29316, 29313, 29266, 29312, 29314, 31134], 13, ()),
    (72, "The Culling of Stratholme", 595, 0, 2400, [26529, 26530, 26532, 26533], 13, (190663, 193597)),
    (73, "Trial of the Champion", 650, 0, 1500, [35451], 15, (195709, 195710, 195323, 195324, 195374, 195375)),
    (74, "The Forge of Souls", 632, 36502, 1500, [36497, 36502], 16, ()),
    (75, "Pit of Saron", 658, 36658, 2100, [36494, 36476, 36658], 16, ()),
    (76, "Halls of Reflection", 668, 0, 1800, [38112, 38113], 16, ()),
]
for did, name, mp, end, timer, bosses, ip, chests in TBC5:
    DUNGEONS.append(dict(V, id=did, name=name, map=mp, end=end, timer=timer, bosses=bosses, mask=1, bracket=70, ip=ip, minlvl=68, scale=70, chests=chests))
    DUNGEONS.append(dict(V, id=did + 20, name=name + " (Heroic)", map=mp, end=end, timer=timer, bosses=bosses, mask=2, ldiff=1, bracket=70, ip=ip, minlvl=70, chests=chests))
for did, name, mp, end, timer, bosses, ip, chests in WOTLK5:
    DUNGEONS.append(dict(V, id=did, name=name, map=mp, end=end, timer=timer, bosses=bosses, mask=1, bracket=80, ip=ip, minlvl=78, scale=80, chests=chests))
    DUNGEONS.append(dict(V, id=did + 20, name=name + " (Heroic)", map=mp, end=end, timer=timer, bosses=bosses, mask=2, ldiff=1, bracket=80, ip=ip, minlvl=80, chests=chests))
R = dict(V, kind=1, mask=1)
DUNGEONS += [
    dict(R, id=101, name="Molten Core", map=409, end=11502, timer=7200, bosses=[12118, 11982, 12259, 12057, 12264, 12056, 11988, 12098, 12018, 11502], ip=0, minlvl=60),
    dict(R, id=102, name="Blackwing Lair", map=469, end=11583, timer=7200, bosses=[12435, 13020, 12017, 11983, 14601, 11981, 14020, 11583], ip=1, minlvl=60),
    dict(R, id=103, name="Zul'Gurub", map=309, end=14834, timer=5400, bosses=[14517, 14507, 14510, 14509, 14515, 11382, 11380, 15114, 14834], ip=3, minlvl=60),
    dict(R, id=104, name="Ruins of Ahn'Qiraj", map=509, end=15339, timer=5400, bosses=[15348, 15341, 15340, 15370, 15369, 15339], ip=4, minlvl=60),
    dict(R, id=105, name="Temple of Ahn'Qiraj", map=531, end=15727, timer=9000, bosses=[15263, 15543, 15544, 15511, 15516, 15510, 15509, 15276, 15275, 15517, 15299, 15727], ip=4, minlvl=60),
    dict(R, id=111, name="Karazhan", map=532, end=15690, timer=10800, bosses=[16152, 15687, 16457, 17521, 17533, 17534, 18168, 15691, 15688, 16524, 15689, 17225, 15690], bracket=70, ip=8, minlvl=70, chests=(185119,)),
    dict(R, id=112, name="Gruul's Lair", map=565, end=19044, timer=3600, bosses=[18831, 19044], bracket=70, ip=8, minlvl=70),
    dict(R, id=113, name="Magtheridon's Lair", map=544, end=17257, timer=1800, bosses=[17257], bracket=70, ip=8, minlvl=70),
    dict(R, id=114, name="Serpentshrine Cavern", map=548, end=21212, timer=10800, bosses=[21216, 21217, 21215, 21214, 21213, 21212], bracket=70, ip=9, minlvl=70),
    dict(R, id=115, name="Tempest Keep", map=550, end=19622, timer=7200, bosses=[19514, 19516, 18805, 19622], bracket=70, ip=9, minlvl=70),
    dict(R, id=116, name="Hyjal Summit", map=534, end=17968, timer=7200, bosses=[17767, 17808, 17888, 17842, 17968], bracket=70, ip=10, minlvl=70),
    dict(R, id=117, name="Black Temple", map=564, end=22917, timer=14400, bosses=[22887, 22898, 22841, 22871, 22948, 23420, 22947, 22949, 22950, 22951, 22952, 22917], bracket=70, ip=10, minlvl=70),
    dict(R, id=118, name="Zul'Aman", map=568, end=23863, timer=7200, bosses=[23574, 23576, 23578, 23577, 24239, 23863], bracket=70, ip=10, minlvl=70),
    dict(R, id=119, name="Sunwell Plateau", map=580, end=25315, timer=10800, bosses=[24892, 24882, 25038, 25166, 25165, 25840, 25315], bracket=70, ip=12, minlvl=70),
]
WOTLKR = [
    (121, "Naxxramas", 533, 15990, 14400, [15956, 15953, 15952, 15954, 15936, 16011, 16061, 16060, 16063, 16064, 16065, 30549, 16028, 15931, 15932, 15928, 15989, 15990], 13, (181366, 193426)),
    (123, "The Obsidian Sanctum", 615, 28860, 3600, [30452, 30451, 30449, 28860], 13, ()),
    (125, "The Eye of Eternity", 616, 28859, 1800, [28859], 13, {0: (193905,), 1: (193967,)}),
    (127, "Ulduar", 603, 33288, 18000, [33113, 33118, 33186, 33293, 32930, 32867, 32927, 32857, 33515, 32845, 32865, 32906, 33350, 33271, 33288, 32871],
        14, (194307, 194308, 194200, 194201, 194312, 194313, 194314, 194315, 194324, 194325, 194326, 194327, 194328, 194329, 194330, 194331, 194789, 194956, 194957, 194958, 195046, 195047, 194821, 194822)),
    (129, "Trial of the Crusader", 649, 34564, 7200, [34797, 34780, 34496, 34497, 34564], 15, (195631, 195632, 195633, 195635)),
    (131, "Icecrown Citadel", 631, 36597, 21600, [36612, 36855, 37813, 36626, 36627, 36678, 37970, 37972, 37973, 37955, 36789, 36853, 36597],
        16, (201872, 201873, 201874, 201875, 202177, 202178, 202179, 202180, 202238, 202239, 202240, 202241, 201959, 202338, 202339, 202340)),
    (133, "The Ruby Sanctum", 724, 39863, 3600, [39751, 39747, 39746, 39863], 17, ()),
]
for did, name, mp, end, timer, bosses, ip, chests in WOTLKR:
    DUNGEONS.append(dict(R, id=did, name=name + " (10)", map=mp, end=end, timer=timer, bosses=bosses, mask=5, ldiff=0, bracket=80, ip=ip, minlvl=80, chests=chests))
    DUNGEONS.append(dict(R, id=did + 1, name=name + " (25)", map=mp, end=end, timer=timer, bosses=bosses, mask=10, ldiff=1, bracket=80, ip=ip, minlvl=80, chests=chests))

# Keystone Keeper spawn examples: one just inside each instance entrance (areatrigger_teleport target, moved 3 yd).
# value = (label, spawnMask for all difficulties of that map)
KEEPER_MAPS = {230: ("Blackrock Depths", 1), 229: ("Blackrock Spire", 1), 329: ("Stratholme", 1), 289: ("Scholomance", 1), 429: ("Dire Maul", 1), 189: ("Scarlet Monastery", 1)}
for d in DUNGEONS:
    if d["map"] not in KEEPER_MAPS:
        m = 1
        if d["bracket"] > 60 and d["kind"] == 0:
            m = 3
        if d["kind"] == 1 and d["bracket"] == 80:
            m = 15 if d["map"] in (649, 631, 724) else 3
        KEEPER_MAPS[d["map"]] = (d["name"].replace(" (Heroic)", "").replace(" (10)", "").replace(" (25)", ""), m)
GUID_BASE, GUID_LAST = 9900101, 9900499


def parse(base, table):
    src = open(os.path.join(base, table + ".sql"), encoding="utf-8", errors="replace").read()
    body = src.split("CREATE TABLE " + BT + table + BT)[1].split(";")[0]
    cols = re.findall(r"^\s+" + BT + r"(\w+)" + BT + " ", body, re.M)
    out = []
    for m in re.finditer("INSERT INTO " + BT + table + BT + " VALUES", src):
        i = m.end()
        while True:
            while src[i] in " \n\r\t":
                i += 1
            assert src[i] == "("
            i += 1
            vals, cur = [], ""
            while True:
                c = src[i]
                if c == "'":
                    i += 1
                    buf = ""
                    while True:
                        c = src[i]
                        if c == "\\":
                            buf += src[i + 1]; i += 2; continue
                        if c == "'":
                            if src[i + 1] == "'":
                                buf += "'"; i += 2; continue
                            i += 1; break
                        buf += c; i += 1
                    cur = buf
                    continue
                if c == ",":
                    vals.append(cur); cur = ""; i += 1; continue
                if c == ")":
                    vals.append(cur); i += 1; break
                cur += c; i += 1
            out.append(dict(zip(cols, vals)))
            if src[i] == ",":
                i += 1; continue
            break
    return out


def sqlstr(s):
    return "'" + s.replace("\\", "\\\\").replace("'", "''") + "'"


def col(*names):
    return ", ".join(BT + n + BT for n in names)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    base = os.path.join(sys.argv[1], "data", "sql", "base", "db_world")
    items = {int(r["entry"]): r for r in parse(base, "item_template")}
    ct = {int(r["entry"]): r for r in parse(base, "creature_template")}
    got = {int(r["entry"]): r for r in parse(base, "gameobject_template")}
    clt, rlt, glt = collections.defaultdict(list), collections.defaultdict(list), collections.defaultdict(list)
    for r in parse(base, "creature_loot_template"):
        clt[int(r["Entry"])].append(r)
    for r in parse(base, "reference_loot_template"):
        rlt[int(r["Entry"])].append(r)
    for r in parse(base, "gameobject_loot_template"):
        glt[int(r["Entry"])].append(r)
    spells = {}
    with open(os.path.join(HERE, "data", "equip_spell_stats.csv")) as f:
        for r in csv.DictReader(f):
            spells.setdefault(int(r["spell_id"]), []).append((int(r["stat_type"]), int(r["value"])))

    def loot(rows, mult=1.0, depth=0):
        out = {}
        for r in rows:
            ch = float(r["Chance"])
            ref = int(r["Reference"])
            if ref and depth < 4:
                for k, v in loot(rlt[ref], mult * (ch / 100 if ch > 0 else 1), depth + 1).items():
                    out[k] = max(out.get(k, 0), v)
            elif not ref:
                it = int(r["Item"])
                out[it] = max(out.get(it, 0), ch * mult if ch > 0 else 100 * mult / max(1, len(rows)))
        return out

    def usable_item(it, ch, minreq=MIN_REQ_LEVEL):
        r = items.get(it)
        if not r or r["class"] not in ("2", "4") or int(r["Quality"]) < 3 or ch < MIN_CHANCE:
            return None
        if int(r["RequiredLevel"]) < minreq or int(r["InventoryType"]) == 0 or int(r["duration"]) > 0:
            return None
        if r["name"].startswith("Monster -") or "TEST" in r["name"].upper():
            return None
        if it > 99999:
            sys.exit("item %d is above 99999 - the tier scheme 1000000 + entry*10 + tier needs base entries <= 99999" % it)
        return r

    ids = set()
    for d in DUNGEONS:
        if isinstance(d["chests"], dict):
            d["chests"] = d["chests"].get(d["ldiff"], ())
        if d["id"] in ids:
            sys.exit("duplicate dungeon id %d" % d["id"])
        ids.add(d["id"])
        for b in d["bosses"] + ([d["end"]] if d["end"] else []):
            if b not in ct:
                sys.exit("creature %d (%s) not found" % (b, d["name"]))
        for g in d["chests"]:
            if g not in got:
                sys.exit("gameobject %d (%s) not found" % (g, d["name"]))

    missing_spells = collections.Counter()
    cols = col("id", "name", "map_id", "end_boss_entry", "timer_sec", "boss_entries", "enabled", "kind", "difficulty_mask", "bracket",
               "req_ip_state", "min_level", "scale_level", "hp_mult", "dmg_mult")
    lines = ["-- GENERATED by tools/gen_loot_pool.py from AzerothCore's base world dump - re-run it instead of editing by hand,",
             "-- or add your own rows in a separate file (ids 200+) so a re-import never touches them.",
             "-- Import into acore_world AFTER 40_mythic_plus_tables.sql (which adds the columns on upgrades). Idempotent.", "",
             "DELETE FROM " + BT + "mythic_plus_dungeons" + BT + " WHERE " + BT + "id" + BT + " < 200;",
             "INSERT INTO " + BT + "mythic_plus_dungeons" + BT + " (" + cols + ") VALUES"]
    rows = []
    for d in DUNGEONS:
        comment = "-- end: " + (ct[d["end"]]["name"] if d["end"] else "last encounter (scripted ending)")
        rows.append(("(%d, %s, %d, %d, %d, '%s', 1, %d, %d, %d, %d, %d, %d, 1, 1)" % (
            d["id"], sqlstr(d["name"]), d["map"], d["end"], d["timer"], ",".join(map(str, d["bosses"])), d["kind"], d["mask"], d["bracket"],
            d["ip"], d["minlvl"], d["scale"]), comment))
    for n, (row, comment) in enumerate(rows):
        lines.append(row + (";" if n == len(rows) - 1 else ",") + " " + comment)
    lines.append("")
    lines.append("DELETE FROM " + BT + "mythic_plus_loot_pool" + BT + " WHERE " + BT + "dungeon_id" + BT + " < 200;")
    lines.append("INSERT INTO " + BT + "mythic_plus_loot_pool" + BT + " (" + col("dungeon_id", "base_entry", "extra1_type", "extra1_value", "extra2_type", "extra2_value", "comment") + ") VALUES")
    vals, total, per, uniq = [], 0, {}, set()
    for d in DUNGEONS:
        pool = {}
        for b in d["bosses"]:
            e = b
            if d["ldiff"]:
                e = int(ct[b]["difficulty_entry_%d" % d["ldiff"]] or 0)
                if not e or e not in ct:
                    continue
            lid = int(ct[e]["lootid"])
            if not lid:
                continue
            for it, ch in loot(clt[lid]).items():
                r = usable_item(it, ch, d["minreq"])
                if r:
                    pool[it] = (r["name"], ct[b]["name"])
        lv = [int(items[i]["ItemLevel"]) for i in pool]
        lo, hi = (min(lv), max(lv)) if lv else (0, 999)
        for g in d["chests"]:
            lid = int(got[g]["Data1"]) if "Data1" in got[g] else int(got[g]["data1"])
            for it, ch in loot(glt[lid]).items():
                r = usable_item(it, ch, d["minreq"])
                if r and lo <= int(r["ItemLevel"]) <= hi:
                    pool[it] = (r["name"], got[g]["name"])
        per[d["name"]] = len(pool)
        for it in sorted(pool):
            r = items[it]
            extra = collections.Counter()
            for k in range(1, 6):
                sid, trig = int(r["spellid_%d" % k]), int(r["spelltrigger_%d" % k])
                if sid and trig == 1:
                    if sid in spells:
                        for t, v in spells[sid]:
                            extra[t] += v
                    else:
                        missing_spells[sid] += 1
            top = extra.most_common(2) + [(0, 0), (0, 0)]
            vals.append("(%d, %d, %d, %d, %d, %d, %s)" % (d["id"], it, top[0][0], top[0][1], top[1][0], top[1][1], sqlstr("%s / %s" % pool[it])))
            total += 1
            uniq.add(it)
    lines.append(",\n".join(vals) + ";")
    out = os.path.join(HERE, "sql", "world", "41_mythic_plus_dungeons_pool.sql")
    open(out, "w").write("\n".join(lines) + "\n")
    print("wrote %s: %d dungeons/raids, %d pool rows, %d distinct base items (x%d tiers = %d tier items), max base entry %d" % (
        out, len(DUNGEONS), total, len(uniq), TIERS, len(uniq) * TIERS, max(uniq)))
    for k, v in per.items():
        print("   %-40s %3d items" % (k, v))
    if missing_spells:
        print("equip spells without a stat mapping (not scaled):", len(missing_spells), "e.g.", list(missing_spells)[:12])

    # spawn examples from areatrigger_teleport
    sp = ["-- GENERATED by tools/gen_loot_pool.py. OPTIONAL: spawns the Keystone Keeper just inside each instance entrance",
          "-- (Classic, Outland and Northrend dungeons and the Mythic+ raids).",
          "-- Import into acore_world. Uses creature guids %d-%d (change GUID_BASE in the generator if they are taken)." % (GUID_BASE, GUID_LAST),
          "-- Alternatively spawn him anywhere yourself with  .npc add 900010  and skip this file.",
          "DELETE FROM " + BT + "creature" + BT + " WHERE " + BT + "id1" + BT + " = 900010 AND " + BT + "guid" + BT + " BETWEEN %d AND %d;" % (GUID_BASE, GUID_LAST)]
    import math
    guid = GUID_BASE
    seen = set()
    # leveling-dungeon Keepers come after the older ones so the guids of the existing spawns do not move
    low_maps = {row[2] for row in CLASSIC_LOW}
    triggers = parse(base, "areatrigger_teleport")
    for r in [t for t in triggers if int(t["target_map"]) not in low_maps] + [t for t in triggers if int(t["target_map"]) in low_maps]:
        mp = int(r["target_map"])
        if mp not in KEEPER_MAPS:
            continue
        x, y, z, o = (float(r["target_position_x"]), float(r["target_position_y"]), float(r["target_position_z"]), float(r["target_orientation"]))
        key = (mp, round(x), round(y))
        if key in seen:
            continue
        seen.add(key)
        label, mask = KEEPER_MAPS[mp]
        x2, y2 = x + 3 * math.cos(o), y + 3 * math.sin(o)
        face = (o + math.pi) % (2 * math.pi)
        sp.append("INSERT INTO " + BT + "creature" + BT + " (" + col("guid", "id1", "map", "spawnMask", "phaseMask", "position_x", "position_y", "position_z", "orientation", "spawntimesecs", "MovementType") + ") VALUES "
                  "(%d, 900010, %d, %d, 1, %.3f, %.3f, %.3f, %.4f, 300, 0); -- %s (%s)" % (guid, mp, mask, x2, y2, z, face, label, r["Name"]))
        guid += 1
        if guid > GUID_LAST:
            sys.exit("too many Keeper spawns for the reserved guid block")
    out2 = os.path.join(HERE, "sql", "world", "44_mythic_plus_spawn_examples.sql")
    open(out2, "w").write("\n".join(sp) + "\n")
    missing = sorted(set(KEEPER_MAPS) - {k[0] for k in seen})
    print("wrote %s: %d spawns; maps without an areatrigger entrance: %s" % (out2, guid - GUID_BASE, missing))


if __name__ == "__main__":
    main()
