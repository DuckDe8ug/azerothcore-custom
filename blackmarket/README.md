# Rare-Mount Black Market for AzerothCore (WotLK 3.3.5a)

Drop-in package for: **AzerothCore Playerbot fork + mod-playerbots + mod-individual-progression**, Artix/runit, MySQL 8.4.
It sells **40 rare mounts that already exist in the 3.3.5a client** (no Mists of Pandaria backports) in two ways:

1. **mod-ah-bot** lists them now and then in the normal auction houses at high prices.
2. A **Black Market Auctioneer NPC** (Lua script for ALE/Eluna): a few mounts rotate in every day, players bid in gold,
   outbid gold is mailed back, and when the timer ends the winner gets the item by mail.

```
README.md                      this file
data/mounts.csv, MOUNTS.md     the curated list: IDs, tiers, bind, riding skill, spell id, prices, sources
sql/world/10_ahbot_rare_mounts.sql       make the mounts sellable by mod-ah-bot (price, BoE, loot-pool, un-blacklist)
sql/world/11_ahbot_quotas.sql            optional: more epic slots in the AHs
sql/world/19_rollback_ahbot_rare_mounts.sql   undo 10_
sql/world/20_blackmarket_npc.sql         NPC 900001, gossip text, custom_blackmarket_pool table
sql/world/21_blackmarket_pool_seed.sql   fills the pool with the 40 mounts (INSERT IGNORE, safe to re-run)
sql/world/22_blackmarket_spawn_examples.sql  optional: spawn beside the Booty Bay / Stormwind auctioneers
sql/characters/20_blackmarket_tables.sql auctions / bid log / state tables (acore_characters)
lua_scripts/blackmarket.lua    the Black Market (all knobs in the CONFIG table at the top)
conf/mod_ahbot.conf.snippet    the mod_ahbot.conf lines to set
tools/install_sql.sh           backup + import everything in order
tools/gen_data.py, mounts_source.py   regenerate data/ and the mount SQL from the DB (edit the list in mounts_source.py)
test/                          offline test-suite for the Lua script (73 checks, real SQL) + mock of the ALE API
```

---------------------------------------------------------------------------------------------------------------------

## 1. The mounts (full table: `data/MOUNTS.md`, machine-readable: `data/mounts.csv`)

| Tier | Gold (BM opening bid / AH centre price) | Mounts (item entry) |
|---|---|---|
| **S Mythic** | 60k–120k / 90k–150k | Invincible's Reins 50818, Ashes of Al'ar 32458, Mimiron's Head 45693, Black Qiraji Resonating Crystal 21176 |
| **A Legendary** | 25k–45k / 35k–60k | Onyxian Drake 49636, Time-Lost Proto-Drake 44168, Plagued Proto-Drake 44175, Deathcharger's Reins 13335, Swift Zulian Tiger 19902, Swift Razzashi Raptor 19872, Raven Lord 32768, Fiery Warhorse 30480, X-51 Nether-Rocket X-TREME 49286, Ironbound Proto-Drake 45801 |
| **B Epic-rare** | 9k–25k / 14k–32k | Rusted Proto-Drake 45802, Black Drake 43986, Twilight Drake 43954, Azure Drake 43952, Blue Drake 43953, Red Proto-Drake 44160, Blue Proto-Drake 44151, Black Proto-Drake 44164, Albino Drake 44178, Swift Spectral Tiger 49284, Magic Rooster Egg 49290, Wooly White Rhino 54068, Blazing Hippogryph 54069, Celestial Steed 54811, X-53 Touring Rocket 54860, Swift Nether Drake 30609 (Arena S1), Deadly Gladiator's Frost Wyrm 46708 (Arena S5) |
| **C Rare curio** | 2.5k–4k / 4k–6k | Spectral Tiger 49283, Big Battle Bear 49282, Swift Zhevra 37719, Big Love Rocket 50250, Amani War Bear 33809, The Horseman's Reins 37012, Sea Turtle 46109 (Riding Turtle), Mechano-hog 41508 (Horde), Mekgineer's Chopper 44413 (Alliance) |

(The two TCG "duplicate" families have two item entries; I used the **no-bind** ones: 49283/49284/49282/49286/49290.
Prices are tuning knobs, not canon; WotLK's gold cap is 214,748g so nothing is priced above ~200k. Edit `tools/mounts_source.py`
and run `tools/gen_data.py`, or just edit `custom_blackmarket_pool` in the DB for the Black Market.)

