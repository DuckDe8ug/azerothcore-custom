#!/usr/bin/env python3
r"""Azshara Crater DBC patch: turns map 37 into a battleground for the server AND the 3.3.5a client.

    python3 tools/make_dbc_patch.py /path/to/server/data/dbc [--brackets-from 566] [--out client-patch] [--name patch-Z.MPQ]

Reads YOUR extracted DBC files (the dbc/ folder of the worldserver DataDir; it was extracted from your own client, so
it is the same data the client has) and writes:

  sql/world/61_azshara_crater_dbc.generated.sql   server overrides (world DB): map_dbc 37, battlemasterlist_dbc 20,
                                                    pvpdifficulty_dbc rows for map 37
  <out>/Map.dbc, BattlemasterList.dbc, PvpDifficulty.dbc, WorldStateUI.dbc   the same changes for the client
  <out>/<name>                                     MPQ with those four files under DBFilesClient\  -> <WoW>/Data/

What changes:
  Map.dbc 37            InstanceType 0 -> 3 (battleground); PVP flag and MaxPlayers copied from Eye of the Storm (566).
                        Every other column is your own row, unchanged.
  BattlemasterList 20   copy of Eye of the Storm (7): MapID 37, name "Azshara Crater", no Call to Arms world state,
                        Minlevel/Maxlevel from the bracket source. This is what puts it in the PvP (H) window.
  PvpDifficulty         copies of the bracket rows of --brackets-from (default 566 = EY: 61-69, 70-79, 80) for map 37,
                        new IDs after your highest ID. Use --brackets-from 489 (Warsong Gulch) for 10-19 ... 80 brackets,
                        and lower battleground_template.MinLvl to match (README, "Level bracket").
  WorldStateUI          copies of every Eye of the Storm (map 566) row with MapID 37 (and AreaID 0 instead of 3820), so the
                        client draws the EY score frame (resources, bases, flag) on map 37. The module sends EY's
                        world state ids. English base names in those strings are renamed (Fel Reaver Ruins -> Furbolg Camp ...).

Nothing here was tested against real DBC files (there were none on the computer it was written on); the script checks
field counts and record sizes and stops instead of guessing when a file does not look like 3.3.5a.
Pure Python 3, no dependencies. The MPQ writer is the one from mythic-plus-classic/tools/make_client_patch.py.
"""
import argparse, os, struct, sys, zlib

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

MAP_ID, BG_TYPE, EY_MAP, EY_BG = 37, 20, 566, 7
NAME = "Azshara Crater"
EY_ZONE = 3820
RENAMES = [("Fel Reaver Ruins", "Furbolg Camp"), ("Blood Elf Tower", "Crater Cave"),
           ("Draenei Ruins", "Dragon Temple"), ("Mage Tower", "Fortified Camp")]

# 3.3.5a layouts (field index -> kind). Everything not listed is int. 'f' float, 's' string offset, 'u' uint32.
MAP_FIELDS = 66
MAP_KINDS = {1: "s", **{i: "s" for i in range(5, 21)}, 21: "u", **{i: "s" for i in range(23, 39)}, 39: "u",
             **{i: "s" for i in range(40, 56)}, 56: "u", 58: "f", 60: "f", 61: "f"}
MAP_COLS = (["ID", "Directory", "InstanceType", "Flags", "PVP"]
            + ["MapName_Lang_" + l for l in ("enUS enGB koKR frFR deDE enCN zhCN enTW zhTW esES esMX ruRU ptPT ptBR itIT Unk".split())]
            + ["MapName_Lang_Mask", "AreaTableID"]
            + ["MapDescription0_Lang_" + l for l in ("enUS enGB koKR frFR deDE enCN zhCN enTW zhTW esES esMX ruRU ptPT ptBR itIT Unk".split())]
            + ["MapDescription0_Lang_Mask"]
            + ["MapDescription1_Lang_" + l for l in ("enUS enGB koKR frFR deDE enCN zhCN enTW zhTW esES esMX ruRU ptPT ptBR itIT Unk".split())]
            + ["MapDescription1_Lang_Mask", "LoadingScreenID", "MinimapIconScale", "CorpseMapID", "CorpseX", "CorpseY",
               "TimeOfDayOverride", "ExpansionID", "RaidOffset", "MaxPlayers"])
BML_FIELDS = 32
BML_KINDS = {**{i: "s" for i in range(11, 27)}, 27: "u"}
BML_COLS = (["ID"] + ["MapID_%d" % i for i in range(1, 9)] + ["InstanceType", "GroupsAllowed"]
            + ["Name_Lang_" + l for l in ("enUS enGB koKR frFR deDE enCN zhCN enTW zhTW esES esMX ruRU ptPT ptBR itIT Unk".split())]
            + ["Name_Lang_Mask", "MaxGroupSize", "HolidayWorldState", "Minlevel", "Maxlevel"])
