#!/usr/bin/env python3
"""Generates sql/world/41_mythic_plus_dungeons_pool.sql and sql/world/44_mythic_plus_spawn_examples.sql.

Reads AzerothCore's base world dumps (the .sql files in <azerothcore>/data/sql/base/db_world/) - no database needed.
    python3 tools/gen_loot_pool.py /path/to/azerothcore-wotlk

What it does
  * DUNGEONS below defines the Mythic+ dungeons: map, end boss (killing it completes the key), timer and boss list.
  * For every boss it walks creature_loot_template -> reference_loot_template and collects the rare/epic
    weapons and armor (drop chance >= MIN_CHANCE %, required level >= MIN_REQ_LEVEL). That list becomes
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

# id, name, map, end boss entry, timer (s), boss entries (Tyrannical + loot pool)
DUNGEONS = [
    (1, "Blackrock Depths", 230, 9019, 2700, [9025, 9018, 9016, 9017, 9056, 9041, 8983, 9537, 9502, 9499, 9156, 9033, 9938, 8929, 9019]),
    (2, "Lower Blackrock Spire", 229, 9568, 2100, [9196, 9236, 9237, 10596, 9736, 10220, 10268, 9568]),
    (3, "Upper Blackrock Spire", 229, 10363, 2400, [9816, 10264, 10509, 10899, 10429, 10430, 10363]),
    (4, "Stratholme: Main Gate", 329, 10813, 2100, [10393, 10558, 10516, 10808, 10997, 10811, 10813]),
    (5, "Stratholme: Service Gate", 329, 10440, 2100, [10435, 10436, 10437, 10438, 10439, 10440]),
    (6, "Scholomance", 289, 1853, 2400, [10506, 10503, 11622, 10433, 10432, 10508, 10901, 10507, 10505, 10504, 1853]),
    (7, "Dire Maul: East", 429, 11492, 1500, [14327, 13280, 11490, 11492]),
    (8, "Dire Maul: West", 429, 11486, 1800, [11489, 11488, 11487, 11496, 11486]),
    (9, "Dire Maul: North", 429, 11501, 1500, [14326, 14322, 14323, 14325, 14324, 11501]),
]
# Keystone Keeper spawn examples: one per instance entrance (taken from areatrigger_teleport, moved 3 yd forward)
KEEPER_MAPS = {230: "Blackrock Depths", 229: "Blackrock Spire", 329: "Stratholme", 289: "Scholomance", 429: "Dire Maul"}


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


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    base = os.path.join(sys.argv[1], "data", "sql", "base", "db_world")
    items = {int(r["entry"]): r for r in parse(base, "item_template")}
    ct = {int(r["entry"]): r for r in parse(base, "creature_template")}
    clt, rlt = collections.defaultdict(list), collections.defaultdict(list)
    for r in parse(base, "creature_loot_template"):
        clt[int(r["Entry"])].append(r)
    for r in parse(base, "reference_loot_template"):
        rlt[int(r["Entry"])].append(r)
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

    missing_spells = collections.Counter()
    lines = ["-- GENERATED by tools/gen_loot_pool.py from AzerothCore's base world dump - re-run it instead of editing by hand,",
             "-- or add your own rows at the end (they survive if you keep them in a separate file).",
             "-- Import into acore_world. Idempotent.", "",
             "DELETE FROM " + BT + "mythic_plus_dungeons" + BT + ";",
             "INSERT INTO " + BT + "mythic_plus_dungeons" + BT + " (" + BT + "id" + BT + ", " + BT + "name" + BT + ", " + BT + "map_id" + BT + ", " + BT + "end_boss_entry" + BT + ", " + BT + "timer_sec" + BT + ", " + BT + "boss_entries" + BT + ", " + BT + "enabled" + BT + ") VALUES"]
    rows = []
    for did, name, mp, end, timer, bosses in DUNGEONS:
        for b in bosses:
            if b not in ct:
                sys.exit("creature %d (%s) not found" % (b, name))
        rows.append(("(%d, %s, %d, %d, %d, '%s', 1)" % (did, sqlstr(name), mp, end, timer, ",".join(map(str, bosses))), "-- end boss: " + ct[end]["name"]))
    for n, (row, comment) in enumerate(rows):
        lines.append(row + (";" if n == len(rows) - 1 else ",") + " " + comment)
    lines.append("")
    lines.append("DELETE FROM " + BT + "mythic_plus_loot_pool" + BT + ";")
    lines.append("INSERT INTO " + BT + "mythic_plus_loot_pool" + BT + " (" + BT + "dungeon_id" + BT + ", " + BT + "base_entry" + BT + ", " + BT + "extra1_type" + BT + ", " + BT + "extra1_value" + BT + ", " + BT + "extra2_type" + BT + ", " + BT + "extra2_value" + BT + ", " + BT + "comment" + BT + ") VALUES")
    vals, total, per = [], 0, {}
    for did, name, mp, end, timer, bosses in DUNGEONS:
        pool = {}
        for b in bosses:
            lid = int(ct[b]["lootid"])
            if not lid:
                continue
            for it, ch in loot(clt[lid]).items():
                r = items.get(it)
                if not r or r["class"] not in ("2", "4") or int(r["Quality"]) < 3 or ch < MIN_CHANCE:
                    continue
                if int(r["RequiredLevel"]) < MIN_REQ_LEVEL or int(r["InventoryType"]) == 0 or int(r["duration"]) > 0:
                    continue
                if r["name"].startswith("Monster -") or "TEST" in r["name"].upper():
                    continue
                pool[it] = (r["name"], ct[b]["name"])
        per[name] = len(pool)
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
            vals.append("(%d, %d, %d, %d, %d, %d, %s)" % (did, it, top[0][0], top[0][1], top[1][0], top[1][1], sqlstr("%s / %s" % pool[it])))
            total += 1
    lines.append(",\n".join(vals) + ";")
    out = os.path.join(HERE, "sql", "world", "41_mythic_plus_dungeons_pool.sql")
    open(out, "w").write("\n".join(lines) + "\n")
    print("wrote %s: %d dungeons, %d pool rows" % (out, len(DUNGEONS), total))
    for k, v in per.items():
        print("   %-28s %3d items" % (k, v))
    if missing_spells:
        print("equip spells without a stat mapping (not scaled):", len(missing_spells), "e.g.", list(missing_spells)[:12])

    # spawn examples from areatrigger_teleport
    sp = ["-- GENERATED by tools/gen_loot_pool.py. OPTIONAL: spawns the Keystone Keeper just inside each instance entrance.",
          "-- Import into acore_world. Uses creature guids 9900101+ (change GUID_BASE in the generator if they are taken).",
          "-- Alternatively spawn him anywhere yourself with  .npc add 900010  and skip this file.",
          "DELETE FROM " + BT + "creature" + BT + " WHERE " + BT + "id1" + BT + " = 900010;"]
    import math
    guid = 9900101
    seen = set()
    for r in parse(base, "areatrigger_teleport"):
        mp = int(r["target_map"])
        if mp not in KEEPER_MAPS:
            continue
        x, y, z, o = (float(r["target_position_x"]), float(r["target_position_y"]), float(r["target_position_z"]), float(r["target_orientation"]))
        key = (mp, round(x), round(y))
        if key in seen:
            continue
        seen.add(key)
        x2, y2 = x + 3 * math.cos(o), y + 3 * math.sin(o)
        face = (o + math.pi) % (2 * math.pi)
        sp.append("INSERT INTO " + BT + "creature" + BT + " (" + BT + "guid" + BT + ", " + BT + "id1" + BT + ", " + BT + "map" + BT + ", " + BT + "spawnMask" + BT + ", " + BT + "phaseMask" + BT + ", " + BT + "position_x" + BT + ", " + BT + "position_y" + BT + ", " + BT + "position_z" + BT + ", " + BT + "orientation" + BT + ", " + BT + "spawntimesecs" + BT + ", " + BT + "MovementType" + BT + ") VALUES "
                  "(%d, 900010, %d, 1, 1, %.3f, %.3f, %.3f, %.4f, 300, 0); -- %s (%s)" % (guid, mp, x2, y2, z, face, KEEPER_MAPS[mp], r["Name"]))
        guid += 1
    out2 = os.path.join(HERE, "sql", "world", "44_mythic_plus_spawn_examples.sql")
    open(out2, "w").write("\n".join(sp) + "\n")
    print("wrote %s: %d spawns" % (out2, guid - 9900101))


if __name__ == "__main__":
    main()
