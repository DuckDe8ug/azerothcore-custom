#!/usr/bin/env python3
"""Generate the legendary rank items, the rank table, rollback SQL and RANKS.md from the CSV config.

    python3 tools/gen_ranks.py            (no database needed; reads config/*.csv and data/*.csv)

Inputs
  config/weapons.csv     one line per laddered legendary (stat profile, premiums, sockets, spells to drop, entry range)
  config/rank_tiers.csv  rank ladders: ilvl, level, mod-individual-progression state, level-only fallback, cost
  data/budgets.csv       DPS / stat budget / weapon spell power per ilvl, derived from real epics (tools/derive_budgets.py)
  data/base_items.csv    stock AzerothCore rows of the base legendaries (snapshot, so this script needs no DB)
  data/equip_spell_stats.csv  "Equip: +N stat" spells -> stat, used to value the base items fairly
  data/materials.csv     names of the upgrade materials
Outputs
  sql/world/30_legendary_rank_items.sql       item_template + item_dbc rows for every rank (clones of the base item)
  sql/world/31_legendary_rank_table.sql       world.custom_legendary_ranks (what the Lua script reads)
  sql/world/39_rollback_legendary_ranks.sql   removes all of it again
  sql/characters/39_rollback_items_to_base.sql  turns players' rank items back into the base legendary
  data/rank_items.csv                         Item.dbc rows for tools/make_client_patch.py
  RANKS.md                                    human-readable tables
"""
import csv, math, os, sys
from collections import OrderedDict, defaultdict

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
P = lambda *a: os.path.join(HERE, *a)

STAT_KEYS = OrderedDict([("str", 4), ("agi", 3), ("sta", 7), ("int", 5), ("spi", 6), ("hit", 31), ("crit", 32),
                         ("haste", 36), ("exp", 37), ("arp", 44), ("ap", 38), ("rap", 39), ("sp", 45), ("mp5", 43),
                         ("def", 12), ("dodge", 13), ("parry", 14), ("block", 15), ("blockvalue", 48), ("resil", 35)])
STAT_NAME = {4: "Str", 3: "Agi", 7: "Sta", 5: "Int", 6: "Spi", 31: "Hit", 32: "Crit", 36: "Haste", 37: "Exp",
             44: "ArP", 38: "AP", 39: "RAP", 45: "SP", 43: "MP5", 12: "Def", 13: "Dodge", 14: "Parry", 15: "Block",
             48: "BlockV", 35: "Resil", 20: "?20", 47: "SpPen"}
STAT_COST = {3: 1.0, 4: 1.0, 5: 1.0, 6: 1.0, 7: 2 / 3, 12: 1.0, 13: 1.0, 14: 1.0, 15: 1.0, 31: 1.0, 32: 1.0, 35: 1.0,
             36: 1.0, 37: 1.0, 44: 1.0, 38: 0.5, 39: 0.4, 45: 0.86, 43: 2.0, 48: 0.65, 47: 1.0}
CASTER = ("caster1h", "caster2h")
DPS_FLOOR = 1.02   # a rank always has at least +2% DPS / stat budget over the rank before it
BUDGET_FLOOR = 1.02


def rows(path):
    with open(path, newline="") as f:
        lines = [l for l in f if l.strip() and not l.lstrip().startswith("#")]
    return list(csv.DictReader(lines))


def sql_str(s):
    return "'" + str(s).replace("\\", "\\\\").replace("'", "\\'") + "'"


def budget_of(stats):
    s = sum((v * STAT_COST.get(t, 1.0)) ** 1.5 for t, v in stats if v > 0 and t != 45)
    return s ** (1 / 1.5)


