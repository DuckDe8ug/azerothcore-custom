# Manifest

Rebuilt 17 Dec 2026 (evening, Riga time) from the mod folders of the `azerothcore-custom` repository.
Each mod folder in the zip is an exact copy of its repository folder (checked with `diff -r`, ignoring `__pycache__`).
No mod file was changed for the pack, and no combined SQL, code, config or client patch was created.

## What changed since the first pack (17 Dec 2026, 10:15)

- `mythic-plus-classic/` in the first pack was the `cd011ec` version. It did not have keys up to +50, the Classic leveling
  dungeon rows for twinks, or the upgrade ladder (`MythicUpgradeMath.h`, `sql/world/46_mythic_plus_upgrade_ladder.sql`,
  Mythic Upgrade Shard 99001). This pack has the current version.
- `bot-learning/` did not exist when the first pack was built. It is included now.
- `azshara-crater/` is the same first version, plus `PLAYERBOTS-DESIGN.md`. There is still no playerbots patch for Azshara Crater.
- `README.md` now lists azshara-crater, bot-learning and test-pack.

## Included folders and files

Folder checksum = SHA-256 of the sorted list of `sha256sum` lines for every file in the folder (paths relative to the folder).

| Folder / file | Files | Folder checksum (SHA-256) | Notes |
|---|---|---|---|
| `kaelthas-weapons/` | 6 | `cd936f739510ffd6379f628c6a386cf9bdb7d314b3b192e6b58507f900576022` | unchanged since cd011ec |
| `blackmarket/` | 18 | `75c306ae64202b5fcd9d86735ab4c13bea720f168aebc0fa6d0a150fa22222b4` | unchanged since cd011ec |
| `ashbringer/` | 6 | `92109285e3749e524ae8f71005a9d2612a3f5caefdb3edef8b45f7a8825b8b71` | unchanged since cd011ec |
| `legendary-ranks/` | 27 | `da53a2a8f38f5f1a0fbf57f8393be044cf558627f975cc120bf16fff638d4509` | unchanged since cd011ec |
| `mythic-plus-classic/` | 25 | `569d29af10624aa6438304f87c2a9e8c93fe64ddaa4a2376d47427169900b542` | keys up to +50, Classic leveling dungeons, upgrade ladder 1-10 and Keystone Keeper shards |
| `world-quests/` | 18 | `5c3c98f47861b4ced794c8340d48671b18bd0789ecd6627eba700171d42f13e8` | unchanged since cd011ec |
| `azshara-crater/` | 16 | `2ae42815369d1e5d013743b8c59b03835c6620732acbe975e19e52403af136ac` | first version, separate later pass; adds PLAYERBOTS-DESIGN.md (design only, no bot patch yet) |
| `bot-learning/` | 17 | `7c48b800cabd237cd403295994a8b2eaa9537e2e3007fba7d9731ef2d8f64ca3` | self-learning playerbots patch, added in this pack |
| `README.md` | 1 | `b9555d1925756566e161dc4175d6931230a3b447543731bb099110d481fea2f9` | repository root copy |
| `TESTING.md` | 1 | `b66676e288485c0d3f624ea1053ad51b0c3fd38791a1c50c151de08831b14b38` | repository root copy |

To recompute a folder checksum:

```bash
cd <folder> && find . -type f -not -path '*/__pycache__/*' -print0 | sort -z | xargs -0 sha256sum | sha256sum
```

Pack-only files: `START-HERE.md`, `TEST-CHECKLIST.md`, `MANIFEST.md`. In the repository they live in `test-pack/`,
next to `build_test_pack.sh`, which rebuilds `wow-mods-test-pack.zip` from the current folders.
