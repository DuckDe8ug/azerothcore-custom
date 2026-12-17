#!/usr/bin/env bash
# Rebuilds test-pack/wow-mods-test-pack.zip from the CURRENT mod folders of this repository.
# The zip only bundles copies so you can carry one file to the test realm. Each mod inside is
# still its own folder and is installed, enabled and rolled back separately. Nothing is merged.
# Needs only bash and python3.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(dirname "$HERE")"
OUT="$HERE/wow-mods-test-pack.zip"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/wow-mods-test-pack"
for f in START-HERE.md TEST-CHECKLIST.md MANIFEST.md; do cp "$HERE/$f" "$STAGE/wow-mods-test-pack/"; done
cp "$REPO/README.md" "$REPO/TESTING.md" "$STAGE/wow-mods-test-pack/"
for d in kaelthas-weapons blackmarket ashbringer legendary-ranks mythic-plus-classic world-quests azshara-crater bot-learning; do
  cp -r "$REPO/$d" "$STAGE/wow-mods-test-pack/"
done
find "$STAGE" -name __pycache__ -type d -prune -exec rm -rf {} +
find "$STAGE" -name '*.pyc' -delete
rm -f "$OUT"
python3 - "$STAGE" "$OUT" <<'PY'
import os, sys, zipfile
stage, out = sys.argv[1], sys.argv[2]
root = os.path.join(stage, "wow-mods-test-pack")
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        rel = os.path.relpath(dirpath, stage)
        z.write(dirpath, rel + "/")
        for fn in sorted(filenames):
            z.write(os.path.join(dirpath, fn), os.path.join(rel, fn))
PY
echo "wrote $OUT"
