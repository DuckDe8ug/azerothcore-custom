# test-pack

Checklist and bundle for one testing session on the **test realm**. Each mod stays its own separate install:
there is no combined SQL, code, config or client patch here, and none of the mod folders depends on this folder.

| File | What it is |
|---|---|
| [START-HERE.md](START-HERE.md) | read first: what is inside, the separate-install rule, prerequisites, backups |
| [TEST-CHECKLIST.md](TEST-CHECKLIST.md) | ordered checklist, one section per mod, bot-learning, then a compatibility pass |
| [MANIFEST.md](MANIFEST.md) | every bundled folder with file count, checksum, and what changed since the morning pack |
| [wow-mods-test-pack.zip](wow-mods-test-pack.zip) | one download with copies of START-HERE, the checklist, the manifest, the repository README and TESTING.md, and every mod folder: kaelthas-weapons, blackmarket, ashbringer, legendary-ranks, mythic-plus-classic (keys up to +50, upgrade ladder), world-quests, azshara-crater, bot-learning |
| [build_test_pack.sh](build_test_pack.sh) | rebuilds the zip from the current repository folders (bash + python3) |

After changing any mod folder, run `./test-pack/build_test_pack.sh` and update MANIFEST.md so the zip does not go stale.

## Installing from the zip

Unzip it, then install each folder on its own, following its section in TEST-CHECKLIST.md and that mod's own README
(`tools/install_sql.sh`, its own rollback SQL, its own client patch). bot-learning is applied with its own
`scripts/apply.sh` to the mod-playerbots checkout.
