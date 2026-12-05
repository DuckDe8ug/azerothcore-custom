#!/usr/bin/env python3
"""Derive per-item-level weapon budgets (DPS, stat budget, armor) from REAL items in AzerothCore item_template.

Output: data/budgets.csv  (shipped precomputed; you only re-run this if you want to re-derive from your own DB)
   MYSQL="mysql -uacore -pPASS -h127.0.0.1" WORLD_DB=acore_world python3 tools/derive_budgets.py

Method
  * sample = EPIC (quality 4) weapons/shields only, ItemLevel 60..290 (legendaries are excluded on purpose:
    they are what we are scaling, and the legendary premium is a separate knob in config/weapons.csv),
    excluding heirlooms/scaling-stat items, wands and thrown.
  * category: melee1h, melee2h, caster1h, caster2h, ranged, shield ("caster" = has spell power stat 45 or is a
    1H/2H with >=60% of its budget in int/spirit/SP/mp5).
  * stats = item_template stat_type/stat_value PLUS "Equip: increases X by N" spells (many TBC and some Wrath items
    still carry spell power / attack power as an equip spell in 3.3.5). The spell -> stat map is
    data/equip_spell_stats.csv (267 spells, read from the 3.3.5-era tooltips on wowhead.com/wotlk).
  * stat budget of an item  B = ( sum_i (value_i * cost_i)^1.5 )^(1/1.5)   (the classic WotLK item-budget norm;
    costs in STAT_COST below). Spell power is NOT part of B: caster weapons carry a flat "weapon spell power"
    on top of a normal budget (e.g. every ilvl 264 caster weapon, 1H or 2H, has exactly +741 SP), so it is
    tracked separately in the weapon_sp column.
  * per (category, ilvl) take the MEDIAN of DPS / B / armor / block, then fit a NON-DECREASING curve over ilvl
    (weighted isotonic regression, pool-adjacent-violators, weights = number of items at that ilvl), interpolate
    linearly between real ilvls and write a value for every ilvl 60..290.
"""
import csv, os, statistics, subprocess, sys
from collections import defaultdict

MYSQL = os.environ.get("MYSQL", "mariadb -S /tmp/mdb/sock -uroot")
WORLD = os.environ.get("WORLD_DB", "acore_world")
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(HERE, "data", "budgets.csv")
SPELLS = os.path.join(HERE, "data", "equip_spell_stats.csv")
# base items + materials snapshot used by gen_ranks.py (so the generator itself never needs a DB connection)
LADDER_BASES = [19019, 17182, 22589, 22630, 22631, 22632, 13262, 32837, 32838, 34334, 30311, 30312, 30313, 30314,
                30316, 30317, 30318, 46017, 49623, 22691]
MATERIALS = [29434, 23572, 30183, 32428, 40752, 40753, 45624, 47241, 49426, 43102, 45087, 49908, 34057]

# stat type -> budget cost per point (WotLK). 1.0 = primary stats and combat ratings.
STAT_COST = {3: 1.0, 4: 1.0, 5: 1.0, 6: 1.0, 7: 2 / 3, 12: 1.0, 13: 1.0, 14: 1.0, 15: 1.0, 31: 1.0, 32: 1.0, 35: 1.0,
             36: 1.0, 37: 1.0, 44: 1.0, 38: 0.5, 39: 0.4, 45: 0.86, 43: 2.0, 48: 0.65, 47: 1.0}
CASTER_STATS = {5, 6, 45, 43}
KAEL = {30311, 30312, 30313, 30314, 30316, 30317, 30318}


def q(sql):
    p = subprocess.run(f"{MYSQL} -B -N {WORLD}", shell=True, input=sql, capture_output=True, text=True)
    if p.returncode:
        sys.exit(p.stderr)
    return [l.split("\t") for l in p.stdout.splitlines() if l]


def budget(stats):
    s = sum((v * STAT_COST.get(t, 1.0)) ** 1.5 for t, v in stats if v > 0 and t != 45)
    return s ** (1 / 1.5)


def pava(ys, ws):
    """weighted isotonic (non-decreasing) regression"""
    blocks = []  # [value, weight, count]
    for y, w in zip(ys, ws):
        blocks.append([y, w, 1])
        while len(blocks) > 1 and blocks[-2][0] > blocks[-1][0]:
            v2, w2, c2 = blocks.pop(); v1, w1, c1 = blocks.pop()
            blocks.append([(v1 * w1 + v2 * w2) / (w1 + w2), w1 + w2, c1 + c2])
    res = []
    for v, w, c in blocks:
        res += [v] * c
    return res


def isotonic(pts):
    ws = [p[6] for p in pts]
    cols = [pava([p[j] for p in pts], ws) for j in range(1, 6)]
    return [(pts[i][0],) + tuple(cols[j][i] for j in range(5)) for i in range(len(pts))]


