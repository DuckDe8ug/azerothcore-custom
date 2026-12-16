# Test realm on Artix (runit): test first, then promote

You have two machines, so the simplest and safest setup is: **live server** (your players / your main characters) and
**test server** (a full copy of the live world DB, throwaway characters). Every change in this repo goes to the test
server first. Only when it works there is the same commit installed on the live server.

The steps also work with both realms on one machine; the differences are marked **(same machine)**.

Paths below assume the install prefix `/opt/azerothcore` on live and `/opt/azerothcore-test` on test, user
`semjonun`, MariaDB on localhost. Adjust to your layout.

## 1. Test server: build the same code

```bash
sudo pacman -S --needed base-devel git cmake clang mariadb mariadb-runit boost openssl readline zlib bzip2
sudo ln -s /etc/runit/sv/mariadb /run/runit/service/      # enable MariaDB under runit
git clone <your Playerbot-fork remote> ~/azerothcore-test && cd ~/azerothcore-test
git checkout <the same commit / branch as live>
# modules: the same set as live, plus the ones you are testing (symlinks are fine)
ln -s ~/azerothcore-custom/mythic-plus-classic/mod-mythic-plus-classic modules/
ln -s ~/azerothcore-custom/world-quests/mod-world-quests modules/
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/opt/azerothcore-test -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
         -DTOOLS_BUILD=none -DSCRIPTS=static -DMODULES=static
make -j$(nproc) && sudo make install && sudo chown -R semjonun: /opt/azerothcore-test
```
Copy the client data folders (`dbc`, `maps`, `vmaps`, `mmaps`) from the live server; they never change.
**(same machine)** point both configs' `DataDir` at the same data folder instead of copying.

## 2. Separate databases

Test gets its own databases and its own database user, so a mistake on test can never touch live data:

```bash
sudo mariadb <<'SQL'
CREATE DATABASE acore_world_test      DEFAULT CHARSET utf8mb4 COLLATE utf8mb4_unicode_ci;
CREATE DATABASE acore_characters_test DEFAULT CHARSET utf8mb4 COLLATE utf8mb4_unicode_ci;
CREATE DATABASE acore_auth_test       DEFAULT CHARSET utf8mb4 COLLATE utf8mb4_unicode_ci;
CREATE USER 'acore_test'@'localhost' IDENTIFIED BY 'CHANGE_ME';
GRANT ALL PRIVILEGES ON acore_world_test.*      TO 'acore_test'@'localhost';
GRANT ALL PRIVILEGES ON acore_characters_test.* TO 'acore_test'@'localhost';
GRANT ALL PRIVILEGES ON acore_auth_test.*       TO 'acore_test'@'localhost';
SQL
```

**Clone the live world DB** (run on the live server, copy the file over, import on test). `--single-transaction`
makes a consistent dump without stopping the live worldserver:

```bash
# live server
mariadb-dump -uacore -p --single-transaction --routines acore_world | zstd > world-$(date +%F).sql.zst
scp world-$(date +%F).sql.zst test-host:
# test server
zstd -dc world-*.sql.zst | mariadb -uacore_test -p acore_world_test
```
Characters: start empty (the worldserver creates the tables on first start) or clone them the same way if you want to
test with your real characters. Auth: let the authserver create an empty `acore_auth_test` and make a test account
(`account create test test` + `account set gmlevel test 3 -1` in the worldserver console).
**(same machine)** just pipe it: `mariadb-dump ... acore_world | mariadb -uacore_test -p acore_world_test`.

## 3. Configs: other ports, other DBs

`/opt/azerothcore-test/etc/worldserver.conf` (copy from `.conf.dist` or from live):

| Setting | Live | Test |
|---|---|---|
| `LoginDatabaseInfo` | `127.0.0.1;3306;acore;...;acore_auth` | `127.0.0.1;3306;acore_test;CHANGE_ME;acore_auth_test` |
| `WorldDatabaseInfo` | `...;acore_world` | `...;acore_world_test` |
| `CharacterDatabaseInfo` | `...;acore_characters` | `...;acore_characters_test` |
| `RealmID` | 1 | 1 (own auth DB) — **(same machine, shared auth)** 2 |
| `WorldServerPort` | 8085 | 8085 on its own machine — **(same machine)** 8086 |
| `Ra.Port` / `SOAP.Port` | 3443 / 7878 | **(same machine)** 3444 / 7879 |
| `Console.Enable` | 0 under runit | 0 under runit |
| `LogsDir`, `PidFile` | /opt/azerothcore/logs | /opt/azerothcore-test/logs |
| `DataDir` | your data | the same data |

`authserver.conf` on test: `LoginDatabaseInfo` = the test auth DB; `RealmServerPort` stays 3724 on its own machine.
Point the realm entry at the test machine:
```sql
UPDATE acore_auth_test.realmlist SET name='Test', address='192.168.1.51', localAddress='192.168.1.51', port=8085 WHERE id=1;
```
**(same machine)** run only the live authserver and add the test realm to the live auth DB instead
(`INSERT INTO acore_auth.realmlist (id,name,address,localAddress,port,gamebuild) VALUES (2,'Test','192.168.1.50','192.168.1.50',8086,12340);`,
test `RealmID = 2`, `LoginDatabaseInfo` = live auth). Both realms then show in the realm list with the same accounts.

Clients: a second WoW folder (or a second `realmlist.wtf`) with `set realmlist 192.168.1.51` for the test server.
Keep the client patches you test (`patch-L.MPQ`, `patch-M.MPQ`) only in the test client until they are promoted.