PVP_FIELDS = 6
PVP_COLS = ["ID", "MapID", "RangeIndex", "MinLevel", "MaxLevel", "Difficulty"]
WSUI_FIELDS = 63   # ID, MapID, AreaID, PhaseShift, Icon, String[17], Tooltip[17], StateVariable, Type, DynamicIcon, DynamicTooltip[17], ExtendedUI, ExtendedUIStateVariable[3]
WSUI_TEXT = list(range(5, 21)) + list(range(22, 38)) + list(range(42, 58))


class Dbc:
    def __init__(self, path, fields):
        with open(path, "rb") as f:
            data = f.read()
        magic, nrec, nfield, rsize, ssize = struct.unpack_from("<4s4I", data, 0)
        if magic != b"WDBC" or nfield != fields or rsize != fields * 4:
            sys.exit(f"{path}: not the 3.3.5a layout (magic {magic}, {nfield} fields, record {rsize} bytes; expected {fields} fields)")
        self.path, self.nfield = path, nfield
        self.recs = [list(struct.unpack_from("<%dI" % nfield, data, 20 + i * rsize)) for i in range(nrec)]
        self.strings = bytearray(data[20 + nrec * rsize: 20 + nrec * rsize + ssize])
        if not self.strings:
            self.strings = bytearray(b"\0")

    def s(self, off):
        end = self.strings.index(b"\0", off)
        return self.strings[off:end].decode("utf-8", "replace")

    def add_string(self, text):
        if not text:
            return 0
        off = len(self.strings)
        self.strings += text.encode("utf-8") + b"\0"
        return off

    def find(self, idx, value):
        return [r for r in self.recs if r[idx] == value]

    def put(self, rec):
        self.recs = [r for r in self.recs if r[0] != rec[0]] + [rec]
        self.recs.sort(key=lambda r: r[0])

    def write(self, path):
        with open(path, "wb") as f:
            f.write(struct.pack("<4s4I", b"WDBC", len(self.recs), self.nfield, self.nfield * 4, len(self.strings)))
            for r in self.recs:
                f.write(struct.pack("<%dI" % self.nfield, *r))
            f.write(bytes(self.strings))
        with open(path, "rb") as f:
            return f.read()


def i32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def sql_val(dbc, rec, i, kinds):
    k = kinds.get(i, "i")
    if k == "s":
        t = dbc.s(rec[i]) if rec[i] else ""
        return "'" + t.replace("\\", "\\\\").replace("'", "''") + "'"
    if k == "f":
        return repr(struct.unpack("<f", struct.pack("<I", rec[i]))[0])
    if k == "u":
        return str(rec[i])
    return str(i32(rec[i]))


def sql_row(table, cols, dbc, rec, kinds):
    vals = ", ".join(sql_val(dbc, rec, i, kinds) for i in range(len(cols)))
    return f"REPLACE INTO {table} ({', '.join(cols)}) VALUES ({vals});"


def open_dbc(d, name, fields):
    for cand in (name, name.lower()):
        p = os.path.join(d, cand)
        if os.path.exists(p):
            return Dbc(p, fields)
    sys.exit(f"{name} not found in {d}")

# ------------------------------------------------------------------ MPQ (v1 writer)
def _crypt_table():
    t, seed = [0] * 0x500, 0x00100001
    for i in range(0x100):
        idx = i
        for _ in range(5):
            seed = (seed * 125 + 3) % 0x2AAAAB; hi = (seed & 0xFFFF) << 16
            seed = (seed * 125 + 3) % 0x2AAAAB; lo = seed & 0xFFFF
            t[idx] = hi | lo
            idx += 0x100
    return t
CT = _crypt_table()


def mpq_hash(s, kind):
    s1, s2 = 0x7FED7FED, 0xEEEEEEEE
    for ch in s.upper().encode("ascii"):
        s1 = (CT[(kind << 8) + ch] ^ (s1 + s2)) & 0xFFFFFFFF
        s2 = (ch + s1 + s2 + (s2 << 5) + 3) & 0xFFFFFFFF
    return s1


def encrypt(data, key):
    out, seed = bytearray(), 0xEEEEEEEE
    for (v,) in struct.iter_unpack("<I", data):
        seed = (seed + CT[0x400 + (key & 0xFF)]) & 0xFFFFFFFF
        out += struct.pack("<I", (v ^ (key + seed)) & 0xFFFFFFFF)
        key = ((~key << 0x15) + 0x11111111 | (key >> 0x0B)) & 0xFFFFFFFF
        seed = (v + seed + (seed << 5) + 3) & 0xFFFFFFFF
    return bytes(out)