def category(cls, sub, inv, stats):
    if cls == 4:
        return "shield" if sub == 6 else None
    if sub == 19 or inv in (0, 25):  # wands, thrown
        return None
    if inv in (15, 26) or sub in (2, 3, 18):
        return "ranged"
    tot = sum((v * STAT_COST.get(t, 1.0)) ** 1.5 for t, v in stats if v > 0) or 1  # SP included here on purpose
    cas = sum((v * STAT_COST.get(t, 1.0)) ** 1.5 for t, v in stats if v > 0 and t in CASTER_STATS)
    caster = any(t == 45 for t, v in stats) or cas / tot >= 0.6
    if inv == 17:
        return "caster2h" if caster else "melee2h"
    if inv in (13, 21, 22):
        return "caster1h" if caster else "melee1h"
    return None


def load_spells():
    m = {}
    with open(SPELLS) as f:
        for r in csv.DictReader(f):
            m[int(r["spell_id"])] = (int(r["stat_type"]), int(r["value"]))
    return m


def main():
    spells = load_spells()
    cols = ",".join(f"stat_type{i},stat_value{i}" for i in range(1, 11))
    sp_cols = ",".join(f"spellid_{i},spelltrigger_{i}" for i in range(1, 6))
    rows = q(f"""SELECT entry,class,subclass,InventoryType,ItemLevel,delay,dmg_min1,dmg_max1,dmg_min2,dmg_max2,armor,block,{cols},{sp_cols}
                FROM item_template
                WHERE Quality = 4 AND ItemLevel BETWEEN 60 AND 290 AND ScalingStatDistribution=0
                  AND ((class=2) OR (class=4 AND subclass=6)) AND name NOT LIKE '%Test%' AND name NOT LIKE '%Deprecated%'""")
    data = defaultdict(lambda: defaultdict(list))
    for r in rows:
        e, cls, sub, inv, il, delay = map(int, r[:6])
        if e in KAEL:
            continue
        mn1, mx1, mn2, mx2, arm, blk = map(float, r[6:12])
        st = [(int(r[12 + 2 * i]), int(r[13 + 2 * i])) for i in range(10) if int(r[12 + 2 * i])]
        for i in range(5):
            sid, trig = int(r[32 + 2 * i]), int(r[33 + 2 * i])
            if trig == 1 and sid in spells:
                st.append(spells[sid])
        cat = category(cls, sub, inv, st)
        if not cat:
            continue
        b = budget(st)
        if b <= 0:
            continue
        sp = sum(v for t, v in st if t == 45)
        dps = ((mn1 + mx1 + mn2 + mx2) / 2) / (delay / 1000) if delay else 0
        data[cat][il].append((dps, b, arm, blk, sp))
    out = []
    for cat, by_il in sorted(data.items()):
        pts = []
        for il, lst in sorted(by_il.items()):
            if len(lst) < 2 and il < 100:
                continue
            pts.append((il, statistics.median(x[0] for x in lst), statistics.median(x[1] for x in lst),
                        statistics.median(x[2] for x in lst), statistics.median(x[3] for x in lst),
                        statistics.median(x[4] for x in lst), len(lst)))
        mono = isotonic(pts)
        for il in range(60, 291):
            lo = max([p for p in mono if p[0] <= il], default=mono[0], key=lambda p: p[0])
            hi = min([p for p in mono if p[0] >= il], default=mono[-1], key=lambda p: p[0])
            t = 0 if hi[0] == lo[0] else (il - lo[0]) / (hi[0] - lo[0])
            vals = [lo[j] + (hi[j] - lo[j]) * t for j in range(1, 6)]
            if cat in ("melee1h", "melee2h", "ranged", "shield"):
                vals[4] = 0
            out.append([cat, il] + [round(v, 1) for v in vals] + [sum(p[6] for p in pts)])
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["category", "ilvl", "dps", "stat_budget", "armor", "block", "weapon_sp", "sample_items"])
        w.writerows(out)
    print(f"wrote {OUT}: {len(out)} rows from {len(rows)} items")
    for cat in sorted(data):
        print(cat, sum(len(v) for v in data[cat].values()), "items")
    # snapshots for the generator
    allcols = [c[0] for c in q("SHOW COLUMNS FROM item_template")]
    keep = [c for c in allcols if c != "VerifiedBuild"]
    base = q(f"SELECT {','.join('`'+c+'`' for c in keep)} FROM item_template WHERE entry IN ({','.join(map(str, LADDER_BASES))}) ORDER BY entry")
    with open(os.path.join(HERE, "data", "base_items.csv"), "w", newline="") as f:
        w = csv.writer(f); w.writerow(keep); w.writerows(base)
    mats = q(f"SELECT entry,name,Quality,bonding FROM item_template WHERE entry IN ({','.join(map(str, MATERIALS))}) ORDER BY entry")
    with open(os.path.join(HERE, "data", "materials.csv"), "w", newline="") as f:
        w = csv.writer(f); w.writerow(["entry", "name", "quality", "bonding"]); w.writerows(mats)
    print("wrote data/base_items.csv (%d) and data/materials.csv (%d)" % (len(base), len(mats)))


if __name__ == "__main__":
    main()