Module configs live in `/opt/azerothcore-test/etc/modules/`. Good test settings: `AiPlayerbot.MinRandomBots/MaxRandomBots`
low (e.g. 20) for fast restarts, `MythicPlus.Bonus.AnnounceProcs = 1`, `MythicPlus.CountdownSeconds = 3`.

## 4. runit services

```bash
sudo mkdir -p /etc/runit/sv/authserver-test/log /etc/runit/sv/worldserver-test/log /var/log/azerothcore-test/{auth,world}
sudo tee /etc/runit/sv/worldserver-test/run >/dev/null <<'EOF'
#!/bin/sh
exec 2>&1
sv check mariadb >/dev/null || exit 1
cd /opt/azerothcore-test/bin
exec chpst -u semjonun:semjonun ./worldserver -c /opt/azerothcore-test/etc/worldserver.conf
EOF
sudo tee /etc/runit/sv/worldserver-test/log/run >/dev/null <<'EOF'
#!/bin/sh
exec svlogd -tt /var/log/azerothcore-test/world
EOF
# authserver-test: the same two files with authserver / authserver.conf / .../auth
sudo chmod +x /etc/runit/sv/*-test/run /etc/runit/sv/*-test/log/run
sudo ln -s /etc/runit/sv/authserver-test  /run/runit/service/
sudo ln -s /etc/runit/sv/worldserver-test /run/runit/service/
sv status worldserver-test                 # sudo sv up|down|restart worldserver-test
tail -f /var/log/azerothcore-test/world/current
```
**(same machine)** skip `authserver-test`. `Console.Enable = 0` is needed because runit gives the process no terminal;
use the RA port (`telnet 127.0.0.1 3444`) or in-game GM commands instead of the console.

## 5. Install a change on test

```bash
cd ~/azerothcore-custom && git pull
cd ~/azerothcore-test/build && make -j$(nproc) && sudo make install      # C++ modules changed -> rebuild
export MYSQL_OPTS="-uacore_test -pCHANGE_ME -h127.0.0.1"
export WORLD_DB=acore_world_test CHAR_DB=acore_characters_test AUTH_DB=acore_auth_test
cd ~/azerothcore-custom/kaelthas-weapons     && ./tools/install_sql.sh
cd ~/azerothcore-custom/blackmarket          && ./tools/install_sql.sh --with-spawns
cd ~/azerothcore-custom/legendary-ranks      && ./tools/install_sql.sh --with-spawns
cd ~/azerothcore-custom/mythic-plus-classic  && ./tools/install_sql.sh --with-spawns
cd ~/azerothcore-custom/world-quests         && ./tools/install_sql.sh
sudo sv restart worldserver-test
grep -iE "error|mythic|world-quests|wq" /var/log/azerothcore-test/world/current | tail -50
```
Every installer backs up the three databases into `backup-<date>/` first (always check the `WORLD_DB` / `CHAR_DB`
variables point at the **test** DBs before running).

## 6. What to test (GM account on the test realm)

* Startup log: no SQL errors; `>> [MythicPlus] 101 dungeons, ...`, `Mythic+ API linked` (world-quests).
* Mythic+ dungeons: `.mplus dungeons 70`, `.mplus givekey 41 5` (Hellfire Ramparts heroic +5), set heroic, enter,
  `.mplus start`, kill the bosses (Ramparts ends on the scripted Nazan/Vazruden encounter), check timer, key upgrade,
  tier loot, bracket of the new key. Repeat for one Northrend dungeon (`.mplus givekey 61 5`, Utgarde Keep normal: mobs
  must be level 80/82). `.mplus bracket 60` / `80` moves the key.
* Gating: on a character at IP state below 8, `.mplus dungeons 70` shows locked rows and the Keeper offers no Outland key.
* Mythic+ raids: `.mplus raid level 3`, `.mplus raid info`, form a raid with bots, fresh Karazhan, `.mplus raid start`,
  `.mplus status`, kill Prince Malchezaar (GM shortcut: `.mplus complete`), check raid best and rewards.
* Bonuses: `.mplus rollbonus 10 15` on a level 80 weapon (only Northrend-band rows), `.mplus bonus`, watch
  `AnnounceProcs` lines for scaled proc values.
* Legendary ranks: the Keeper of Legends at IP 13+ offers the WotLK ladders up to level 80.
* World quests: `.wq status`, `.wq rotate` until an Outland and a Northrend quest show, take them, start a defend
  event with `.wq defend 7` (Wintergarde Keep), check rewards (Marks, era materials, keystone in the right bracket).
* Restart the worldserver once mid-test: keys, raid levels and item bonuses must survive.

## 7. Promote to live

1. Note the tested commit: `git -C ~/azerothcore-custom rev-parse HEAD`.
2. On the live server: `git checkout <that commit>` in the repo, rebuild the worldserver with the same module set.
3. Announce downtime, `sudo sv down worldserver`.
4. Run the same installers with the live DB names (the defaults) — each makes its own backup first.
5. `sudo sv up worldserver`, check the log as on test, delete the client `Cache` folder, hand out new client patches.
6. **Rollback** if something is wrong: `sudo sv down worldserver`, re-import the backup made by the installer
   (`zcat backup-<date>/acore_world.sql.gz | mariadb -uacore -p acore_world`, same for the characters dump), go back to the old
   worldserver binary (keep a copy of `/opt/azerothcore/bin/worldserver` before step 2), start again. The packages also
   ship rollback SQL (`49_*`, `59_*`, ...) that removes only their own content.
7. Refresh test from live (step 2's clone) every now and then, so test keeps matching live.

Rules of thumb: never point a test config at a live database; never run an installer without checking the DB
variables; keep the test realm's playerbots and characters disposable.