SECTOR = 4096  # 512 << 3


def pack_file(data):
    """Standard Blizzard layout: sector offset table + per-sector zlib (0x02) compression, raw when not smaller."""
    sectors = [data[i:i + SECTOR] for i in range(0, len(data), SECTOR)] or [b""]
    out, offs = [], []
    pos = 4 * (len(sectors) + 1)
    for sec in sectors:
        z = b"\x02" + zlib.compress(sec, 9)
        blob = z if len(z) < len(sec) else sec
        offs.append(pos); out.append(blob); pos += len(blob)
    offs.append(pos)
    return struct.pack("<%dI" % len(offs), *offs) + b"".join(out)


def write_mpq(path, files):
    """files: list of (archive_name, bytes). zlib-compressed sectors, unencrypted file data; encrypted hash/block tables."""
    files = files + [("(listfile)", ("\r\n".join(n for n, _ in files) + "\r\n").encode())]
    hsize = 16
    while hsize < len(files) * 2:
        hsize *= 2
    body, blocks, pos = bytearray(), [], 32
    for name, data in files:
        packed = pack_file(data)
        blocks.append((pos, len(packed), len(data), 0x80000200))   # MPQ_FILE_EXISTS | MPQ_FILE_COMPRESS
        body += packed; pos += len(packed)
    hashes = [(0xFFFFFFFF, 0xFFFFFFFF, 0xFFFF, 0xFFFF, 0xFFFFFFFF)] * hsize
    for bi, (name, _) in enumerate(files):
        i = mpq_hash(name, 0) % hsize
        while hashes[i][4] != 0xFFFFFFFF:
            i = (i + 1) % hsize
        hashes[i] = (mpq_hash(name, 1), mpq_hash(name, 2), 0, 0, bi)
    htab = b"".join(struct.pack("<IIHHI", *h) for h in hashes)
    btab = b"".join(struct.pack("<IIII", *b) for b in blocks)
    htab = encrypt(htab, mpq_hash("(hash table)", 3))
    btab = encrypt(btab, mpq_hash("(block table)", 3))
    hoff = 32 + len(body); boff = hoff + len(htab)
    total = boff + len(btab)
    hdr = struct.pack("<4sIIHHIIII", b"MPQ\x1a", 32, total, 0, 3, hoff, boff, hsize, len(blocks))
    with open(path, "wb") as f:
        f.write(hdr + bytes(body) + htab + btab)



