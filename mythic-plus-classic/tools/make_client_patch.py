#!/usr/bin/env python3
"""OPTIONAL client patch: adds the Mythic+ tier items and the Mythic Keystone to Item.dbc so the 3.3.5a client shows their real icon in your bags and
draws the weapon on your back/hip when sheathed. Without it the tier items still work (stats, tooltip, combat model), but
the bag icon is a red "?" and the sheathed weapon is invisible. Every player who should see it needs the patch.

    python3 tools/make_client_patch.py /path/to/server/data/dbc/Item.dbc --items item_dbc_rows.tsv [--out out_dir] [--name patch-M.MPQ]

  --items is a tab- or comma-separated dump of the rows the module added to world.item_dbc, e.g.
    mysql -uacore -p -N -B acore_world -e "SELECT ID,ClassID,SubclassID,Sound_Override_Subclassid,Material,DisplayInfoID,InventoryType,SheatheType FROM item_dbc WHERE ID IN (99000, 99001) OR (ID BETWEEN 1000000 AND 1999999)" > item_dbc_rows.tsv
  (this way the patch always matches what is really in your database, including items you added to the loot pool)

Use the Item.dbc your worldserver loads (DataDir/dbc/Item.dbc - it was extracted from your own client, so it is the
same file). The script writes:
    out_dir/Item.dbc       your Item.dbc + one row per rank item (data/rank_items.csv)
    out_dir/patch-L.MPQ    an MPQ containing DBFilesClient\\Item.dbc  ->  copy into  <WoW>/Data/   and delete Cache/
You do NOT need to copy the patched Item.dbc to the server: the server already gets the same rows from
world.item_dbc (sql/world/42_*.sql and 43_*.sql).

If you already use another custom patch that contains Item.dbc, feed THAT Item.dbc in instead and keep one patch.
Pure Python 3, no dependencies. The MPQ is format v1 with zlib-compressed sectors - the same layout Blizzard's own
patches use, readable by the 3.3.5a client, StormLib and Ladik's MPQ Editor.
"""
import argparse, csv, os, struct, sys, zlib

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

# ------------------------------------------------------------------ DBC
def read_dbc(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, nrec, nfield, rsize, ssize = struct.unpack_from("<4s4I", data, 0)
    if magic != b"WDBC" or nfield != 8 or rsize != 32:
        sys.exit(f"{path}: not a 3.3.5a Item.dbc (magic {magic}, fields {nfield}, record size {rsize})")
    recs = [list(struct.unpack_from("<Iiiiiiii", data, 20 + i * 32)) for i in range(nrec)]
    strings = data[20 + nrec * 32: 20 + nrec * 32 + ssize]
    return recs, strings


def write_dbc(path, recs, strings):
    with open(path, "wb") as f:
        f.write(struct.pack("<4s4I", b"WDBC", len(recs), 8, 32, len(strings)))
        for r in recs:
            f.write(struct.pack("<Iiiiiiii", *r))
        f.write(strings)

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
    ap = argparse.ArgumentParser()
    ap.add_argument("item_dbc")
    ap.add_argument("--out", default=os.path.join(HERE, "client-patch"))
    ap.add_argument("--name", default="patch-M.MPQ")
    ap.add_argument("--items", required=True)
    a = ap.parse_args()
    recs, strings = read_dbc(a.item_dbc)
    have = {r[0]: i for i, r in enumerate(recs)}
    added = replaced = 0
    with open(a.items) as f:
        for line in f:
            line = line.strip()
            if not line or not line[0].isdigit():
                continue
            parts = line.split("\t") if "\t" in line else line.split(",")
            r = [int(x) for x in parts[:8]]
            if r[0] in have:
                recs[have[r[0]]] = r; replaced += 1
            else:
                recs.append(r); added += 1
    recs.sort(key=lambda r: r[0])
    os.makedirs(a.out, exist_ok=True)
    dbc_out = os.path.join(a.out, "Item.dbc")
    write_dbc(dbc_out, recs, strings)
    with open(dbc_out, "rb") as f:
        dbc_bytes = f.read()
    mpq_out = os.path.join(a.out, a.name)
    write_mpq(mpq_out, [("DBFilesClient\\Item.dbc", dbc_bytes)])
    print(f"Item.dbc: {len(recs)} rows ({added} added, {replaced} replaced) -> {dbc_out}")
    print(f"client patch -> {mpq_out}\n  copy it into <WoW 3.3.5a>/Data/ and delete <WoW>/Cache/, on every client that should see the icons.")


if __name__ == "__main__":
    main()
