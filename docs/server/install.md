---
id: server-install
title: Building, Installing & Updating TortoiseBots
category: server
summary: How to build the module for ForeverCore, install its configuration and database files, enable the bot engine, and check the running build.
tags: [server, install, build, cmake, compile, update, version]
relates_to:
  - server-configuration
  - server-bot-pool
  - server-dashboard
  - server-log-messages
---

# Building, Installing & Updating TortoiseBots

TortoiseBots compiles as an in-tree module for **ForeverCore**, a TrinityCore-based server. Unlike the Turtle WoW build, the module has two layers:

- the session, host services, pool and `.tb` commands, which always build;
- the legacy bot engine, which builds only with `TORTOISEBOTS_SLICE1=ON`. Without it, bots use simple follow and assist, and the module does not register `.bot`.

This release requires ForeverCore 0.1.45.2 at the commit in [`forever/PINNED_CORE`](../../forever/PINNED_CORE).
The module does not patch the core: it uses the public game API and `ScriptMgr` hooks.

For what the settings mean, see [How configuration works](configuration.md).

## Requirements

Measured on our test servers with the shipped settings:

- **Memory:** at least 12 GB of RAM for the world server and its database on one machine, 16 GB recommended.
  The world server takes 6 to 7.8 GB of it, the database 1.0 to 3.1 GB, most right after the first import:
  **restart the database once after the first import**, before the bots spread over the world. On less memory the machine swaps
  heavily and the world server can stop; see [Memory and swapping](settings/performance.md#memory-and-swapping).
- **Temporary folder:** the first import copies the world dump (616 MB in the test) into the temporary folder (`/tmp`).
  Keep at least 1 GB free there, also when the server runs in a container.
- **Time:** the first database import took 37 to 50 minutes. With the databases imported, startup took 7 to 11 minutes.

A character's number is its `guid` in the `characters` table. The module keeps saved rows for that character in
other tables of the characters database, keyed by the number: saved bot settings and presets, custom strategies,
commander bindings, gear and claim records, guild orders, refunds and relists, the disenchant list, flags such as
the add-on hint, resistance holds and hire-contract kills. Deleting a character leaves those rows where they are;
at server start, cleanup deletes every saved row whose number is no longer in the `characters` table. If you will
reuse a deleted character's number, start the server once while the old character is gone so that cleanup removes
its saved rows before you assign the number.
If you bring a character in by importing or copying it into the characters database instead of creating it in the
game, restart the server after that import or copy, before the character plays with bots.

## Prerequisites

A working build environment for the pinned ForeverCore checkout (Git, CMake, a C++ compiler, and the core's
dependencies, including MySQL client libraries). Install the dependencies for your platform using the pinned core's
build instructions. The module is one more static library in the core build.

If the extracted client data (`Map.db2`) lacks a map, startup logs the map number and skipped point count, and bots will
not travel there.

## Quick build

### 1. Put the module in the tree

Clone the core and module. These commands work in Bash on Linux and in PowerShell on Windows:

```sh
git clone --branch forever https://github.com/Karrz1/ForeverCore.git ForeverCore
cd ForeverCore
git clone https://gitlab.com/tortoisebots/TortoiseBotsForever.git src/modules/TortoiseBots
```

From the root of the core checkout, check out the commit shipped in the module. On Linux:

```bash
git checkout --detach "$(cat src/modules/TortoiseBots/forever/PINNED_CORE)"
```

On Windows in PowerShell:

```powershell
$pin = (Get-Content src/modules/TortoiseBots/forever/PINNED_CORE -Raw).Trim()
git checkout --detach $pin
```

Continue once `git rev-parse HEAD` matches `src/modules/TortoiseBots/forever/PINNED_CORE`. The core discovers the
module through `trinity_add_module`; no core file is edited.

### 2. Configure

On Linux:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/install" \
  -DBUILD_TORTOISEBOTS=1 \
  -DTORTOISEBOTS_SLICE1=ON
```

On Windows, use a Developer PowerShell for Visual Studio with the C++ build tools installed:

```powershell
cmake -S . -B build -A x64 "-DCMAKE_INSTALL_PREFIX=$PWD/install" -DBUILD_TORTOISEBOTS=1 -DTORTOISEBOTS_SLICE1=ON
```

| CMake option | Default | Purpose |
| :--- | :---: | :--- |
| `BUILD_TORTOISEBOTS` | OFF | Builds the module at all. |
| `TORTOISEBOTS_SLICE1` | OFF | Also builds the legacy bot engine, the engine's config and `.bot`. OFF gives the session/host-only module. |
| `BUILD_PLAYERBOT_V2` | OFF | Must stay OFF: the configure stops when both bot systems are asked for. |
| `BUILD_FOREVER_LUA` | OFF | Builds the module's provider in slice builds. See the dependency below. |
| `TORTOISEBOTS_DEBUG_INFO` | OFF | Adds debug info (`-g`) in slice builds with non-MSVC compilers. |
| `TORTOISEBOTS_DASHBOARD_DOWNLOAD` | ON | Downloads this module's release dashboard for the platform, checks its published SHA-256 and installs it next to `worldserver` together with the generated zone art. OFF skips the download and still installs any existing copy in the build folder. |

With `BUILD_FOREVER_LUA=ON`, configure requires `src/modules/ForeverLua/src/engine/BotProvider.h` from the core
root. Use a provider with bot API version 2. CMake reports the expected path if the header is missing.

### 3. Build and install

On Linux:

```bash
cmake --build build --parallel
cmake --install build
```

On Windows:

```powershell
cmake --build build --config Release --parallel
cmake --install build --config Release
```

Both examples install into `install` under the core checkout. Set `CMAKE_INSTALL_PREFIX` at configure time to
use a different location.

## Configuration files

ForeverCore installs the module's settings templates through its own configuration rules. Templates keep
their `.dist` suffix.

| File | Installed from | Read by |
| :--- | :--- | :--- |
| `worldserver.conf.d/tortoisebots.conf` (rename the installed `.dist`) | `forever/conf/tortoisebots.conf.dist` | The module itself (`TortoiseBots.*` keys: enable, pool, battleground, dashboard, automation, player commands). |
| `aiplayerbot.conf` (copy from `worldserver.conf.d/aiplayerbot.conf.dist`) | `forever/conf/aiplayerbot.conf.dist`, only in a `TORTOISEBOTS_SLICE1` build | The legacy engine reads it from **the same folder as `worldserver.conf`**, unless `AiPlayerbot.ConfigFile` gives another path. |

- `TortoiseBots.Enable` ships as `1`, and so do the pool (`TortoiseBots.Pool.Enable = 1`, `TargetOnline = 20`) and the battleground fill (`TortoiseBots.Bg.Enable = 1`): a fresh install of the engine build creates its pool characters and logs them in on the first start. [First start](configuration.md#first-start) lists the switches and how to turn a service off.
- The engine's `aiplayerbot.conf` is read through the engine's own config reader, not the core's. If it is missing, the server logs `TortoiseBots: engine configuration not loaded (...)` and the next engine start tries again.
- `AiPlayerbot.RunTrace.Enabled = 0` is off by default because it writes a file trace; see [Run trace](run-trace.md).

### Dashboard program and map art

With `TORTOISEBOTS_DASHBOARD_DOWNLOAD` on (the default), CMake fetches the dashboard program from this module's
latest release into `build/tortoise-observability/` and verifies it with `tortoise-observability-sha256.txt`.
On Windows, choose the install prefix at configure time with `-DCMAKE_INSTALL_PREFIX=<folder>`.
The server, dashboard and art stay in that folder even if you pass `cmake --install --prefix`.
On Linux, the dashboard and art install beside `worldserver` in the prefix's `bin/` folder and follow
`cmake --install --prefix`. With a multi-configuration build, use `--config` to pick the server build to
install. The same dashboard program serves each configuration. A server started from the build folder can
find the downloaded program there too.

If the download fails, CMake reports the URL and continues without installing the program. A new tag may
still be waiting for its release files. If CMake could not fetch them, run configure again once the upload
finishes. If the build already cached a program from an older release, use a fresh build folder to fetch again.

Zone map pictures and item icons come from the art generated into `<parent of the core>/data/forever-art`.
Set `-DTORTOISEBOTS_DASHBOARD_ART_DIR=<folder>` to use a different source folder.
The install writes the art as `forever-art` beside the program, where the server and the Windows start script
look for it. Set `TortoiseBots.Dashboard.ArtDir` to override the folder for automatic start.
See [Map artwork](dashboard.md#map-artwork).

To install the program yourself instead, configure with `-DTORTOISEBOTS_DASHBOARD_DOWNLOAD=OFF` and follow the manual build in [Observability dashboard](dashboard.md#manual-build-fallback). A mirror or pinned release goes through `-DTORTOISEBOTS_DASHBOARD_RELEASE_URL=<base URL>`; that folder must hold the platform's program and `tortoise-observability-sha256.txt`.

## Database

The module ships idempotent SQL in three source folders. Deliver it through the core's updater or apply it by hand.

| Folder | Contents |
| :--- | :--- |
| `forever/sql/world/` | Dungeon plan tables and plan rows, boss rows, spec weight scales, travel-node tables, the zone-level cache, the named-location table with its fishing spots and Alterac Valley points, the bot text table and the help-topic table. |
| `forever/sql/characters/` | Module tables: pool registry and reset state, commander bindings, guild orders and guild bot rank, disenchant queue, AI value store, custom strategies, per-character flags (the add-on hint's "told once" row), resist-gear holds. |
| `forever/sql/hotfixes/` | Rows for the separate hotfixes database: the hire recruiters' greetings. |

### First import on a fresh install

1. Follow [ForeverCore's setup guide](https://github.com/Karrz1/ForeverCore/blob/de4f562c27f80d3786af159c4f4f5d3f9929242e/doc/ForeverSetup.md#building-from-source)
   to configure the core and extract client data into `DataDir`. Download the
   [Forever database release](https://github.com/Karrz1/ForeverCore/releases/tag/forever-tdb-2026-10-14)
   and unpack `TDB_full_world_forever_2026_10_14.sql` and `TDB_full_hotfixes_forever_2026_10_14.sql`
   into the folder you start `worldserver` from.
2. From that folder, run `./worldserver -u` on Linux or `.\worldserver.exe -u` in PowerShell.
   Allow it to create the databases if prompted and wait for it to finish. You can also start `worldserver` once
   just for the import, with automatic restarts off.
   The core imports the databases and creates the `updates_include` tables before it checks the realm ID.
   Stop `worldserver` if it is still running after the import.
3. Restart the database service. Set up the realm below, then deliver the module SQL.

### Realm and client login

After the import, run this query in the auth database to find your realm's ID, address and client build.

```sql
SELECT id, name, address, gamebuild FROM realmlist ORDER BY id;
```

Set `RealmID = 70` in `worldserver.conf` before starting the realm. The 0.1.45 auth update moves the default
realm from 1 to 70, but the template still says `RealmID = 1`. Use the ID returned for your realm if it differs.
With the wrong ID, `worldserver` exits and may keep restarting if a service starts it again.

Before starting the servers, check the login settings.

- The realm row's `address` ships as `127.0.0.1`. For clients on another machine, set it to the world server address
  they can reach.
- The realm's `gamebuild` ships as `70707`. For a compatible newer client, set `Realm.AlsoAcceptBuilds` in both
  `worldserver.conf` and `bnetserver.conf` to the same list, for example `Realm.AlsoAcceptBuilds = "70959"`.
  Each extra build needs a row in the auth database's `build_info` table and must use the same game data and protocol.
- `LoginREST.ExternalAddress` in `bnetserver.conf` ships as `127.0.0.1`. Set it to the reachable name on your
  login certificate. Follow [ForeverCore's hosting steps](https://github.com/Karrz1/ForeverCore/blob/de4f562c27f80d3786af159c4f4f5d3f9929242e/doc/ForeverSetup.md#hosting-for-other-players)
  for clients on other machines.

If the worldserver log says `Missing client build auth key`, use a client build and variant with a matching entry
in the auth database's `build_auth_key` table. `Network.SkipBuildAuthKeyCheck` in `worldserver.conf` ships as `0`.

### Delivering it through the core updater

1. From the module checkout (the folder that holds `forever/` and `tools/`), copy `forever/sql/world/`, `forever/sql/characters/` and `forever/sql/hotfixes/` to `<SourceDirectory>/sql/tortoisebots/world/`, `.../characters/` and `.../hotfixes/`.
   If your world database has another name, remove the `world` schema prefix from the three copied files
   listed under [Applying a file by hand](#applying-a-file-by-hand). Repeat after each copy, before starting the server.
2. Once per database, add the include row:
   ```sql
   INSERT IGNORE INTO updates_include (path, state) VALUES ('$/sql/tortoisebots/world', 'RELEASED');
   INSERT IGNORE INTO updates_include (path, state) VALUES ('$/sql/tortoisebots/characters', 'RELEASED');
   INSERT IGNORE INTO updates_include (path, state) VALUES ('$/sql/tortoisebots/hotfixes', 'RELEASED');
   ```
   The first row goes into the world database, the second into the characters database, the third into the hotfixes database.
3. Restart the worldserver. The updater applies every file it has not seen (or whose hash changed) in file-name order.

`forever/sql/world/2026_11_30_00_tortoisebots_named_locations.sql` must be applied: it creates `ai_playerbot_named_location` and loads the 52,766 fishing spots and the 17 Alterac Valley points. A bot decides where to fish from those rows. Without the file the travel manager finds no fish rows, logs `No persisted fish locations` and names this migration, and pool bots only fish the water around them.

### Applying a file by hand

Stand in the module checkout (the folder that holds `forever/sql` and `tools/`), and set the database names in every
new shell first:

```bash
WORLD_DB=world
CHARACTERS_DB=characters
HOTFIXES_DB=hotfixes
```

On a server without the include rows, apply every `.sql` file in each folder against its own database, in file-name
order: 479 in `forever/sql/world/`, 34 in `forever/sql/characters/` and 2 in `forever/sql/hotfixes/`. The commands
read the MySQL user, password and host from your option file (`~/.my.cnf`, `[client]` section), as in
[Updating](#updating); without that file, add `-u USER -p` to each `mysql` call, replacing `USER` with your MySQL user
(the `-p` asks for the password). Each block stops at its first failing file.

```bash
( set -eu
  export LC_ALL=C
  for file in forever/sql/world/*.sql; do
    prefix=0
    case "${file##*/}" in
      2026_11_23_00_tortoisebots_travelnodes.sql|2026_11_24_00_tortoisebots_zonelevels.sql)
        prefix=1 ;;
      2026_12_03_00_tortoisebots_new_zone_levels.sql)
        prefix=1 ;;
    esac
    if [ "$prefix" = 1 ] && [ "${WORLD_DB:?}" != world ]; then
      sed 's/`world`\.//g' "$file" | mysql "${WORLD_DB:?}"
    else
      mysql "${WORLD_DB:?}" < "$file"
    fi
  done
  echo "World SQL applied"
)
```

```bash
( set -eu
  export LC_ALL=C
  for file in forever/sql/characters/*.sql; do
    mysql "${CHARACTERS_DB:?}" < "$file"
  done
  echo "Characters SQL applied"
)
```

```bash
( set -eu
  export LC_ALL=C
  for file in forever/sql/hotfixes/*.sql; do
    mysql "${HOTFIXES_DB:?}" < "$file"
  done
  echo "Hotfixes SQL applied"
)
```

Apply `forever/sql/characters/2026_12_27_00_tb_character_row_audit.sql` to the characters database.
Guild orders stay closed and bots spend no gold until startup cleanup finishes.

Most SQL files do not name their database in their statements, so always pipe each file into the right database (`world`, `characters` or `hotfixes`). Three files write to a database named `world`: `2026_11_23_00_tortoisebots_travelnodes.sql`, `2026_11_24_00_tortoisebots_zonelevels.sql` and `2026_12_03_00_tortoisebots_new_zone_levels.sql`. The world block above removes that prefix from those three files when `WORLD_DB` has another name. With the core updater, remove the prefix in the copies under `<SourceDirectory>/sql/tortoisebots/world/`, and again after every new copy (step 7 of [Updating](#updating) does this).

**Self-created tables.** Several character tables are also created by the module itself the first time the feature is enabled, when the database user may create tables: the pool tables, the commander binding, the guild bot rank, the disenchant queue, the AI store and the add-on hint flags. If the server's database user cannot create tables, apply the SQL with a user that can. A missing table disables that feature with one logged line (the add-on hint keeps working, once per server run); it never aborts the server.

## Checking the build

The first start can spend several minutes building the bot travel map. While it removes redundant paths, the log reports how many locations it has checked every 15 seconds.
Later starts load the saved map and write only changed locations or routes, including any [ship route upgrade](#first-start-after-an-update).
Route points and refreshed flight or custom ship costs are compared at the database's six-digit precision.

| Where | What you should see |
| :--- | :--- |
| Server startup log | `TortoiseBots <version> (commit <module commit>, core <core commit>): enabled` (or `disabled` when `TortoiseBots.Enable = 0`). |
| Server log | `TortoiseBots: engine configuration loaded in <n> ms` in a `TORTOISEBOTS_SLICE1` build; a warning naming the reason when it is missing. |
| Server log | `>> Loaded <n> fish locations (<m> with a fishable zone)` after `Loading Fish locations.`; `<m>` must be non-zero. `No persisted fish locations` means the fish rows could not be read. A zero fishable count and `none of the ... fish rows maps to a fishing zone` mean the area data does not match the rows. |
| Server log | The first `not ported yet` line, when the engine reaches one of the unported services. |
| Server log | `TortoiseBots: id check: <n> tables, <m> ids missing ...` once at startup, naming the hardcoded portal, mount, pet-rank, auction-group and camp ids this core lacks. The Swift Riding Turtle is allowed only when the check finds both its spell and item; the camp check covers Forever campfire and rest spells. |
| `.tb status` | `TortoiseBots: enabled, <n> bot session(s).` |
| `.bot version` | `TortoiseBots: version: <version> (commit <module commit>, core <core commit>)`, the addon line `TBM:VERSION|<version>`, and the author line. |
| `.tb version` | The same first line, also from the server console. |
| `.tb unported` | The closed list of unported features with the number of times the engine reached each. |

An `error 1452` line for `fk_battlenet_item_appearances` from random bots is harmless.
For other messages from the module, see [Server log messages](log-messages.md).

The version is baked in when the server is built, from `VERSION.txt` (the last release) and, in a git checkout, the commit:

- a clean build from a git checkout at the tag matching `VERSION.txt` says the release alone, for example `0.4.1`;
- any other commit, for example on `dev`, says the last release plus the short commit: `0.4.1+0123456789`, with `-modified` added when tracked files differ from that commit;
- when no commit can be read (a source archive, also one of a release, a copy without `.git`, or a build machine without git) it says `0.4.1+unknown`.

`core unknown` means that the core was built without git.

### Checking a first start on empty databases

After a first start on empty databases, keep the worldserver log and run this once the server has been up for 10 minutes. The log needs a time on each line. With the shipped settings `Server.log` has none and the answer is `NOT SEEN`; in a container, save the output of `docker logs -t` and use that file:
```bash
python3 "${CORE:?}/src/modules/TortoiseBots/forever/tools/first_start_check.py" \
  --log Server.log --conf-dir "${CONF:?}" --db-defaults ~/.my.cnf \
  --world-db "${WORLD_DB:?}" --characters-db "${CHARACTERS_DB:?}" --hotfixes-db "${HOTFIXES_DB:?}"
```
It only reads: it never creates, drops or changes a database, starts or stops a server, or writes a file. Exit code 0 is `PASS`, 1 is `FAIL` and 2 is `NOT SEEN`. It checks:
- every module SQL file in `forever/sql/world`, `forever/sql/characters` and `forever/sql/hotfixes` is recorded once in the `updates` table;
- `ai_route_skip` has no row with `skipped = 1` (no guarded route update skipped its file);
- every module table exists with the columns from the shipped SQL;
- `aiplayerbot.conf` and `worldserver.conf.d/tortoisebots.conf` are present in `--conf-dir`;
- the log has no `ASSERT`, crash, `Could not prepare` or unknown column line;
- the log has one `(worldserver-daemon) ready...` line and at least 10 minutes after it without a new start.

See [Your first hour with TortoiseBots](first-hour.md) for the steps from an installed build to your first dungeon.

## Updating

Do the steps in this order. Plan for the server to be down during all of them. The examples are for Linux.
See [Requirements](#requirements) for measured import and startup times.
People already on ForeverCore 0.1.45.1: the core's own program code did not change. Update its source in step 5 and
build as in step 6 (only TortoiseBotsForever is new, so it is quick). The world server applies the two new database files
at its next start. If you are stuck on The Defias Brotherhood or In Dreams, drop that quest and take it again.

Set these names to your own paths and database names first, and set them again in every new terminal:

```bash
CORE="$HOME/ForeverCore"           # the core checkout
BIN="$HOME/server/bin"             # worldserver and bnetserver
CONF="$HOME/server/etc"            # the folder with worldserver.conf
SRC="$HOME/ForeverCore"            # SourceDirectory in worldserver.conf (empty there: the core checkout)
BACKUP="$HOME/tortoisebots-backup-$(date +%Y-%m-%d)"   # this update's own folder; in a new terminal write its name out
AUTH_DB=auth                       # the four database names from your worldserver.conf
CHARACTERS_DB=characters
WORLD_DB=world
HOTFIXES_DB=hotfixes
```

The database commands read the user, password and host from your MySQL option file (`~/.my.cnf`, `[client]` section, readable by you only). A block that starts with `( set -eu` stops at its first failing command, and an empty name stops it too. Its `echo` line prints only when everything before it worked: **do not go on without that line.**

1. **Stop the server.** In the worldserver console type `server shutdown 10`, then stop bnetserver.
2. **Back up the databases**, all four. Keep about 8 GB free for the whole backup. If you keep the core's `sql` folder in a second place, plan 5 GB more: its `old` part alone is about 4.3 GB. The block refuses a folder that already exists, so an older backup is never written over.
   It also saves the ship link counts before the update for the startup check in step 11.
   ```bash
   ( set -eu
     umask 077
     mkdir "${BACKUP:?}"
     mkdir "${BACKUP:?}/db"
     for db in "${AUTH_DB:?}" "${CHARACTERS_DB:?}" "${WORLD_DB:?}" "${HOTFIXES_DB:?}"; do
       mysqldump --single-transaction --routines --events --hex-blob --databases "$db" > "${BACKUP:?}/db/$db.part"
       mv "${BACKUP:?}/db/$db.part" "${BACKUP:?}/db/$db.sql"
     done
     mysql --batch "${WORLD_DB:?}" > "${BACKUP:?}/before.tsv" <<'SQL'
   SELECT 3 AS type, COUNT(*) AS `count` FROM ai_playerbot_travelnode_link WHERE type = 3
   UNION ALL
   SELECT 7 AS type, COUNT(*) AS `count` FROM ai_playerbot_travelnode_link WHERE type = 7;
   SQL
     echo "Step 2 done: ${BACKUP:?}"
   )
   ```
   If step 2 or step 3 fails half way, set `BACKUP` to a new name and run step 2 and step 3 again.
3. **Back up the config files, the whole program folder and the SQL folder**, and write down the versions you run now. The program folder holds your certificate and key too.
   ```bash
   ( set -eu
     for db in "${AUTH_DB:?}" "${CHARACTERS_DB:?}" "${WORLD_DB:?}" "${HOTFIXES_DB:?}"; do
       test -s "${BACKUP:?}/db/$db.sql"
     done
     mkdir "${BACKUP:?}/bin" "${BACKUP:?}/conf" "${BACKUP:?}/sql"
     cp -a "${BIN:?}/." "${BACKUP:?}/bin/"
     cp -a "${CONF:?}/." "${BACKUP:?}/conf/"
     cp -a "${SRC:?}/sql/." "${BACKUP:?}/sql/"
     git -C "${CORE:?}" rev-parse HEAD > "${BACKUP:?}/core-version"
     git -C "${CORE:?}/src/modules/TortoiseBots" rev-parse HEAD > "${BACKUP:?}/module-version"
     touch "${BACKUP:?}/complete"
     echo "Step 3 done: the backup is complete"
   )
   ```
   Do not make another backup of this folder after step 4 has begun: it would hold the new version.
4. **Get the new module version** (it names the core version it needs). Set `RELEASE` to the desired tag from the
   TortoiseBotsForever release list in your shell, then fetch that tag from the module's `origin`. If you follow a
   branch instead, use `git pull` in place of the fetch and checkout.
   ```bash
   ( set -eu
     test -f "${BACKUP:?}/complete"
     cd "${CORE:?}/src/modules/TortoiseBots"
     git fetch --no-tags origin "refs/tags/${RELEASE:?set RELEASE to the module release tag}"
     git checkout --detach FETCH_HEAD
     echo "Step 4 done"
   )
   ```
5. **Update the core to the pinned version**, with its database files. Keep your databases: never load the base database files over them. The block stops when your core is newer than the pinned version, or has commits of its own: going back to an older core on databases a newer one has changed can keep the server from starting. In that case stop here and keep your core, or go back.
   ```bash
   ( set -eu
     test -f "${BACKUP:?}/complete"
     cd "${CORE:?}"
     git fetch
     pin="$(cat src/modules/TortoiseBots/forever/PINNED_CORE)"
     if ! git merge-base --is-ancestor HEAD "${pin:?}"; then
       echo "STOP: your core is not older than the pinned version ${pin:?}"
       exit 1
     fi
     git checkout "${pin:?}"
     if ! [ "${SRC:?}/sql" -ef "${CORE:?}/sql" ]; then
       cp -a "${CORE:?}/sql/." "${SRC:?}/sql/"
     fi
     echo "Step 5 done"
   )
   ```
6. **Build and install.** The block deletes the old dashboard download first; if the fetch fails, the old installed dashboard program is kept. The install writes the core's own `bnetserver.cert.pem` and `bnetserver.key.pem` into the program folder, so the block puts yours back afterwards.
   ```bash
   ( set -eu
     test -f "${BACKUP:?}/complete"
     cd "${CORE:?}"
     rm -rf "${CORE:?}/build/tortoise-observability"
     cmake -S . -B build -DBUILD_TORTOISEBOTS=1 -DTORTOISEBOTS_SLICE1=ON
     cmake --build build -j"$(nproc)"
     cmake --install build
     for file in bnetserver.cert.pem bnetserver.key.pem; do
       if [ -f "${BACKUP:?}/bin/$file" ]; then
         cp -a "${BACKUP:?}/bin/$file" "${BIN:?}/$file"
       fi
     done
     echo "Step 6 done"
   )
   ```
7. **Copy the module's SQL** and make sure all three databases have their include row. Servers set up from an older page often have no row for `hotfixes`. The paths in the rows are the same whatever your databases are called.
   ```bash
   ( set -eu
     module="${CORE:?}/src/modules/TortoiseBots/forever/sql"
     mkdir -p "${SRC:?}/sql/tortoisebots"
     cp -a "${module:?}/world" "${module:?}/characters" "${module:?}/hotfixes" "${SRC:?}/sql/tortoisebots/"
     if [ "${WORLD_DB:?}" != world ]; then   # three files name the database `world`
       sed -i 's/`world`\.//g' "${SRC:?}"/sql/tortoisebots/world/2026_11_23_00_tortoisebots_travelnodes.sql \
         "${SRC:?}"/sql/tortoisebots/world/2026_11_24_00_tortoisebots_zonelevels.sql \
         "${SRC:?}"/sql/tortoisebots/world/2026_12_03_00_tortoisebots_new_zone_levels.sql
     fi
     mysql "${WORLD_DB:?}" -e "INSERT IGNORE INTO updates_include (path, state) VALUES ('\$/sql/tortoisebots/world', 'RELEASED')"
     mysql "${CHARACTERS_DB:?}" -e "INSERT IGNORE INTO updates_include (path, state) VALUES ('\$/sql/tortoisebots/characters', 'RELEASED')"
     mysql "${HOTFIXES_DB:?}" -e "INSERT IGNORE INTO updates_include (path, state) VALUES ('\$/sql/tortoisebots/hotfixes', 'RELEASED')"
     echo "Step 7 done"
   )
   ```
   If you apply SQL by hand, skip this block and [apply every new module SQL file](#applying-a-file-by-hand) in file-name order. Follow the core's update steps too.
   For an update from 0.4.1, that includes these files in [`forever/sql/characters/`](../../forever/sql/characters/):

   - `2026_12_10_00_tb_pool_pause.sql` saves the pool's paused state.
   - `2026_12_22_00_tb_boss_plan.sql` adds storage for player boss plans.
   - `2026_12_23_20_tb_run_given_item_old.sql` keeps the retired run-item records under a new table name.
   - `2026_12_23_21_tb_ahbot_buyout_old.sql` keeps the retired buyer records under a new table name.
   - `2026_12_26_00_tb_ahbot_sell_round.sql` saves the auction seller's progress so it can resume after restart.
   - `2026_12_27_00_tb_character_row_audit.sql` lets startup cleanup record the saved rows it removes. Without it, guild orders stay closed and bots spend no gold.

   If you changed dungeon plan rows yourself, read [Dungeon routes you changed](#dungeon-routes-you-changed).
8. **Review your settings.** The install never overwrites `aiplayerbot.conf` or `tortoisebots.conf`.
   Run `conf_compare.py` to compare your two config files with the new templates.
   ```bash
   module="${CORE:?}/src/modules/TortoiseBots"
   python3 "$module/tools/conf_compare.py" --mine "${CONF:?}/aiplayerbot.conf" \
     --new "$module/forever/conf/aiplayerbot.conf.dist"
   python3 "$module/tools/conf_compare.py" --mine "${CONF:?}/worldserver.conf.d/tortoisebots.conf" \
     --new "$module/forever/conf/tortoisebots.conf.dist"
   ```
   Add `--old` with the matching template from your previous release to see which settings missing from your file have
   new defaults and which of your lines still match the old defaults. The report also shows removed and repeated keys.
   Private settings show `changed` when two values differ and `(value not shown)` in other entries. Repeated settings show the last line used.
   Comparisons show `HireMinAccountSecurity`, `LoginsPerMinute` and `LoginsPerPass` values when both contain only one to six digits.
   Without `--old`, the missing settings list includes only active defaults in the new template.
   With no readable settings, the tool names the file, asks for plain text (UTF-8), and exits with code 2 without a report. Commented settings count in templates. Your installed file needs an active setting.
   The report is read-only. A setting without a line uses its built-in default.
   See [How configuration works](configuration.md#install-and-update).

   At startup, if a checked dungeon setting has an explicit value that differs from the tested one, the module logs
   `TortoiseBots: N dungeon settings in your file differ from the tested defaults: <key>, your <value>, tested <tested value>`, with `; ` between settings, in order of the lower-cased key.

   ### Defaults that changed since the last release

   “No line” means the template sets no value. The update keeps your explicit settings and uses 1.0's built-in defaults
   for omitted settings, so `TortoiseBots.Player.KeepClearOfIdle` is on when your 0.4.1 file has no line for it.

   #### What players notice

   These changes affect player parties, bots in the world and battleground queues.

   | Setting | 0.4.1 | 1.0 | What changed |
   | :--- | :---: | :---: | :--- |
   | `AiPlayerbot.AhMarketBatchSize` / `AiPlayerbot.AhMarketBuyMaxItemLevelAboveLevel` / `AiPlayerbot.AhMarketChanceBuy` / `AiPlayerbot.AhMarketInterval` / `AiPlayerbot.AhMarketMaxSpendPercent` | `1` / no line / `10` / `120` / no line | `5` / `5` / `100` / `60` / `25` | More free bots can trade per sweep, sweeps are more frequent, and eligible buyers always look for an upgrade. A buyer can consider gear up to five item levels above its level, subject to the overall cap, and will consider offers priced up to 25% of its gold per item. Set `TortoiseBots.World.Auction = 0` to stop free-bot trading. |
   | `AiPlayerbot.CampCooldownMin` / `AiPlayerbot.CampGreetChancePct` / `AiPlayerbot.CampGreetCooldownSec` / `AiPlayerbot.CampJoinChancePct` / `AiPlayerbot.CampSitDurationSec` | no line / no line / no line / `10` / `1200` | `60` / `15` / `120` / `30` / `900` | Bots wait an hour after a camp before lighting another. They wave or bow to nearby players at most once per two minutes per bot and per player, and speak in 15% of greetings. A bot is more likely to join an eligible fire. Bots that light their own fire rest for up to 15 minutes. Set `AiPlayerbot.CampEnabled = 0` to turn off bot camps. |
   | `AiPlayerbot.DungeonRunAmmoRefill` | no line | `1` | Eligible hired and pool bots get matching ammunition under your control. Owned bots warn you when they run low. Bot-led runs can refill eligible bots at rests. Set `0` to turn this off. |
   | `AiPlayerbot.HealerWandManaPct` | no line | `15` | Below 15% mana, eligible healers can use a wand to deal damage and save mana. Set `0` to remove this low-mana trigger. |
   | `AiPlayerbot.HireBagsByLevel` | no line | `1` | New hired companions get bags sized for their starting level. Set `0` to turn this off. |
   | `AiPlayerbot.PartyHealthstones` | no line | `0` | Set `1` to let warlock bots give Healthstones to eligible party bots out of combat. |
   | `AiPlayerbot.PoolStartingPurseCurve` / `AiPlayerbot.PoolStartingPurseSpreadPercent` | no line | `1:0,10:2,20:8,30:25,40:60,50:120,60:220` / `50` | New pool bots get starting gold based on level, from 0 at level 1 to a base of 220 at level 60, with up to 50% variation either way. Set the curve to `1:0` for no starting gold or the spread to `0` for no variation. |
   | `AiPlayerbot.TankTakesFromPetBelowPct` / `AiPlayerbot.TankTakesRaidElitesFromPet` | no line | `35` / `1` | Tanks can take an enemy off a pet below 35% health and take raid elites off pets. Set either to `0` to turn off that rule. |
   | `TortoiseBots.Bg.MakeRoomForPlayers` | no line | `0` | Set `1` to let eligible free bots give up their seats to waiting players in a full battleground. |
   | `TortoiseBots.LoginsPerPass` | no line | `1` | At most one loaded bot enters the world per module update. Set `0` to remove this limit. |
   | `TortoiseBots.Player.BossPlans` | no line | `0` | Set `1` to let players set the party's kill order, area spells, crowd control and tank position for a boss. |
   | `TortoiseBots.Player.DungeonTeleport` | no line | `0` | Set `1` to let players use `.bot dungeon` to travel to a meeting stone or entrance and summon eligible party bots. |
   | `TortoiseBots.Player.DungeonTeleportCooldown` | no line | `60` | Players wait 60 seconds between dungeon teleports. Set `0` to remove the wait. |
   | `TortoiseBots.Player.DungeonTeleportMinGroup` / `TortoiseBots.Player.DungeonTeleportRequireRoles` | no line | `5` / `1` | Players need at least five online group members, with at least one tank, one healer and three damage dealers. Set either to `0` to remove that requirement. |
   | `TortoiseBots.Player.KeepClearOfIdle` | no line | `1` | In five-player dungeons you lead, ranged bots and healers outside an active run avoid waking idle enemies when fleeing, blinking or moving to shoot. Tanks and melee bots limit risky non-boss chases and stop chasing runners past 20 yards from you, with exceptions for orders, marks and enemies attacking nearby allies. Set `0` to turn it off. |
   | `TortoiseBots.Player.ReturnBotsMinutes` | no line | `0` | Set a positive number of minutes to let your own party bots rejoin if you reconnect within that time. |
   | `TortoiseBots.Pool.RecoverMissingRegistry` / `TortoiseBots.Pool.ScatterMinLevel` | no line | `1` / `10` | On startup, verified free bots can return if both pool registry tables are empty. Set the recovery key to `0` and restart to skip this. New pool bots at level 10 or above can move to a suitable zone on first login. The same minimum applies when moving bots out of zones too far below their level. Set `AiPlayerbot.EnableRandomTeleports = 0` and restart to turn off both moves. |
   | `TortoiseBots.RitualFill.Enable` | `0` | `1` | Bots help players use multi-user altars and summoning rituals. Set `0` to turn this off. |
   | `TortoiseBots.World.DuelPercent` | no line | `25` | Each eligible free bot has a 25% chance per login to take part in bot-vs-bot duels. Set `0` to turn this off. |
   | `TortoiseBots.World.GatherTrips` | `0` | `1` | Free bots can make trips to gather herbs and ore. Set `0` to turn this off. |

   #### How bot-led runs behave

   These settings affect how bots follow dungeon plans, with wider effects noted where they apply.

   | Setting | 0.4.1 | 1.0 | What changed |
   | :--- | :---: | :---: | :--- |
   | `AiPlayerbot.AvoidAoeKeepLanding` | no line | no line | Bots keep their escape destination in five-player runs and player-led five-player dungeons. An explicit value applies everywhere. |
   | `AiPlayerbot.DungeonRunAuraTactics` | `0` | `1` | Bots use boss-plan aura rules in dungeons. Raids have a separate switch. |
   | `AiPlayerbot.DungeonRunAutoCc` | `0` | no line | With no line, automatic crowd control stays off in five-player runs and is enabled where eligible elsewhere. A line with `0` still turns it off everywhere. |
   | `AiPlayerbot.DungeonRunInterruptOrder` | `0` | `1` | Bots take turns interrupting spells listed in a dungeon plan. |
   | `AiPlayerbot.DungeonRunLosPull` | `0` | `1` | The tank pulls casters around a corner when it can. |
   | `AiPlayerbot.DungeonRunLowKillFirstPct` | no line | `35` | In five-player runs, a plan's priority target goes first at 35% health or less if it is neither fleeing nor polymorphed. |
   | `AiPlayerbot.DungeonRunMaxMinutes` | `180` | `720` | The run time limit rises from three hours to twelve. |
   | `AiPlayerbot.DungeonRunResumeLiveGate` | no line | `1` | Outside raids, the first plain move after a resume or wipe return pauses if an unpulled pack is at its destination. |
   | `AiPlayerbot.DungeonRunStallGuards` | `0` | `1` | The run reports repeated walks that never start moving and can pause after repeated partial routes fail to get closer. |
   | `AiPlayerbot.HealerSightWalk` | no line | `1` | Run healers can move to regain sight of a party member who needs healing. |
   | `TortoiseBots.Run.BlinkMindsLanding` | no line | `1` | Mages in bot-led runs check where Blink would land before using it. |
   | `TortoiseBots.Run.BodyPullFloorFilter` | no line | `1` | A tank walking out for a body pull can ignore idle enemies on another floor when neither sight nor a walkable route connects them. |
   | `TortoiseBots.Run.ChasePathCache` | no line | `1` | While bots hold near the party's fighting spot, they reuse routes for up to 250 milliseconds, check idle enemies each time, and avoid repeatedly chasing to an unreachable point. |
   | `TortoiseBots.Run.CorruptAbort` | no line | `1` | If a dungeon run finds corrupt death records, the world server stops so it can capture a crash report. Set `0` to stop only the affected run. |
   | `TortoiseBots.Run.DeepUnitYd` | no line | `5.0` | Enemies over 5 yards below both the liquid surface and the lead bot are treated as out of reach unless they attack a party bot or pet. |
   | `TortoiseBots.Run.DeferredOpenAnyStep` | no line | `1` | Bots can return to a skipped object from a later step once they have the item it needs. |
   | `TortoiseBots.Run.FightBackRangedFollow` | no line | `1` | Ranged bots and healers still move to the party's fighting spot after the tank is free to move. |
   | `TortoiseBots.Run.FollowShutDoorWaitSec` | no line | `30` | In five-player runs, each follower waits up to 30 seconds at a shut door, with a possible pause in combat. |
   | `TortoiseBots.Run.HazardRest` | no line | `1` | Bots out of combat move away from hostile ground effects, and rests can wait until affected bots are clear. |
   | `TortoiseBots.Run.HazardWalkOutFirm` | no line | `1` | With HazardRest on, bots ordered out of a ground effect move at once. If still stuck, they can stop casting, eating or drinking to try another safe spot. |
   | `TortoiseBots.Run.HoldClearOfIdle` | no line | `1` | When fighting from a marked hold point, the run can refuse chases or moves that would wake another pack. |
   | `TortoiseBots.Run.IdlePackFloor` | no line | `1` | When checking a pull or walk, bots can ignore an idle pack on another floor. |
   | `TortoiseBots.Run.IdleStallSec` | no line | `90` | An idle step can count as stalled after 90 seconds without a fight after combat ends. |
   | `TortoiseBots.Run.LedgeHold` | no line | `1` | Bots stay on their side of a marked ledge instead of chasing enemies past it. |
   | `TortoiseBots.Run.LightRestLines` | no line | `60 35 25 75 60 45` | Small-pull rests start at 60% health and 35% healer / 25% other mana and end at 75% / 60% / 45%. |
   | `TortoiseBots.Run.LootAheadInCombat` | no line | `1` | During a fight, one free damage dealer can loot a needed body about to disappear. |
   | `TortoiseBots.Run.LootAheadOnDeath` | no line | `1` | After combat, bots can loot a nearby body early if this leg still needs its item. |
   | `TortoiseBots.Run.MidBindResume` | no line | `1` | A run started with `.bot run start` inside its dungeon looks for the first remaining fight or unopened object when no start or end step was set. |
   | `TortoiseBots.Run.OwnStepsShutDoors` | no line | `1` | In five-player runs, shut doors block bot routes, including follow and formation moves. |
   | `TortoiseBots.Run.PackMopUp` | no line | `1` | If the last pack enemy stays outside the pull radius after combat, the tank can try one more pull before the run pauses. |
   | `TortoiseBots.Run.PatrolGateDirection` | no line | `1` | A patrol just outside the usual clearance can hold a pull from a fixed spot if it is coming closer or its route is unknown. |
   | `TortoiseBots.Run.PatrolGateEndPull` | no line | `1` | After a patrol wait and a second check, the tank may pull the patrol with the pack if the group is small enough and contains no protected targets. |
   | `TortoiseBots.Run.PatrolLapSec` | no line | `90` | One patrol loop is taken as 90 seconds when its route cannot be read. |
   | `TortoiseBots.Run.PatrolWaitCapSec` | no line | `1800` | The run caps its patrol waits at 30 minutes. |
   | `TortoiseBots.Run.PatrolWaitSec` | no line | `60` | The default wait for a patrol to come into pulling range is 60 seconds. The plan can specify a shorter wait. |
   | `TortoiseBots.Run.PostClearTetherYd` | no line | `12` | After a pull from a fixed spot, a fight during the next rest or wait can keep bots within 12 yards of that spot. |
   | `TortoiseBots.Run.PullStallSec` | no line | `180` | A pull can count as stalled after 180 seconds out of combat without progress, or sooner after repeated fights without progress. |
   | `TortoiseBots.Run.QuestSteps` | no line | `1` | For a quest step, bots can buy the required item, accept and turn in the quest, and wait for the object to reach the required state. |
   | `TortoiseBots.Run.RecallWalkFirst` | no line | `1` | A bot called back to the fighting spot walks before starting another cast. |
   | `TortoiseBots.Run.RepullSharedSpawns` | no line | `1` | A later pull that shares spawns with an earlier step can fight those enemies if they have respawned. |
   | `TortoiseBots.Run.RestCapExtend` | no line | `1` | A rest-to-full step can last up to three times the cap while every remaining shortfall is improving and no nearby enemy poses a threat. |
   | `TortoiseBots.Run.RestCapSec` | no line | `120` | The normal cap on a rest is 120 seconds. |
   | `TortoiseBots.Run.RestLines` | no line | `80 50 35 90 80 60` | Rests start at 80% health and 50% healer / 35% other mana and end at 90% / 80% / 60%. |
   | `TortoiseBots.Run.RestSettleMs` | no line | `4000` | Full rests and pulls with a mana requirement let the party settle at the required levels for 4 seconds without casting or drinking, subject to a time limit. |
   | `TortoiseBots.Run.RetryRefusedMove` | no line | `1` | In five-player runs, a refused plain walk by the lead bot can be retried up to three times before the run pauses. |
   | `TortoiseBots.Run.RogueShank` | no line | `1` | Rogues with an off-hand weapon can use Shank in combat, including outside runs. Set `0` to turn off that attack. |
   | `TortoiseBots.Run.SideRoomGates` | no line | `1` | At Scholomance's final boss, a bot behind a shut side-room gate fights enemies it can see or that attack it or its pet. |
   | `TortoiseBots.Run.StandHoldOwnsTank` | no line | `1` | While the tank walks back to the fighting spot, the run can hold its own attack and follow orders for that tank. |
   | `TortoiseBots.Run.StandHoldRecallSec` | no line | `6` | A party member under attack away from the fighting spot can have up to 6 seconds to return before the tank goes to help. |
   | `TortoiseBots.Run.StandPullAdoptArrival` | no line | `1` | If enemies reach the waiting spot before the tank pulls, the party can take the fight there and stay near that spot. |
   | `TortoiseBots.Run.StandPullBodyAfterLap` | no line | `1` | When the target stays out of sight, the tank can try a body pull after waiting one patrol lap. |
   | `TortoiseBots.Run.StandPullLeaveLaterRow` | no line | `1` | Once the current pull's own enemies are dead, the run can leave an out-of-combat formation member for the later step that lists it. |
   | `TortoiseBots.Run.StandPullWanderWaitSec` | no line | `20` | The tank waits up to 20 seconds at its firing spot for wandering enemies to come into range. |
   | `TortoiseBots.Run.StockPotions` | no line | `1` | A bot-led run lends free bots healing and mana potions and takes back unused ones. |
   | `TortoiseBots.Run.TetherIdleGuard` | no line | `1` | If a bot's route back to the party would wake idle enemies, it tries a safer spot or holds back. |
   | `TortoiseBots.Run.ThrownFloorNet` | no line | `1` | A knockback or pull just under a dungeon or raid floor can put an eligible bot back on that floor. |
   | `TortoiseBots.Run.TorchBodyMarginYd` | no line | `8` | When looting a torch needed by a later step, bots stay 8 yards beyond nearby enemies' detection range. |
   | `TortoiseBots.Run.WadeDepthYd` | no line | `2.03128` | Run moves can wade up to this depth. A move into deeper water needs permission to swim. |
   | `TortoiseBots.Run.WalkFloorHealthPct` | no line | `50` | The run lets a member below 50% health rest before starting a walk step. |
   | `TortoiseBots.Run.WalkMovingCapSec` | no line | `120` | A walk can count as stalled after 120 seconds of moving without getting closer to its destination. |

   #### Removed settings

   You can remove these old lines because the module no longer reads them.

   | Setting | 0.4.1 | 1.0 | What changed |
   | :--- | :---: | :---: | :--- |
   | `AiPlayerbot.DungeonRunAggroRingYd` | `20.0` | no line | The estimated call-for-help range can no longer be set here. |
   | `AiPlayerbot.DungeonRunGuardLeavesAssignedTank` | `0` | no line | This switch for raid guards respecting tank assignments is gone. |
   | `AiPlayerbot.DungeonRunPackFocusSparesTacticUnits` | `0` | no line | This switch for sparing boss-plan targets from the pack's kill mark is gone. |
   | `AiPlayerbot.GenerateFishLocations` | `0` | no line | The module no longer offers this fish location generation setting. |
   | `AiPlayerbot.JumpBackwardChance` | `0.10` | no line | The chance to jump backward can no longer be set here. |
   | `AiPlayerbot.JumpInPlaceChance` | `0.50` | no line | The chance to jump in place can no longer be set here. |
   | `AiPlayerbot.TransportTeleportType` | `2` | no line | This switch for how bots travel by boat or zeppelin is gone. |

   From the module checkout, use the tagged templates to see the full comparison:
   ```bash
   for name in aiplayerbot tortoisebots; do
     template="forever/conf/$name.conf.dist"
     python3 tools/conf_compare.py --old <(git show "v0.4.1:$template") --new "$template" --markdown
   done
   ```
   A file from 0.4.1 has no line for `AiPlayerbot.UpgradeStoredShipRoutes`. To get the new boat and zeppelin routes and
   the missing walking routes on your saved travel map, add `AiPlayerbot.UpgradeStoredShipRoutes = 1` to
   `aiplayerbot.conf` now. Step 10 shows the messages to expect.
9. **See what the first start will run.** It needs the `pymysql` package and access to the database: your `~/.my.cnf`, or `--db-host`, `--db-port`, `--db-user` and the password in `UPDATE_PREFLIGHT_DB_PASS`. If it cannot read the databases, it says `NOT CHECKED` and exits with code 3.
   ```bash
   python3 "${CORE:?}/src/modules/TortoiseBots/tools/module_update_preflight.py" --world stopped \
     --db-defaults ~/.my.cnf --source-dir "${SRC:?}" --worldserver-conf "${CONF:?}/worldserver.conf" \
     --world-db "${WORLD_DB:?}" --characters-db "${CHARACTERS_DB:?}" --hotfixes-db "${HOTFIXES_DB:?}"
   ```
   Look for `CHECKED` and the list of pending module files, or a message that none would run. `NOT CHECKED` names what it could not read. If you apply SQL by hand and have no include rows, skip this check here and in step 11.
10. **Start worldserver, then bnetserver.** With the updater enabled, the core applies pending SQL from the core and the module before the world opens. This first start can take several minutes. Do not interrupt it.

    <a id="first-start-after-an-update"></a>

    Allow extra time for the bot travel map on the first start after an update. If it has to rebuild, the log shows
    progress about every 15 seconds while it checks for redundant paths.

    After updating the extracted client data, empty `ai_playerbot_travelnode_path`, `ai_playerbot_travelnode_link` and
    `ai_playerbot_travelnode` in the world database before starting so the travel map is built again.

    To add missing outdoor walking routes to a saved map, set `AiPlayerbot.UpgradeStoredShipRoutes = 1` in `aiplayerbot.conf`
    with `AiPlayerbot.GenerateTravelNodes = 1` and restart. The same setting updates old or missing boat and zeppelin routes.
    The repair tries groups with a start area or capital first. If time runs out while a start area still has no walk
    to a capital of its side, the server gives those routes up to 120 more seconds and logs that once. The server saves
    its progress and resumes unfinished work at the next start. No action is needed.

    The ship upgrade decides each link on its own. An old link of a ship is replaced only when the new map has a ride of
    the same ship between the same two stops in the same direction. A boarding link between a stop and its dock goes when
    no kept link uses it any more. All other old links are kept. A stop without a walkable dock, or a new dock that no
    walking route reaches, gets no new ride, and the other stops and ships are still upgraded. A ride needs a walk to the
    dock where bots board and a walk away from the dock where they land. A saved ride counts only when its route gets a
    bot to the place where the ship stops; otherwise it is written again, or the old links stay. A later start with the
    setting still at `1` checks each ride again. It adds the rides of a dock that has got its walk since, and changes
    nothing when all are saved.
    This check builds the ship docks in memory and searches again for a walk to each new dock that had none.

    The ship route count includes any old links kept. The dock count shows how many of the stops checked had walkable
    docks. When checking a new build, look for an incoming and an outgoing walk link at each dock.
    The first build still saves the map with zero ship links. Check the extracted `mmaps` and restart with
    `AiPlayerbot.UpgradeStoredShipRoutes = 1` to retry. If the upgrade failed, check the logged reason before retrying.

    | Log line | Meaning |
    | :--- | :--- |
    | `Updating World database...` (and the other databases) | The updater is at work. |
    | `>> Applying update "..."` | A new file runs. |
    | `>> Re-hashing update "..." (only comment lines changed)` | Normal: nothing is run. |
    | `>> Reapplying update "..."` | The core runs a changed file again. Normal if the start goes on. |
    | `TortoiseBots: N settings are missing in the conf and use their defaults` | The module summarizes missing settings. Their names appear at debug log level. |
    | `Applying of file '...' to database '...' failed` or `Could not update the ... database` | **The update failed** and the server stops. Keep the log and go back (below). |
    | `TortoiseBots: AhBot seller paused: sell round table missing, apply the characters migrations` | Apply the seller migration in step 7. |
    | `World initialized in ...` | Core initialization finished. The bot travel map loads or builds next. |
    | `TortoiseBots: building the bot travel map; it can take several minutes.` | The server is building a travel map from scratch. |
    | `TortoiseBots: removing useless travel paths on map <map>, pass <pass>: <done>/<total> nodes done.` | The bot travel map is still building. |
    | `TortoiseBots: outdoor walk repair will spend up to 120 more seconds on start areas.` | At least one start area still needs a walk to a capital of its side. The server continues the search. |
    | `TortoiseBots: outdoor walk repair added ...` | The server reports bridges added, separate groups and time spent. Each of those groups (five or more nodes, or a start node) has a log line with its nodes and nearest distance. A start with no walk to a capital of its side has its own line. |
    | `TortoiseBots: outdoor walk repair saved its progress and will continue at the next start.` | The remaining work resumes on its own at the next start. |
    | `TortoiseBots: stored ship routes: N new links, M old links kept.` | The ship upgrade is done. It can name stops without a walkable dock: there is nothing to do, bots use the other stops, and trying again does not help. `Nothing to change.` means the routes were already saved. `R full rides replaced.` means that R saved rides could not be followed; their new ones are part of the N new links. |
    | `TortoiseBots: could not upgrade the stored ship routes: ...` | The old ship links are kept. Fix the reason in the line, then start again with the setting at `1`. Unknown maps: extract the client data again. Missing travel tables: apply the module SQL. No usable ship routes: check the extracted `mmaps`. The database did not confirm: look for database errors earlier in the log. No free travel node IDs: empty the three travel tables, as above, so the map is built again. |
    | `>> Dropped N walk links ...` | Normal on the first start after an update: these saved links cannot be walked, because their path stays at one point, or starts or ends more than 20 yards from the place it should join. |
    | `TortoiseBots: ship routes: N links, D of P docks` | A build or update report. Shows any old links kept. |
    | `TortoiseBots: bots will not use boats in their travel routes.` | Paths exist and there are zero ship links. |
    | `TortoiseBots: N dungeon settings in your file differ from the tested defaults: ...` | Old dungeon lines in your config files differ from the tested defaults; see [Defaults that changed since the last release](#defaults-that-changed-since-the-last-release). Nothing was changed. |
    | `(worldserver-daemon) ready...` | Server startup finished. |

11. **Check that it worked.** Go through [Checking the build](#checking-the-build). If you use the updater, rerun
    step 9 with `--world running` and verify it reports `ALLOW` with no module SQL files pending. Export `links.tsv`
    as shown below and compare it with the counts saved in step 2. Then log in and check one character and one bot.
    ```bash
    python3 "${CORE:?}/src/modules/TortoiseBots/tools/start_verdict.py" --log startup.log --links links.tsv --mode update \
      --before "${BACKUP:?}/before.tsv"
    ```

### Checking startup and saved ship links

Set the names from the start of [Updating](#updating) in this shell first (`CORE`, `WORLD_DB`, `BACKUP` and the rest;
each command below stops if a name it uses is empty). Keep a worldserver log from before `Updating World database...`
through `(worldserver-daemon) ready...` or failure. After the start, export the counts to `links.tsv`. The query
includes a row even when a ship type has zero links.

```bash
( set -eu
  mysql --batch "${WORLD_DB:?}" > links.tsv <<'SQL'
SELECT 3 AS type, COUNT(*) AS `count` FROM ai_playerbot_travelnode_link WHERE type = 3
UNION ALL
SELECT 7 AS type, COUNT(*) AS `count` FROM ai_playerbot_travelnode_link WHERE type = 7;
SQL
)
```

```bash
python3 "${CORE:?}/src/modules/TortoiseBots/tools/start_verdict.py" --log startup.log --links links.tsv --mode first
```

- Use `first` for a new travel map that must build and save, and `again` for a start that must load a saved map.
- For `update`, use the counts saved in step 2 with `--before`, as shown in step 11. The map can load or rebuild.
  To check each direction between docks, use the detailed query below for both files. Save the first file before the
  update. A smaller total passes only when the log says the upgrade replaced old links.
- Repeat `--log` for consecutive parts of a capture, in order. If it contains several starts, select one with `--start N`
  and use the link counts from that start.
- The tool reads only the supplied files. It reports readiness, crashes, SQL failures, travel map evidence, and ship counts.
  It lists skipped travel points by map as information. The exit codes are 0 for PASS, 1 for FAIL, and 2 for NOT SEEN.

```sql
SELECT type, node_id, to_node_id, `object`
FROM ai_playerbot_travelnode_link WHERE type IN (3, 7)
ORDER BY node_id, to_node_id;
```

To check outdoor walking routes, save these two queries as `nodes.tsv` and `edges.tsv` from the same start.

```sql
SELECT id, map_id, name FROM ai_playerbot_travelnode ORDER BY id;
SELECT node_id, to_node_id, type FROM ai_playerbot_travelnode_link ORDER BY node_id, to_node_id;
```

```bash
python3 "${CORE:?}/src/modules/TortoiseBots/tools/start_verdict.py" --log startup.log --links links.tsv --mode first \
  --nodes nodes.tsv --edges edges.tsv
```

The tool lists walking groups outside the largest group on each of the two continents. Separate groups can include islands
served by ships. It fails the startup verdict if any of the six original start areas lacks an outbound walking route to
a capital of its faction. It identifies starts and capitals by their saved node names.

### Dungeon routes you changed

This is about plan rows you edited yourself (`ai_dungeon_*`, `ai_boss_stand`, `ai_boss_tactic`).

- **Newer route files check the rows they expect to replace.** If those rows differ, the file skips its route changes. Later updates skip if their own checks find differences. The server logs recorded skips at startup, one line per file: `dungeon <map>: rows differ from the shipped ones (your edit, or another core than the pinned one), so the update <file> was not applied`. You can also run `SELECT * FROM ai_route_skip WHERE skipped = 1;` in the world database.
  Route updates with a 0.01 tolerance on decimal values accept small rounding changes from a database dump.
- The City of Dalaran world update `2026_12_28_04` moves the first Circle firing stand to the dry ramp.
- The Sunken Temple world update `2026_12_28_14` adds 18 walk points in leg 5, for 4464 steps and 102 pulls.
- The Dire Maul North world update `2026_12_28_14` adds crowd control to the Reaver room in the 196-step, 75-pull route.
- The route files of 25 December 2026 for Lower Blackrock Spire, Scholomance, Shadowfang Keep and Blackfathom Deeps
  compare the rows too. The server names those four updates when they skip. If the rows already match the shipped
  routes, the updater clears the skip notice. This includes Lower Blackrock Spire and Scholomance with their
  26 December route updates already applied.
- **Updating directly from 0.4.1 with the database updater and the original route table layout.** This one update
  saves all your changes to shipped routes and boss rules, then switches them off and installs the new routes.
  This includes edits to parts the new routes would otherwise leave alone. The backup queues startup warnings for
  changed plans and bosses, including your own keys that a later file uses.
  Rounding from a restored dump can also trigger a warning. For each named plan or boss the startup notice says:
  `Your own changes to <name> before the update are saved in the tables ai_route_upgrade_*. Compare them with
  the rows in use now and put back only what is missing.` Your own plans and bosses stay in use unless a later
  file uses the same keys.
- **If you already updated to 1.0.0-pre.1**, rows that release replaced can only be recovered from your earlier
  backup. The new updater keeps edits made after that update. If you started the earlier update and it stopped,
  keep your earlier backup. Automatic route backup applies only before any newer route file has run.
- **If the updater still shows 0.4.1 but any route table columns differ from that release**, the backup step leaves the
  route rows alone and queues one startup warning. The updater still runs any other files it records as pending.
- **Manual updates without updater history** skip this backup step, so save your own route rows before applying SQL:

  ```bash
  ( set -eu
    dump=$(mktemp ./route-edits.sql.part.XXXXXX)
    trap 'rm -f -- "$dump"' EXIT
    mysqldump "${WORLD_DB:?}" ai_dungeon_plan ai_dungeon_leg ai_dungeon_leg_need ai_dungeon_step ai_dungeon_step_unit \
      ai_dungeon_boss ai_boss_stand ai_boss_tactic > "$dump"
    mv -- "$dump" route-edits.sql
    echo "Route backup complete: route-edits.sql"
  )
  ```

- **The update from 0.4.1 to 1.0.0-pre.1 can stop at Blackrock Depths.** Later releases fix this for direct updates
  with the database updater. In 1.0.0-pre.1 a local route edit can cause `Duplicate entry 'blackrock_depths-...'`
  for the file `2026_12_22_02`. The way out:

  1. Stop the server and make sure you have the backup from step 2.
  2. Run this in the world database. The first two lines keep a copy of your rows:

     ```sql
     CREATE TABLE my_blackrock_steps AS SELECT * FROM ai_dungeon_step WHERE plan = 'blackrock_depths';
     CREATE TABLE my_blackrock_units AS SELECT * FROM ai_dungeon_step_unit WHERE plan = 'blackrock_depths';
     DELETE FROM ai_dungeon_step_unit WHERE plan = 'blackrock_depths' AND leg IN (1, 2, 3, 4, 9);
     DELETE FROM ai_dungeon_step WHERE plan = 'blackrock_depths' AND leg IN (1, 2, 3, 4, 9);
     ```

  3. Start the server again. The update goes on and brings the new route.

  Delete the rows only after the update has stopped there. Deleting them before the update does not help.
- **The update to 1.0.0-pre.1 can also stop at Uldaman or Zul'Farrak if you added route rows.** The log names the
  row, for example `Duplicate entry 'uldaman-10-6'` for leg 10, step 6 of Uldaman. A step can have enemy rows of its
  own, so save both, delete both and start the server again. Repeat for each added row the log names. For the example
  above, run:

  ```sql
  SELECT * FROM ai_dungeon_step WHERE plan = 'uldaman' AND leg = 10 AND seq = 6;
  SELECT * FROM ai_dungeon_step_unit WHERE plan = 'uldaman' AND leg = 10 AND seq = 6;
  DELETE FROM ai_dungeon_step_unit WHERE plan = 'uldaman' AND leg = 10 AND seq = 6;
  DELETE FROM ai_dungeon_step WHERE plan = 'uldaman' AND leg = 10 AND seq = 6;
  ```

**Going back to the shipped rows.** Use these steps after a fresh install or an update. This removes your edits
in **every** dungeon, so copy the rows you want to keep first. With the server stopped and the names of
[Updating](#updating) set, empty the plan tables and run the SQL files that fill them again, in name order:

```bash
( set -eu
  cd "${SRC:?}/sql/tortoisebots/world"
  for table in ai_dungeon_plan ai_dungeon_leg ai_dungeon_leg_need ai_dungeon_step ai_dungeon_step_unit ai_dungeon_boss ai_boss_stand ai_boss_tactic ai_route_skip; do
    mysql "${WORLD_DB:?}" -e "DELETE FROM $table"
  done
  for file in $(grep -lE 'ai_(dungeon_|boss_stand|boss_tactic)' *.sql | LC_ALL=C sort); do
    mysql "${WORLD_DB:?}" < "$file"
  done
  echo "The shipped routes are back"
)
```

### Going back

This returns the server to the moment of the backup: everything played since then is lost. Allow time: reloading the databases can take 20 minutes or more.

1. Stop worldserver and bnetserver.
2. Set the names from the start of [Updating](#updating) again. `BACKUP` is the folder step 2 made: write its name out, for example `BACKUP=~/tortoisebots-backup-2026-01-31`, with your date.
3. Replace all four databases. They are dropped first: loading a backup over an updated database leaves the new tables behind. Nothing is dropped unless the backup is complete.
   ```bash
   ( set -eu
     test -f "${BACKUP:?}/complete"
     for db in "${AUTH_DB:?}" "${CHARACTERS_DB:?}" "${WORLD_DB:?}" "${HOTFIXES_DB:?}"; do
       test -s "${BACKUP:?}/db/$db.sql"
     done
     for db in "${AUTH_DB:?}" "${CHARACTERS_DB:?}" "${WORLD_DB:?}" "${HOTFIXES_DB:?}"; do
       mysql -e "DROP DATABASE IF EXISTS \`$db\`"
       mysql < "${BACKUP:?}/db/$db.sql"
     done
     echo "Databases are back"
   )
   ```
4. Put back the programs, the config files and the SQL folder. The SQL folder of the update is kept beside it under a dated name.
   ```bash
   ( set -eu
     test -f "${BACKUP:?}/complete"
     cp -a "${BACKUP:?}/bin/." "${BIN:?}/"
     cp -a "${BACKUP:?}/conf/." "${CONF:?}/"
     core="$(cat "${BACKUP:?}/core-version")"
     module="$(cat "${BACKUP:?}/module-version")"
     git -C "${CORE:?}" checkout "${core:?}"
     git -C "${CORE:?}/src/modules/TortoiseBots" checkout "${module:?}"
     if [ -d "${SRC:?}/sql" ]; then
       mv "${SRC:?}/sql" "${SRC:?}/sql.updated-$(date +%Y-%m-%d-%H%M%S)"
     fi
     cp -a "${BACKUP:?}/sql" "${SRC:?}/sql"
     echo "Files are back"
   )
   ```
5. Start the server. It must not apply any update. The realm can show as offline for a few minutes, until the bots have loaded; then log in.

### Checking before a restart

With the names from the start of [Updating](#updating) set in this shell, if you have copied new SQL under a world
that is still running, check whether a restart would run it:

```bash
python3 "${CORE:?}/src/modules/TortoiseBots/tools/module_update_preflight.py" --world running \
  --db-defaults ~/.my.cnf --source-dir "${SRC:?}" --worldserver-conf "${CONF:?}/worldserver.conf" \
  --world-db "${WORLD_DB:?}" --characters-db "${CHARACTERS_DB:?}" --hotfixes-db "${HOTFIXES_DB:?}"
```

It only reads the core updater's tables (`updates_include`, `updates`) in the world, characters and hotfixes databases, and applies the updater's own rules to work out which module SQL files it would run at the next start. It never changes a database or stops a service. `ALLOW` (exit 0): the updater would run no module file, so restart. `REFUSE` (exit 1): it names each file the updater would run (not applied yet, changed, or a copy of an applied file that is still there), or the database it could not read (no connection, or no `updates_include` row). Then stop the world and start it as an offline update, so the updater applies the files at start, or apply them by hand and run the check again.
- `--source-dir` is the worldserver's `SourceDirectory` as a path on this machine. The check then reads the copied files in `sql/tortoisebots/<database>`, which the updater really runs, and the other included folders. A running world requires this path because a stale or empty checkout could hide pending SQL. The old `--sql-dir` checkout override is no longer accepted. With `--world stopped` the same files are read when `--source-dir` is given: `CHECKED` (exit 0) lists what the next start will run. Without it, or when a database cannot be read, it says `NOT CHECKED` (exit 3): nothing is known about the SQL.
- `--worldserver-conf` reads `Updates.Redundancy`, `Updates.AllowRehash` and `Updates.ArchivedRedundancy` from `worldserver.conf` and the `worldserver.conf.d` folder beside it, and no other key. Without it the core defaults (1, 1, 0) are assumed. A `TC_UPDATES_*` environment override set on the worldserver itself is not visible to the check.
- Each of the three databases needs its `updates_include` row from [Delivering it through the core updater](#delivering-it-through-the-core-updater), including `('$/sql/tortoisebots/hotfixes', 'RELEASED')` in the hotfixes database ([`forever/sql/README.md`](../../forever/sql/README.md)). Without the row the check refuses every time, because the updater never delivers those files; a server that applies the SQL by hand has no such row and cannot use this check.
- Use a private MySQL option file (owner-only permissions) with the user, password and host in a `[client]` section. For interactive use, `--ask-pass` prompts once without echo. Automation can also supply `UPDATE_PREFLIGHT_DB_PASS`. An explicit password overrides the environment, which overrides the option file. The legacy `--db-pass` still works but warns because process listings can expose it.
- Use `--db-host` and `--db-user` to override connection settings. The database names default to `world`, `characters` and `hotfixes` (`--world-db` and so on). It needs the `pymysql` package.

`.tb unported` lists the engine services the build still lacks.