### What riding / gating each mount needs
* Riding skill is read from `item_template` (`RequiredSkillRank`): **75** (L20 ground) / **150** (L40 epic ground) / **225** (L60 flying) / **300** (L70 epic flying); the column "Needs" in MOUNTS.md has it per mount.
  Flyers only fly in Outland/Northrend, and in Northrend also need **Cold Weather Flying** (level 77 spell 54197, learned from the trainer).
* **mod-individual-progression** changes this: its `mounts_and_riding.sql` moves riding trainer requirements (Apprentice L40, Journeyman L60, Expert L70) and
  **rewrites price/quality/level of several vanilla mounts** (13335 Deathcharger, 19902 Zulian Tiger, 21176 Qiraji crystal – I checked its SQL).
  Players still need the riding skill their stage allows; a mount bought here is not hidden behind progression, only the *skill* is. If you want a mount unavailable
  until a stage is reached, set its `enabled = 0` in `custom_blackmarket_pool` (and remove it from the AH-bot pool: `DELETE FROM reference_loot_template WHERE Entry=990001 AND Item=...`).
* Class/race: Mekgineer's Chopper is Alliance-only, Mechano-hog Horde-only (race masks from the DB). Everything else is open.
* Because MIP touches some of these rows: **re-run `sql/world/10_ahbot_rare_mounts.sql` after any MIP / AzerothCore SQL update** (it is idempotent).

---------------------------------------------------------------------------------------------------------------------

## 2. What is verified and what is not