def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dbc_dir", help="folder with Map.dbc, BattlemasterList.dbc, PvpDifficulty.dbc, WorldStateUI.dbc")
    ap.add_argument("--brackets-from", type=int, default=EY_MAP, help="map whose PvpDifficulty brackets are copied (566 EY, 489 WSG)")
    ap.add_argument("--out", default=os.path.join(HERE, "client-patch"))
    ap.add_argument("--name", default="patch-Z.MPQ")
    ap.add_argument("--sql", default=os.path.join(HERE, "sql", "world", "61_azshara_crater_dbc.generated.sql"))
    a = ap.parse_args()

    mp = open_dbc(a.dbc_dir, "Map.dbc", MAP_FIELDS)
    bml = open_dbc(a.dbc_dir, "BattlemasterList.dbc", BML_FIELDS)
    pvp = open_dbc(a.dbc_dir, "PvpDifficulty.dbc", PVP_FIELDS)
    ws = open_dbc(a.dbc_dir, "WorldStateUI.dbc", WSUI_FIELDS)

    # ---- Map.dbc
    row = mp.find(0, MAP_ID)
    ey = mp.find(0, EY_MAP)
    if not row or not ey:
        sys.exit("Map.dbc has no row 37 or 566 - is this a 3.3.5a Map.dbc?")
    row, ey = row[0], ey[0]
    print(f"Map 37: '{mp.s(row[1])}' / '{mp.s(row[5])}', InstanceType {row[2]} -> 3, PVP {row[4]} -> {ey[4]}, MaxPlayers {row[65]} -> {ey[65]}")
    if row[2] not in (0, 3):
        sys.exit(f"Map 37 has InstanceType {row[2]}, expected 0 (normal map). Not touching it.")
    row = list(row); row[2] = 3; row[4] = ey[4]; row[65] = ey[65]
    mp.put(row)

    # ---- BattlemasterList.dbc
    if bml.find(0, BG_TYPE):
        b = bml.find(0, BG_TYPE)[0]
        names = {bml.s(b[i]) for i in range(11, 27) if b[i]}
        if names and names != {NAME}:
            sys.exit(f"BattlemasterList.dbc already has id {BG_TYPE} ({names}). Pick another type id (README) - not overwriting.")
    src = bml.find(0, EY_BG)
    if not src:
        sys.exit("BattlemasterList.dbc has no row 7 (Eye of the Storm).")
    brackets = sorted(pvp.find(1, a.brackets_from), key=lambda r: r[2])
    if not brackets:
        sys.exit(f"PvpDifficulty.dbc has no brackets for map {a.brackets_from}.")
    lo, hi = min(r[3] for r in brackets), max(r[4] for r in brackets)
    b = list(src[0])
    b[0] = BG_TYPE
    b[1:9] = [MAP_ID] + [0xFFFFFFFF] * 7
    off = bml.add_string(NAME)
    for i in range(11, 27):
        b[i] = off
    b[29] = 0           # HolidayWorldState: no Call to Arms weekend
    b[30], b[31] = lo, hi
    bml.put(b)
    print(f"BattlemasterList {BG_TYPE}: '{NAME}', map 37, levels {lo}-{hi} (cloned from EY row 7, MaxGroupSize {b[28]})")

    # ---- PvpDifficulty.dbc
    pvp.recs = [r for r in pvp.recs if r[1] != MAP_ID]
    next_id = max(r[0] for r in pvp.recs) + 1
    new_pvp = []
    for r in brackets:
        n = [next_id, MAP_ID, r[2], r[3], r[4], r[5]]
        next_id += 1
        pvp.put(n); new_pvp.append(n)
    print("PvpDifficulty map 37: " + ", ".join(f"bracket {r[2]} = {r[3]}-{r[4]} (id {r[0]})" for r in new_pvp))

    # ---- WorldStateUI.dbc (client only)
    ws.recs = [r for r in ws.recs if r[1] != MAP_ID]
    ey_ws = [r for r in ws.recs if r[1] == EY_MAP]
    if not ey_ws:
        sys.exit("WorldStateUI.dbc has no Eye of the Storm (map 566) rows - layout differs from what this script expects.")
    next_id = max(r[0] for r in ws.recs) + 1
    renamed = 0
    cache = {}
    for r in ey_ws:
        n = list(r)
        n[0] = next_id; next_id += 1
        n[1] = MAP_ID
        if n[2] == EY_ZONE:
            n[2] = 0
        for i in WSUI_TEXT:
            if not n[i]:
                continue
            t = ws.s(n[i]); t2 = t
            for old, new in RENAMES:
                t2 = t2.replace(old, new)
            if t2 != t:
                if t2 not in cache:
                    cache[t2] = ws.add_string(t2)
                n[i] = cache[t2]; renamed += 1
        ws.put(n)
    print(f"WorldStateUI: cloned {len(ey_ws)} EY rows to map 37 ({renamed} English strings renamed)")

    # ---- outputs
    os.makedirs(a.out, exist_ok=True)
    files = []
    for dbc, name in ((mp, "Map.dbc"), (bml, "BattlemasterList.dbc"), (pvp, "PvpDifficulty.dbc"), (ws, "WorldStateUI.dbc")):
        data = dbc.write(os.path.join(a.out, name))
        files.append(("DBFilesClient\\" + name, data))
    mpq = os.path.join(a.out, a.name)
    write_mpq(mpq, files)

    lines = ["-- GENERATED by azshara-crater/tools/make_dbc_patch.py from " + os.path.abspath(a.dbc_dir),
             "-- Server-side DBC overrides (world DB). Import AFTER recording positions (map 37 stops being a normal map).",
             "-- Needs mod-azshara-crater compiled in (README). Rollback: sql/world/69_rollback_azshara_crater.sql",
             sql_row("map_dbc", MAP_COLS, mp, row, MAP_KINDS),
             sql_row("battlemasterlist_dbc", BML_COLS, bml, b, BML_KINDS),
             "DELETE FROM pvpdifficulty_dbc WHERE MapID = 37;"]
    lines += [sql_row("pvpdifficulty_dbc", PVP_COLS, pvp, r, {}) for r in new_pvp]
    os.makedirs(os.path.dirname(os.path.abspath(a.sql)), exist_ok=True)
    with open(a.sql, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"server SQL -> {a.sql}")
    print(f"client patch -> {mpq}\n  copy it into <WoW 3.3.5a>/Data/ on EVERY client that will play it, delete <WoW>/Cache/, restart the client.")


if __name__ == "__main__":
    main()