def main():
    weapons = [w for w in rows(P("config", "weapons.csv")) if w["enabled"].strip() == "1"]
    tiers = defaultdict(list)
    for t in rows(P("config", "rank_tiers.csv")):
        tiers[t["template"]].append(t)
    for k in tiers:
        tiers[k].sort(key=lambda t: int(t["rank"]))
    budgets = {(r["category"], int(r["ilvl"])): r for r in rows(P("data", "budgets.csv"))}
    base = {int(r["entry"]): r for r in rows(P("data", "base_items.csv"))}
    spells = {int(r["spell_id"]): (int(r["stat_type"]), int(r["value"])) for r in rows(P("data", "equip_spell_stats.csv"))}
    mats = {int(r["entry"]): r["name"] for r in rows(P("data", "materials.csv"))}

    items, table, md, dbc, problems = [], [], [], [], []
    all_entries, seen_entries = [], set()
    for w in weapons:
        b = base[int(w["base_entry"])]
        cat, tpl = w["category"], tiers[w["template"]]
        if not tpl:
            sys.exit(f"{w['ladder']}: unknown template {w['template']}")
        eb = int(w["entry_base"])
        profile = []
        for part in w["stat_profile"].split("|"):
            k, v = part.split(":")
            if k not in STAT_KEYS:
                sys.exit(f"{w['ladder']}: unknown stat key {k}")
            profile.append((STAT_KEYS[k], float(v)))
        drop = {int(x) for x in w["drop_spells"].split("|") if x.strip()}
        sock_from = int(w["sockets_from_rank"] or 99)
        sock_cols = [int(x) for x in w["socket_colors"].split("|") if x.strip()]
        sock_bonus = int(w["socket_bonus"] or 0)
        cost_mult = float(w["cost_mult"])

        # --- value the base item (stats + equip-spell stats) so ranks never go below it
        bst = [(int(b[f"stat_type{i}"]), int(b[f"stat_value{i}"])) for i in range(1, 11) if int(b[f"stat_type{i}"])]
        for i in range(1, 6):
            sid = int(b[f"spellid_{i}"])
            if int(b[f"spelltrigger_{i}"]) == 1 and sid in spells:
                bst.append(spells[sid])
        prev_budget = budget_of(bst)
        prev_sp = sum(v for t, v in bst if t == 45)
        delay = int(b["delay"])
        d1 = (float(b["dmg_min1"]) + float(b["dmg_max1"])) / 2
        d2 = (float(b["dmg_min2"]) + float(b["dmg_max2"])) / 2
        prev_dps = (d1 + d2) / (delay / 1000) if delay else 0
        prev_armor = float(b["armor"])
        f2 = d2 / (d1 + d2) if (d1 + d2) else 0
        spread1 = (float(b["dmg_max1"]) - float(b["dmg_min1"])) / (2 * d1) if d1 else 0.25
        spread2 = (float(b["dmg_max2"]) - float(b["dmg_min2"])) / (2 * d2) if d2 else 0.25
        maxr = int(tpl[-1]["rank"])
        base_spells = []
        for i in range(1, 6):
            sid = int(b[f"spellid_{i}"])
            if sid and sid not in drop:
                base_spells.append({k: b[f"{k}_{i}"] for k in ("spellid", "spelltrigger", "spellcharges", "spellppmRate",
                                                               "spellcooldown", "spellcategory", "spellcategorycooldown")})
        # rank 0 row (the stock item)
        table.append(dict(ladder=w["ladder"], name=b["name"], rank=0, maxr=maxr, entry=int(b["entry"]),
                          ilvl=int(b["ItemLevel"]), req_level=int(b["RequiredLevel"]), state=0, fb=0, gold=0, mats=[],
                          sockets=0, sig="", dps=round(prev_dps, 1), label="Stock item", base=int(b["entry"])))
        md.append(f"\n### {b['name']} ({w['ladder']}, base item {b['entry']})\n")
        md.append(f"{w['note']}. Category `{cat}`, profile `{w['stat_profile']}`, DPS premium x{w['dps_premium']}, "
                  f"stat premium x{w['stat_premium']}" + (f", always x{w['dps_mult_always']} DPS" if float(w.get('dps_mult_always') or 1) != 1 else "") + (f", base spells dropped on ranks: {', '.join(map(str, sorted(drop)))}" if drop else "") + ".\n")
        md.append("| Rank | Item | ilvl | Req | Unlock (IP state) | Level-only mode | DPS | Stats | Sockets | Cost |")
        md.append("|---|---|---|---|---|---|---|---|---|---|")
        bstat_txt = ", ".join(f"+{v} {STAT_NAME.get(t, t)}" for t, v in bst) or "none"
        md.append(f"| 0 | {b['entry']} | {b['ItemLevel']} | {b['RequiredLevel']} | stock | stock | {prev_dps:.1f} | {bstat_txt} | - | - |")

        for t in tpl:
            r, il = int(t["rank"]), int(t["ilvl"])
            entry = eb + r
            if entry in seen_entries:
                sys.exit(f"duplicate entry {entry}")
            seen_entries.add(entry); all_entries.append(entry)
            bud = budgets[(cat, il)]
            flags = []
            bs = float(t.get("bonus_scale") or 1)
            dprem = 1 + (float(w["dps_premium"]) - 1) * bs
            sprem = 1 + (float(w["stat_premium"]) - 1) * bs
            # DPS
            dps = float(bud["dps"]) * dprem * float(w.get("dps_mult_always") or 1)
            if cat != "shield" and dps < prev_dps * DPS_FLOOR:
                dps = prev_dps * DPS_FLOOR; flags.append("DPS floored to previous rank +2%")
            # stats
            B = float(bud["stat_budget"]) * sprem
            if B < prev_budget * BUDGET_FLOOR:
                B = prev_budget * BUDGET_FLOOR; flags.append("stats floored to previous rank +2%")
            norm = sum((rr * STAT_COST.get(st, 1.0)) ** 1.5 for st, rr in profile) ** (2 / 3)
            k = B / norm
            stats = [(st, int(round(k * rr))) for st, rr in profile]
            if cat in CASTER:
                sp = float(bud["weapon_sp"]) * sprem
                sp = max(sp, prev_sp * BUDGET_FLOOR)
                stats.append((45, int(round(sp))))
                prev_sp = sp
            prev_budget, prev_dps = B, dps if cat != "shield" else 0
            # damage
            if delay:
                tot = dps * delay / 1000
                a1, a2 = tot * (1 - f2), tot * f2
                dmg = (int(round(a1 * (1 - spread1))), int(round(a1 * (1 + spread1))),
                       int(round(a2 * (1 - spread2))) if a2 else 0, int(round(a2 * (1 + spread2))) if a2 else 0)
                real_dps = (sum(dmg) / 2) / (delay / 1000)
            else:
                dmg, real_dps = (0, 0, 0, 0), 0
            armor = block = None
            if cat == "shield":
                armor = max(int(round(float(bud["armor"]) * sprem)), int(prev_armor * BUDGET_FLOOR))
                block = int(round(float(bud["block"]) * sprem))
                prev_armor = armor
            socks = sock_cols if r >= sock_from else []
            sbonus = sock_bonus if socks else 0
            sig = ("|".join(map(str, socks)) + "/" + str(sbonus)) if socks else ""
            # materials
            mlist = []
            for m in [x for x in t["materials"].split(";") if x.strip()]:
                e, c = m.lower().split("x")
                e, c = int(e), max(1, int(math.ceil(int(c) * cost_mult)))
                if e not in mats:
                    sys.exit(f"material {e} not in data/materials.csv (add it to MATERIALS in derive_budgets.py)")
                mlist.append((e, c))
            if len(mlist) > 4:
                sys.exit(f"{w['ladder']} rank {r}: max 4 materials")
            gold = int(round(int(t["gold"]) * cost_mult))
            # ---- SQL for this rank
            sets = [f"`entry`={entry}", f"`ItemLevel`={il}", f"`RequiredLevel`={int(t['req_level'])}", "`Quality`=5",
                    "`bonding`=1", "`maxcount`=1", "`duration`=0", "`Map`=0", "`area`=0",
                    "`Flags`=(`Flags` & ~65536)",           # no real-time duration flag (Kael'thas items)
                    "`RequiredDisenchantSkill`=-1", "`DisenchantID`=0", "`ScriptName`=''",
                    f"`description`={sql_str('Rank %d of %d - Legendary Ascension' % (r, maxr))}"]
            for i in range(1, 11):
                st, v = stats[i - 1] if i <= len(stats) else (0, 0)
                sets.append(f"`stat_type{i}`={st}"); sets.append(f"`stat_value{i}`={v}")
            sets += [f"`dmg_min1`={dmg[0]}", f"`dmg_max1`={dmg[1]}", f"`dmg_min2`={dmg[2]}", f"`dmg_max2`={dmg[3]}"]
            if cat == "shield":
                sets += [f"`armor`={armor}", f"`block`={block}"]
            for i in range(1, 6):
                s = base_spells[i - 1] if i <= len(base_spells) else None
                if s:
                    sets += [f"`spellid_{i}`={s['spellid']}", f"`spelltrigger_{i}`={s['spelltrigger']}",
                             f"`spellcharges_{i}`={s['spellcharges']}", f"`spellppmRate_{i}`={s['spellppmRate']}",
                             f"`spellcooldown_{i}`={s['spellcooldown']}", f"`spellcategory_{i}`={s['spellcategory']}",
                             f"`spellcategorycooldown_{i}`={s['spellcategorycooldown']}"]
                else:
                    sets += [f"`spellid_{i}`=0", f"`spelltrigger_{i}`=0", f"`spellcharges_{i}`=0", f"`spellppmRate_{i}`=0",
                             f"`spellcooldown_{i}`=-1", f"`spellcategory_{i}`=0", f"`spellcategorycooldown_{i}`=-1"]
            for i in range(1, 4):
                sets += [f"`socketColor_{i}`={socks[i - 1] if i <= len(socks) else 0}", f"`socketContent_{i}`=0"]
            sets.append(f"`socketBonus`={sbonus}")
            items.append((int(b["entry"]), entry, w["ladder"], r, sets))
            dbc.append([entry, b["class"], b["subclass"], b["SoundOverrideSubclass"], b["Material"], b["displayid"],
                        b["InventoryType"], b["sheath"], w["ladder"], r])
            table.append(dict(ladder=w["ladder"], name=b["name"], rank=r, maxr=maxr, entry=entry, ilvl=il,
                              req_level=int(t["req_level"]), state=int(t["req_ip_state"]), fb=int(t["fallback_level"]),
                              gold=gold, mats=mlist, sockets=len(socks), sig=sig, dps=round(real_dps, 1),
                              label=t["label"], base=int(b["entry"])))
            st_txt = ", ".join(f"+{v} {STAT_NAME[s]}" for s, v in stats)
            if cat == "shield":
                st_txt = f"{armor} armor, {block} block, " + st_txt
            cost_txt = f"{gold:,}g + " + " + ".join(f"{c} {mats[e]}" for e, c in mlist)
            md.append(f"| {r} | {entry} | {il} | {t['req_level']} | {t['req_ip_state']}: {t['label']} | lvl {t['fallback_level']} | "
                      f"{real_dps:.1f} | {st_txt} | {len(socks) or '-'} | {cost_txt} |")
            if flags:
                problems.append(f"{w['ladder']} rank {r}: " + "; ".join(flags))

    # ------------------------------------------------------------------ write SQL
    hdr = "-- GENERATED by tools/gen_ranks.py from config/*.csv - edit the CSVs and re-run instead of editing this file.\n"
    ent_list = ",".join(map(str, all_entries))
    with open(P("sql", "world", "30_legendary_rank_items.sql"), "w") as f:
        f.write(hdr + "-- Import into acore_world (idempotent). Clones each base legendary into one item per rank.\n"
                "-- Only the listed entries are touched. Display/model/class/slot/sound are copied from the base item,\n"
                "-- so the ranks look exactly like the original weapon. Stock items are NOT modified.\n\n")
        f.write(f"DELETE FROM `item_template` WHERE `entry` IN ({ent_list});\n")
        f.write("DROP TEMPORARY TABLE IF EXISTS `tmp_legendary_rank`;\n")
        f.write("CREATE TEMPORARY TABLE `tmp_legendary_rank` LIKE `item_template`;\n\n")
        for be, entry, lad, r, sets in items:
            f.write(f"-- {lad} rank {r}\n")
            f.write(f"INSERT INTO `tmp_legendary_rank` SELECT * FROM `item_template` WHERE `entry`={be};\n")
            f.write(f"UPDATE `tmp_legendary_rank` SET " + ", ".join(sets) + f" WHERE `entry`={be};\n")
        f.write("\nINSERT INTO `item_template` SELECT * FROM `tmp_legendary_rank`;\n")
        f.write("DROP TEMPORARY TABLE `tmp_legendary_rank`;\n\n")
        f.write("-- Server-side Item.dbc entries (AzerothCore merges world.item_dbc into Item.dbc at startup).\n")
        f.write(f"DELETE FROM `item_dbc` WHERE `ID` IN ({ent_list});\n")
        f.write("INSERT INTO `item_dbc` (`ID`,`ClassID`,`SubclassID`,`Sound_Override_Subclassid`,`Material`,`DisplayInfoID`,`InventoryType`,`SheatheType`)\n"
                f"SELECT `entry`,`class`,`subclass`,`SoundOverrideSubclass`,`Material`,`displayid`,`InventoryType`,`sheath` FROM `item_template` WHERE `entry` IN ({ent_list});\n")

    with open(P("sql", "world", "31_legendary_rank_table.sql"), "w") as f:
        f.write(hdr + "-- Import into acore_world (idempotent). The Lua script reads this table at startup / on .lr reload.\n\n")
        f.write("""CREATE TABLE IF NOT EXISTS `custom_legendary_ranks` (
  `ladder`         VARCHAR(32)  NOT NULL,
  `ladder_name`    VARCHAR(100) NOT NULL DEFAULT '',
  `rank_no`        TINYINT UNSIGNED NOT NULL,
  `max_rank`       TINYINT UNSIGNED NOT NULL,
  `item_entry`     INT UNSIGNED NOT NULL,
  `base_entry`     INT UNSIGNED NOT NULL,
  `item_level`     SMALLINT UNSIGNED NOT NULL,
  `req_level`      TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `req_ip_state`   TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'mod-individual-progression state (66000+N rewarded)',
  `fallback_level` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'level needed in level-only gating mode',
  `cost_gold`      INT UNSIGNED NOT NULL DEFAULT 0,
  `mat1_entry` INT UNSIGNED NOT NULL DEFAULT 0, `mat1_count` INT UNSIGNED NOT NULL DEFAULT 0,
  `mat2_entry` INT UNSIGNED NOT NULL DEFAULT 0, `mat2_count` INT UNSIGNED NOT NULL DEFAULT 0,
  `mat3_entry` INT UNSIGNED NOT NULL DEFAULT 0, `mat3_count` INT UNSIGNED NOT NULL DEFAULT 0,
  `mat4_entry` INT UNSIGNED NOT NULL DEFAULT 0, `mat4_count` INT UNSIGNED NOT NULL DEFAULT 0,
  `sockets`        TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `socket_sig`     VARCHAR(32)  NOT NULL DEFAULT '' COMMENT 'socket colours/bonus; gems + bonus are carried over when equal',
  `dps`            DECIMAL(7,1) NOT NULL DEFAULT 0,
  `label`          VARCHAR(100) NOT NULL DEFAULT '',
  `enabled`        TINYINT UNSIGNED NOT NULL DEFAULT 1,
  PRIMARY KEY (`ladder`, `rank_no`),
  UNIQUE KEY `uk_item` (`item_entry`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Legendary rank ladders (lua_scripts/legendary_ranks.lua)';

DELETE FROM `custom_legendary_ranks`;
""")
        f.write("INSERT INTO `custom_legendary_ranks` (`ladder`,`ladder_name`,`rank_no`,`max_rank`,`item_entry`,`base_entry`,`item_level`,`req_level`,`req_ip_state`,`fallback_level`,`cost_gold`,"
                "`mat1_entry`,`mat1_count`,`mat2_entry`,`mat2_count`,`mat3_entry`,`mat3_count`,`mat4_entry`,`mat4_count`,`sockets`,`socket_sig`,`dps`,`label`) VALUES\n")
        vals = []
        for t in table:
            m = t["mats"] + [(0, 0)] * (4 - len(t["mats"]))
            vals.append("(" + ",".join(map(str, [sql_str(t["ladder"]), sql_str(t["name"]), t["rank"], t["maxr"], t["entry"], t["base"],
                                                 t["ilvl"], t["req_level"], t["state"], t["fb"], t["gold"],
                                                 m[0][0], m[0][1], m[1][0], m[1][1], m[2][0], m[2][1], m[3][0], m[3][1],
                                                 t["sockets"], sql_str(t["sig"]), t["dps"], sql_str(t["label"])])) + ")")
        f.write(",\n".join(vals) + ";\n")

    with open(P("sql", "world", "39_rollback_legendary_ranks.sql"), "w") as f:
        f.write(hdr + "-- ROLLBACK (acore_world). Run sql/characters/39_rollback_items_to_base.sql FIRST, otherwise players'\n"
                "-- rank items point at templates that no longer exist and the core deletes them on login.\n\n")
        f.write(f"DELETE FROM `item_template` WHERE `entry` IN ({ent_list});\n")
        f.write(f"DELETE FROM `item_dbc` WHERE `ID` IN ({ent_list});\n")
        f.write("DROP TABLE IF EXISTS `custom_legendary_ranks`;\n")
        f.write("DELETE FROM `creature` WHERE `id1` = 900002;\n")
        f.write("DELETE FROM `creature_template_model` WHERE `CreatureID` = 900002;\n")
        f.write("DELETE FROM `creature_template` WHERE `entry` = 900002;\n")
        f.write("DELETE FROM `npc_text` WHERE `ID` IN (900002, 900003);\n")

    with open(P("sql", "characters", "39_rollback_items_to_base.sql"), "w") as f:
        f.write(hdr + "-- ROLLBACK helper (acore_characters). Turns every rank item back into its stock base legendary.\n"
                "-- Run with the worldserver STOPPED. Enchants/gems stay on the item_instance row.\n\n")
        for t in table:
            if t["rank"] > 0:
                f.write(f"UPDATE `item_instance` SET `itemEntry`={t['base']} WHERE `itemEntry`={t['entry']};\n")

    with open(P("data", "rank_items.csv"), "w", newline="") as f:
        wri = csv.writer(f)
        wri.writerow(["ID", "ClassID", "SubclassID", "Sound_Override_Subclassid", "Material", "DisplayInfoID", "InventoryType", "SheatheType", "ladder", "rank"])
        wri.writerows(dbc)

    with open(P("RANKS.md"), "w") as f:
        f.write("# Legendary rank tables\n\nGENERATED by `tools/gen_ranks.py` from `config/*.csv`. Rank 0 is the stock item; "
                "its stats are shown as they are in stock AzerothCore (equip-spell stats included).\n\n"
                "*Unlock* is the mod-individual-progression state the character must have reached (IP awards it on that boss kill). "
                "*Level-only mode* is used instead when IP gating is off or IP is not installed. Costs already include each weapon's `cost_mult`. "
                "DPS for caster weapons is low on purpose (their power is the spell power). "
                "The ilvl 277 ranks carry no legendary premium (bonus_scale 0): they match a heroic-ICC epic, "
                "so Shadowmourne (ilvl 284: 344 DPS, +223 Str +198 Sta +114 Crit +114 ArP, 3 sockets) stays the strongest weapon.\n\n"
                "Not laddered: **Shadowmourne** (49623, ilvl 284, already the strongest item in 3.3.5) and the **Corrupted Ashbringer** "
                "(22691, purify it at Tirion first - wow-ashbringer quest 910001).\n")
        f.write("\n".join(md) + "\n")
        if problems:
            f.write("\n## Generator notes\n\n" + "\n".join(f"- {p}" for p in problems) + "\n")
    print(f"generated {len(items)} rank items across {len(weapons)} ladders; {len(problems)} floor adjustments")
    for p in problems:
        print("  note:", p)


if __name__ == "__main__":
    main()