| Check | How | Result |
|---|---|---|
| Item entry exists, is a mount (class 15 / subclass 5), name matches | loaded AzerothCore `item_template` (base SQL, commit cf08b77 of 2026-12-05) into MariaDB and read it | all 40 ✔ |
| Mount spell id, quality, bind, riding skill, level, class/race masks | same table (`spellid_2`, `Quality`, `bonding`, …) | in `data/mounts.csv` ✔ |
| Where it drops | `creature_/gameobject_/item_/reference_loot_template` joined to creature names | 22 of 40 have a loot row: 12 boss/rare drops (Lich King, Kael'thas, Yogg-Saron, Onyxia, Time-Lost Proto-Drake, Rivendare, Thekal, Mandokir, Anzu, Attumen, Sartharion, Skadi), 2 gameobject loot (Azure Drake, Sea Turtle), 8 item-container/reference loot (Black Drake, Blue Drake and the TCG/holiday items). The other 18 are achievement / promo / quest rewards with no loot row – the note column says so and some say "confirm on Wowhead" |
| Existed before patch 3.3.5 (i.e. is in the 3.3.5a client DBCs) | `VerifiedBuild` ≤ 12340 for all 40; additionally fetched **retail Wowhead "Added in patch"** for the doubtful ones: X-53 Touring Rocket 3.3.3, Blazing Hippogryph 3.3.3, Celestial Steed 3.3.3, Wooly White Rhino **3.3.5**, Big Love Rocket 3.3.2, Magic Rooster 3.2.0, Sea Turtle 3.1.0 (the other 33 are old raid/dungeon/arena/promo mounts from patches ≤ 3.3.0 that I did not re-check on Wowhead individually) | ✔ ≤ 3.3.5 |
| mod-ah-bot item filters actually pass | read `InitializeBins()` in azerothcore/mod-ah-bot and replayed its filters in SQL on the loaded DB (price>0, bind filter, in-loot-table, not blacklisted, quality ≤ 6) | 40/40 pass ✔ (see `10_` header for each rule) |
| SQL runs | all files executed twice (idempotent) on **MariaDB 11.8**; rollback file executed | ✔ — **not** run on MySQL 8.4 itself (nothing MariaDB-specific is used, but test your backup first anyway) |
| Lua script | `luac -p` on Lua 5.3 and 5.4; 73-check test-suite (rotation, restart, bidding, refunds, settlement, gossip, anti-snipe, GM command) run on Lua 5.3, 5.4 and LuaJIT against a real SQL database with a mock of the ALE API | ✔ — **never run inside a real worldserver** (no 3.3.5 server/client on the build box). Function names/signatures were checked against the current mod-ale source, but expect to fix a typo or two on first load; the log tells you |
| 3D models/icons present in a real client | **not verifiable here.** No 3.3.5a client or its MPQs. The proof is indirect (patch ≤ 3.3.5, spell id < 80,864, VerifiedBuild). Test one item of each family in-game with `.additem` |

Honest limitation: the AzerothCore DB is built *for* the 3.3.5a client but nothing stops it containing a row the client lacks; the Wowhead patch check
is what rules that out for the doubtful TCG/holiday ones.

---------------------------------------------------------------------------------------------------------------------

## 3. mod-ah-bot: how it picks items, and what the SQL does

Repo: **azerothcore/mod-ah-bot** (checked commit `c11d831`, 2026-09-19). In `InitializeBins()` an item is only sold if:

| Rule in the module | Problem for the mounts | What `10_ahbot_rare_mounts.sql` does |
|---|---|---|
| Skip if `SellPrice == 0` (with `UseBuyPriceForSeller=0`); price = SellPrice × random(min%..max%) of the item's quality | most rare mounts have SellPrice 0 → never listed | sets `SellPrice` = target ÷ mean multiplier (blue 15×, epic 34×, orange 44× with default `minprice*/maxprice*`); price spread is 66 %–134 % of the target |
| **BoP items skipped unless `Bind_When_Picked_Up = 1`** | 31 of the 40 are BoP. Turning the flag on would also list ~3,700 BoP raid epics and wreck progression | flips just these 31 to **BoE** (`bonding = 2`). The 9 TCG/other entries are already no-bind |
| Must be in a loot table (`LootItems=1`) or a vendor (`VendorItems`) or `OtherItems=1` | TCG/achievement mounts are in no loot table; `OtherItems=1` would add hundreds of junk items | puts them in an **unused `reference_loot_template` entry 990001** (nobody references it). The core logs one harmless "entry 990001 isn't used" line |
| `mod_auctionhousebot_disabled_items` blacklist (names like `%brew%`, `%/%` …) | could swallow some mounts | deletes those 40 from the blacklist |
| `SellerWhiteList` | if non-empty the bot sells **only** those items | not used |
| Quality quota: `percentpurpleitems` = 2 % of `maxitems`(250) = ~5 epic slots per AH | mounts would be 1 slot in ~10 | `11_ahbot_quotas.sql` (optional): 400 items, 5 % epic = ~20 epic slots; mounts are ~10 % of the epic pool (≈ 2 per AH) |

So: **BoP is handled by flipping the 31 mounts to BoE.** Side effect: they become tradable between players until used (a mount is consumed when learned, so
only an unused one can be traded). The Black Market delivers them identically. To keep them untradable, don't run `10_` (use the NPC only) or revert with `19_rollback_ahbot_rare_mounts.sql`.

* **Black Qiraji crystal** is Legendary quality (orange) and `percentorangeitems` is 0 by default → it is **never AH-listed, Black-Market-only** on purpose.
* **Bots don't bid in the Black Market** (see §6). The AH bot is the *seller* here; `EnableBuyer` is irrelevant for mounts.
* Config lines to set: `conf/mod_ahbot.conf.snippet`.

---------------------------------------------------------------------------------------------------------------------

## 4. Install (your setup: Playerbot fork, runit, MySQL 8.4)

Paths below use `$AC` for your AzerothCore checkout, `$INST` for the install dir containing `bin/worldserver` and `etc/`.

**0. Back everything up first**
```bash
mysqldump -uacore -p --single-transaction acore_world      | gzip > ~/bk-world-$(date +%F).sql.gz
mysqldump -uacore -p --single-transaction acore_characters | gzip > ~/bk-characters-$(date +%F).sql.gz
mysqldump -uacore -p --single-transaction acore_auth       | gzip > ~/bk-auth-$(date +%F).sql.gz
cp -a $INST/etc ~/bk-etc-$(date +%F)
```
(`tools/install_sql.sh` also takes its own backup before importing.)

**1. Update the core + playerbots together** (the Playerbot branch is mandatory: stock AzerothCore will not build mod-playerbots)
```bash
cd $AC && git pull origin Playerbot
cd modules/mod-playerbots && git pull          # master branch
```

**2. Add the two modules**
```bash
cd $AC/modules
git clone https://github.com/azerothcore/mod-ah-bot.git
git clone https://github.com/azerothcore/mod-ale.git       # the Lua engine
```
* **Eluna naming:** the old `azerothcore/mod-eluna` URL now resolves to the same commit as `mod-ale` (the engine was renamed to **ALE – AzerothCore Lua Engine**). It has *diverged* from original Eluna: ALE scripts ≠ Eluna scripts. The original-Eluna port is a separate project (ElunaAzerothCore); don't install both.
* **Compile fix you may need:** after mod-playerbots removed `WorldSession::IsBot()` (Oct 2026), mod-ale failed to build (`mod-ale` issue #406). Current mod-ale master calls `IsHeadless()` (I checked `PlayerMethods.h`), so a fresh `git clone` builds; if you have an *old* mod-ale checkout, `git pull` it.
* **Third-party module vs Playerbot fork lag:** the fork can be behind upstream AzerothCore; if mod-ah-bot / mod-ale fail to compile, check out an older commit of that module (mod-ah-bot's README asks for AC commit 9adba48 or newer).

**3. Rebuild**
```bash
cd $AC/build
cmake ../ -DCMAKE_INSTALL_PREFIX=$INST <your existing flags> -DLUA_VERSION=luajit   # luajit | lua52 (default) | lua53 | lua54
make -j$(nproc) && make install
```
`luajit` needs the package (`sudo pacman -S luajit`); the default Lua 5.2 needs nothing. The script is compatible with all of them.

**4. Config files** (next to `worldserver.conf`, normally `$INST/etc/modules/`): the build installs `*.conf.dist` there.
```bash
cd $INST/etc/modules
cp mod_ahbot.conf.dist mod_ahbot.conf     # then apply conf/mod_ahbot.conf.snippet
cp mod_ale.conf.dist   mod_ale.conf       # ALE.Enabled=true, ALE.ScriptPath="lua_scripts"
```
If you don't see a `mod_ale.conf.dist` there, copy it from `$AC/modules/mod-ale/conf/`. ALE warns that a stale config silently disables logging, so use the freshly generated one.

**5. Start worldserver once** so the modules' own SQL is applied (AzerothCore's DB updater imports `modules/*/data/sql/db-world/*.sql`; mod-ah-bot creates `mod_auctionhousebot` + `mod_auctionhousebot_disabled_items` and fills the blacklist). If the log does not show it, import manually from `$AC/modules/mod-ah-bot/data/sql/db-world/` in this order: `mod_auctionhousebot.sql`, `z_filter_disabled_and_trash.sql` (`auctionhousebot_professionItems.sql` only if you want profession items).

**6. The AH bot's account and character**
```
# in the worldserver console (not "rndbot…": playerbots would take that account as a random bot)
account create ahbotseller ChooseAPassword
account set gmlevel ahbotseller 0 -1
```
Log into the game client once with that account, create any character (e.g. "Ahbotseller"), log out. Then
```sql
SELECT id FROM acore_auth.account WHERE username='AHBOTSELLER';
SELECT guid FROM acore_characters.characters WHERE name='Ahbotseller';
```
and put the two numbers into `mod_ahbot.conf` (`AuctionHouseBot.Account`, `AuctionHouseBot.GUID`). Don't log that character in to browse the AH (module README warns about "Searching for items…" hangs).
If mod-individual-progression has `BotAccountsRegex = "^RNDBOT.*"` – the name above does not match, good.

**7. Import the package SQL** (stop nothing; it is idempotent). Easiest:
```bash
cd wow-blackmarket
MYSQL_OPTS="-uacore -pYOURPASS" ./tools/install_sql.sh --with-ahbot          # add --with-spawns for the example spawns
```
which runs, in order: `sql/characters/20_*`, `sql/world/20_`, `21_`, then (`--with-ahbot`) `10_` and `11_`. Do this **after step 5** (10_ needs mod-ah-bot's tables) – or run it before and re-run only `10_`/`11_` later.

**8. Install the Lua script**
```bash
mkdir -p $INST/bin/lua_scripts && cp lua_scripts/blackmarket.lua $INST/bin/lua_scripts/
```
`ALE.ScriptPath = "lua_scripts"` is relative to the worldserver working directory; if you start it from elsewhere (tmux window in `$INST/bin`?), put the folder there or set an absolute path in `mod_ale.conf`.

**9. Restart worldserver.** You run it from tmux (your own scripts) – if you wrapped it in a runit service use `sudo sv restart worldserver` (or `sudo sv restart /run/runit/service/worldserver`, whichever path your service dir uses). Look for these log lines:
* `[BlackMarket] loaded: 4 items per 24h, NPC entry 900001` (ALE.log / console)
* `AHBot: Configuration for ah …` lines from mod-ah-bot
* one harmless `reference_loot_template … 990001 … isn't used`

**10. Put the NPC in the world** (GM account): stand in Dalaran / Booty Bay / Orgrimmar / Stormwind and type `.npc add 900001` (`.npc delete`, `.npc move` to adjust). Or use `22_blackmarket_spawn_examples.sql`.

---------------------------------------------------------------------------------------------------------------------

## 5. Testing it

```
.modify money 2000000000           # 200,000g in copper (your own char)
.npc add 900001                    # spawn the NPC here
.bm status                         # GM command from the script: active auctions, next rotation
.bm rotate                         # post a new batch now (respects MAX_ACTIVE and cooldown)
.bm settle                         # settle everything that has already ended
.reload ale                        # reload the Lua script after editing it (or restart)
.additem 49283                     # check that a mount's model/icon show (one per family)
.ahbotoptions help                 # mod-ah-bot runtime commands (minitems / maxitems / percentages)
```
Quick end-to-end in 2 minutes: set `DURATIONS_HOURS = { 0.02 }` (72 s) and `ROTATION_HOURS = 0.05` in the script, `.reload ale`, `.bm rotate`, talk to the NPC,
bid with two characters (account A, account B), wait: the loser's mail arrives immediately on being outbid, the winner's item arrives at expiry (mail delay is 0).
Then set the values back. Inspect: `SELECT * FROM acore_characters.custom_blackmarket_auction ORDER BY id DESC;` and `custom_blackmarket_bid_log`.

AH bot: `.ahbotoptions` (GM) or wait one or two bot cycles; check the AH in Booty Bay (neutral, house 7) and the faction cities for the mounts. Turn `AuctionHouseBot.DEBUG_FILTERS = 1` to see why an item is filtered.
The pool is ~395 epics, ~40 of them mounts, so one mount per ~10 epic listings; use `.ahbotoptions percentages` / the 11_ SQL to raise the epic share.

---------------------------------------------------------------------------------------------------------------------

## 6. Config knobs

`lua_scripts/blackmarket.lua`, top `CONFIG` table (edit, then `.reload ale`):

| Knob | Default | Meaning |
|---|---|---|
| `ITEMS_PER_ROTATION` | 4 | new auctions per rotation ("items per day") |
| `ROTATION_HOURS` | 24 | time between rotations |
| `DURATIONS_HOURS` | `{12, 24, 48}` | each new auction gets one at random |
| `MAX_ACTIVE` | 12 | upper bound of simultaneous auctions |
| `REPEAT_COOLDOWN_DAYS` | 7 | an item can't be re-listed within N days (auto-ignored if the pool would be empty) |
| `MIN_INCREMENT_PERCENT` / `MIN_INCREMENT_GOLD` | 5 % / 100g | minimum raise over the current bid (the larger wins) |
| minimum / opening bid | per item | `custom_blackmarket_pool.min_bid_gold` |
| `MAX_BID_GOLD` | 214000 | hard cap (gold cap is 214,748g) |
| `ANTI_SNIPE_SECONDS` / `ANTI_SNIPE_EXTEND` | 0 / 300 | >0: a bid in the last N seconds extends the end |
| `MIN_BIDDER_LEVEL` | 1 | e.g. 80 |
| `ALLOW_BOTS` | false | refuse characters that `IsBot()` |
| `TICK_SECONDS` | 30 | settlement/rotation check interval |
| `MAIL_SENDER_GUID` | 0 | low guid of a character the mails appear to be from |
| `ANNOUNCE_ROTATION` / `ANNOUNCE_WINNERS` | true | world messages |

DB (`acore_world.custom_blackmarket_pool`): `enabled`, `weight` (chance), `min_bid_gold`, `tier` per item – edit live; the next rotation reads it.
mod-ah-bot prices: `data/mounts.csv` → `ah_target_gold`; change in `tools/mounts_source.py` and regenerate, or `UPDATE item_template SET SellPrice = <copper> WHERE entry = …`
(SellPrice = target ÷ (mean of `minprice…/maxprice…`/100): blue 1500 %, epic 3400 %, orange 4400 %; also what vendors pay if a player sells it – ≈ 3 % of the AH price).

### How it works / restart-safety
* Rotation time (`last_rotation`), auctions and bids are rows in `acore_characters`. Every write is a **synchronous** query (`CharDBQuery`), so reads right after a write are consistent and a restart resumes exactly where it was; auctions that expired while the server was down are settled on the first tick (5 s after start); only **one** rotation happens after downtime.
* Bid: validates → stores the new top bid → re-reads to confirm → takes the gold → mails the previous leader their gold back (`SendMail` with money) → logs it. Raising your own bid only charges the difference.
* Settlement marks the auction sold **first**, then mails the item: a crash in between can at worst lose one mail (the row says who won and for how much; GM can `.send items`), never deliver twice. If `SendMail` throws (bad item), the bidder is refunded and the row is flagged `status=3`.
* Gold-cap edge: mail money can't be collected if the receiver is near 214,748g; they keep the mail until they spend some.
* Why Lua and not a C++ module: a Lua script was enough for gossip + timers + mail, needs no rebuild when you tweak values and `.reload ale` hot-reloads it. A C++ module would be better only if you wanted a real "auction house window" client UI (needs custom client addon packets), or very high bid volume; neither applies.

### Bots (mod-playerbots)
* Playerbots **do not bid**, and don't use custom gossip NPCs: the bot AI never selects gossip options, and the only auction code in mod-playerbots (`StoreLootAction::AuctionItem`) is commented out in the current source (checked commit `b239315`). Bots do walk "rpg" up to gossip NPCs; the script ignores `on_hello` from bots (when `ALLOW_BOTS=false`) so they cost no DB queries.
* A *real player* can still control bots (via `/w bot …`), but bots can't talk to the NPC for you.
* If you want bots to compete (pushes prices up, adds life), it has to be coded: e.g. a timer that picks an online bot (`IsBot()`), calls `place_bid(bot, id, gold)` with probability based on tier, and charges the bot's money with `ModifyMoney`. `place_bid` is exposed for that in the test hook (`BLACKMARKET_TEST.api`) – I did **not** ship it enabled, to avoid bots draining their gold into the sink unnoticed.
* mod-ah-bot's auction-house "bot" is a separate thing from playerbots; no interaction was found in the source besides playerbots referencing its own legacy `ahbot` code for item values.

---------------------------------------------------------------------------------------------------------------------

## 7. Limitations / things to know
* Nothing was run on a real worldserver (see §2). First start: read the log for `[BlackMarket]` lines; the script refuses to start and says why if a table is missing.
* ALE ≠ Eluna. The script uses only the common basics (`CharDBQuery`, `SendMail`, gossip, `CreateLuaEvent`, `RegisterPlayerEvent(42)`), so original Eluna (ElunaAzerothCore) should run it too, but I only checked it against the ALE source.
* `ModifyMoney` in ALE is a signed 32-bit copper amount (±214,748g) – the reason for `MAX_BID_GOLD`.
* BoP→BoE flip (needed for mod-ah-bot) makes those mounts tradable before use. Revert with `19_`.
* Item links inside gossip lines render as coloured names; the full clickable link is sent to chat when you open an item.
* mod-ah-bot's price model gives a ±34 % spread; AH buyouts for Tier S can reach ~200k gold, ≈ the gold cap.
* The AH bot only ever lists a mount while a free epic slot exists; with default quotas that's 1–2 mounts per auction house at a time.
* Not done: MoP-model backports (impossible without a client patch), a client addon with a real BM window, bots bidding.

## 8. Running the test-suite (optional)
```bash
# scratch MariaDB/MySQL with acore_world (item_template + sql/world/*), acore_characters (sql/characters/20_*.sql)
BM_MYSQL="mariadb -S /tmp/mdb/sock -uroot" ./test/run.sh        # 73 checks; uses lua5.4/5.3/luajit
```
The test wipes `custom_blackmarket_*` in `acore_characters` – never point `BM_CHARDB` at your live database.
