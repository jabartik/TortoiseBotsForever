---
id: server-log-messages
title: Server log messages
category: server
summary: Common TortoiseBots log messages, what they mean, and what to do about them.
tags: [server, logging, troubleshooting]
relates_to:
  - server-install
  - server-configuration
  - server-dashboard
  - server-settings-logging
  - server-settings-performance
---

# Server log messages

Start with the worldserver console or `Server.log`. Look in `LogsDir` from
`worldserver.conf`. If it is empty, look in the server's working folder.
If you changed `Appender.Server`, check its file name. Database errors can
also go through `Logger.sql.sql`. Check its appenders in `worldserver.conf`.
The dashboard program writes `dashboard.log` in its data folder.

An info line reports status, a warning flags a condition to review, and an error reports a failure.

`Logger.tortoisebots` sends module messages at info level and above to the
console and server log by default. Some module lines use the core's server
and SQL categories. Search by message text to find the entries on this page.
Replace `Server.log` with the path to the log you want to search.

```sh
grep -E -e 'TortoiseBots[: (]|BotMgr:|BotSession:' \
  -e 'AI Playerbot is Disabled|Bot configuration read from|AiPlayerbot[.]RandomBotFactionRatio' \
  -e 'bot .+ (entered|left) the world|ai_dungeon_(plan|step):' Server.log
```

For a report, send the full message and the lines just before and after it
from the unfiltered log. Include the `.tb version` line, the time, what was
happening, and whether it repeats. For dashboard problems, include the matching
lines from `dashboard.log`. Remove names, account and character IDs, addresses,
and passwords before sharing.

## Start of the server

See [Checking the build](install.md#checking-the-build) for the first module
messages and [First start after an update](install.md#first-start-after-an-update)
for the database updater messages.

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| `TortoiseBots <version>: <state>` | info | `<version>` is what `.tb version` reports, with the module's commit and the core's commit. `<state>` is `enabled` or `disabled`: whether bots are on. | Check `TortoiseBots.Enable` if the status is unexpected. |
| `Bot configuration read from <path>.` | info | The bot engine opened this settings file. | Nothing. Use the path to check which file it read. |
| `AI Playerbot is Disabled. No configuration file at <paths>.` | info | The engine could not read a settings file at the paths it tried. | Install `aiplayerbot.conf` as shown in [Configuration](configuration.md). |
| `AI Playerbot is Disabled in aiplayerbot.conf` | info | `AiPlayerbot.Enabled` is off. | Nothing if intended. Set it to `1` if you want the engine to run. |
| `TortoiseBots: config reload: <path> could not be read again; the reloaded keys keep their values.` | error | The reload could not read the engine settings file. The settings it tried to reload keep their old values. | Fix the path or file access and retry. |
| `AiPlayerbot.RandomBotFactionRatio <n> is out of range (0-100), clamping to <n>` | error | The pool uses `0` or `100` in place of the out-of-range faction percentage. | Set a value from `0` to `100`. |
| `TortoiseBots: run tuning clamped (<settings>); a value outside its range is clamped, never refused` | warning | The module adjusts out-of-range settings and uses defaults for values it cannot use. | Check the listed settings against the shipped template. |
| `TortoiseBots: building the bot travel map; it can take several minutes.` | info | The saved travel map is empty, so the engine is building it. | Wait for startup to continue. |
| `TortoiseBots: travel map build produced 0 nodes; the store remains empty and the next start will build again.` | info | The build had no travel points to save. | Report it, with the lines around it. |

## Bot characters and login

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| `BotMgr: login started for <guid> (account <n>)` | info | The module started reading the character for login. | Nothing. The world entry appears in a later line. |
| `bot <name> entered the world on map <n>`<br>`bot <name> left the world` | info | A bot finished entering or left the world. | Nothing. |
| `BotSession: logout asked for <guid> (<reason>)` | info | The module requested a logout. The reason appears in parentheses. | Nothing if the logout was expected. |
| `BotSession: could not initialize the login query set`<br>`BotSession: login refused, missing result for <query>`<br>`BotSession: character <guid> did not load` | error | The login queries could not be prepared, or the core login did not load the character. | Check the nearby database and login errors. Report it if it repeats. |
| `BotMgr: engine for <name> not started: <reason> (basic follow and assist continues)` | error | The bot stays on basic follow and assist. | Read the reason. If it names the settings file, check the path and `AiPlayerbot.Enabled`. Report other repeated failures. |
| `BotMgr: engine for free bot <name> not started: <reason> (it stands where it is)` | error | The free bot stays where it logged in or became free. | Read the reason. If it names the settings file, check the path and `AiPlayerbot.Enabled`. Report other repeated failures. |
| `TortoiseBots: the pool startup refill did not start: <reason>` | warning | The module could not start creating characters to refill the pool at startup. | Check the reason and nearby database errors. |
| `TortoiseBots: pool create: the core refused to create <name> (race <n>, class <n>): <reason>; that race is not rolled again in this job` | error | The creation job skips that race for the rest of this job. | Check the reason. Report it if the pool cannot fill. |
| `TortoiseBots: dismissed hire <n> still sits in a party of others; its character waits until taking it out is safe` | warning | The module delays deleting the dismissed hire while it holds a party seat. | Nothing. The module checks again later. |
| `TortoiseBots engine: dropped a malformed packet while updating bot <name>`<br>`TortoiseBots engine: dropped a malformed packet in the teleport acknowledgement of bot <name>` | error | The engine rejected an unreadable packet during an update or a teleport. | Report it, with the lines around it. |

## Groups and dungeons

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| `BotMgr: the party made for <name> was disbanded again: the core refused to add <name>` | error | The core refused the bot. The module removed the new party it had just made. | Report it, with the lines around it. |
| `TortoiseBots: Group Finder: the engine configuration is not loaded; no bot lists a group until it is`<br>`TortoiseBots: Group Finder fill: the engine configuration is not loaded; the fill is off until it is`<br>`TortoiseBots: bot LFG: the engine configuration is not loaded; no crew forms until it is` | error | Written at the end of a server start, only when the engine settings are still not loaded then. Listing, filling, or forming bot groups waits for them. | Find the earlier engine warning. Check the settings file path and `AiPlayerbot.Enabled`. |
| `TortoiseBots: plans not reloaded: run(s) in progress (<names>); use .tb plan reload after they end` | warning | An active run is still using the loaded plans. | Wait until the runs end, then use `.tb plan reload`. |
| `TortoiseBots: the dungeon plans kept after <command> (<reason>)` | warning | The reload was refused. The old plans still apply. | Check the reason and the earlier plan or database errors. |
| `ai_dungeon_plan: plan '<name>' refused: <reason>`<br>`ai_dungeon_step: plan '<name>' leg <n> seq <n> (<kind>) skipped (<reason>)` | error | The loader rejected a plan or step. | If you edited the plan, check the row and the reason. For shipped plans, report it, with the lines around it. |
| `TortoiseBots run: <name> did not rejoin its run party at login (<reason>): the next run start re-adds it` | info | The bot could not rejoin at login. The module kept its entry for the next run. | Nothing. |
| `TortoiseBots run: <name> did not rejoin its run party at login (<reason>): the entry is dropped` | info | The bot could not rejoin at login. The module removed its entry. | Check the reason if you expected the bot to rejoin. |

## Dashboard

See [Dashboard settings](dashboard.md#module-settings) for the paths and ports.

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| `TortoiseBots: observability dashboard not found (<path>); put <file> next to worldserver or set TortoiseBots.Dashboard.Bin to start it automatically` | info | The server could not find the dashboard program. | Install it at the given location or set `TortoiseBots.Dashboard.Bin`. |
| `TortoiseBots: observability dashboard '<path>' is not executable (run chmod +x); it was not started` | error | The file exists, but the server cannot run it. | Give the dashboard program execute permission. |
| `TortoiseBots: failed to start the observability dashboard '<path>' (error=<n>)`<br>`TortoiseBots: failed to start the observability dashboard '<path>' (<reason>)` | error | The operating system refused to start the program. | Check the error and the program path. Report it if the cause is unclear. |
| `TortoiseBots: ports <n>-<n> are all used by other programs or by this server; the dashboard was not started. Set TortoiseBots.Dashboard.HttpPort to a free port.` | error | The server found no free HTTP port in the range it tried. | Set `TortoiseBots.Dashboard.HttpPort` to a free port. |
| `TortoiseBots: port <n> is used by another program; the dashboard uses port <n> instead`<br>`TortoiseBots: port <n> is one this server opens itself (WorldServerPort, Ra.Port, SOAP.Port or StatusServer.Port); the dashboard uses port <n> instead` | info | The preferred HTTP port is reserved or in use. | Open the dashboard on the port named at the end. |
| `TortoiseBots: started the observability dashboard (<path>, bind <address>) -> http://localhost:<n>/dashboard (log: <path>)` | info | The server launched the dashboard and printed its URL and log path. | Open the printed URL. |
| `TortoiseBots: cannot resolve dashboard host '<host>' (<reason>); the dashboard gets no data` | error | The server could not look up the address for the dashboard feed. | Check `TortoiseBots.Dashboard.Host`, then reload the config. |
| `TortoiseBots: dashboard socket failed (<reason>); the dashboard gets no data` | error | The server could not open or configure the UDP socket for the feed. | Check the socket error. Report it, with the lines around it, if it repeats. |
| `TortoiseBots: cannot create the dashboard icon cache <path> (<reason>); its activity counters will not persist` | warning | The launcher could not create the cache folder in the dashboard's data directory. | Check the path and give the server write access. |
| `TortoiseBots: cannot write the dashboard item file <path>`<br>`TortoiseBots: cannot write the dashboard <kind> file <path>` | error | The module could not open a temporary dashboard data file for writing. | Check the parent folder, write access, and free space. |
| `TortoiseBots: dashboard run summary not written to '<path>' (retrying; the Dungeon runs tab misses it until it lands)` | info | The summary write failed. The module will try again. | Check the run summary folder, write access, and free space. |
| `TortoiseBots: dashboard run summary '<name>' dropped after <n> attempts (the Dungeon runs tab misses it)` | info | The module stopped retrying this summary. The run is missing from the tab. | Fix the folder or disk problem so later summaries can be saved. |

## Performance

See [Performance](settings/performance.md#naming-the-step-behind-a-stall) for
the fields and thresholds. A dash in a field means no value was recorded.
Slow path search lines also show the endpoints, distance, and result.

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| `TortoiseBots: BOTPERF passUs=<n> maxUs=<n> ticks=<n> coreMs=<n> bots=<n> engines=<n> owned=<n> mastered=<n> free=<n> pool=<n> paths=<n> travel=<n> worst=<work>` | info | About every 30 seconds, the module logs timing, bot counts, and the slowest work it measured. `passUs` and `maxUs` are in microseconds. | Nothing during normal play. Include it when reporting slow ticks. |
| `TortoiseBots: BOTSLOW ms=<n> bot=<name> guid=<n> map=<n> phase=<phase> step=<step> detail=<detail> queue=<n> checks=<n>` | info | A bot update or part of it finished over the slow-step threshold. `step=total` means the full update was slow. | Nothing for a single slow step. If it repeats, include the full line in a report. |
| `TortoiseBots: BOTSLOW bot=<name> step=<step> map=<n> instance=<n> created=<n> ms=<n>` | info | Part of a teleport took longer than the threshold. `created=1` means the destination map or instance was missing from memory before the teleport. | Nothing for an occasional map load. Include repeated delays in a report. |
| `TortoiseBots: BOTPASS ms=<n> top=<summary>` | info | A full bot pass finished over the slow-step threshold. `top` lists up to six phase and step pairs by total time, each with a count. | Include it with nearby slow-step lines if the server keeps stalling. |
| `TortoiseBots: BOTHANG ms=<n> bot=<name> guid=<n> map=<n> phase=<phase> step=<step> detail=<detail> queue=<n> checks=<n>` | warning | The watchdog saw a bot pass that was still running past the watchdog threshold. | Report it, with the lines around it. |

## World Thread hangs

`World Thread hangs ... forcing a crash!` is written by the core when the world thread stops answering for the
core's 60-second freeze limit, and the core then stops the server. When the machine is out
of RAM and swaps, the world thread cannot finish its work in time; so check the memory and swap use first. With free
memory left, the line has another cause: please report it with the lines before it.

When memory is short, this helps, in this order:

1. More RAM: at least 12 GB for the world server and database on one machine with the shipped settings,
   16 GB recommended.
2. Move the database to another machine.
3. Restart the database after the first import.
4. Lower `TortoiseBots.Pool.TargetOnline` (shipped `20`), or set `TortoiseBots.Pool.Enable = 0` to stop the pool.

The world itself takes about 6 GB. The shipped 20 free bots add up to about 1.8 GB (measured on our test servers), so
`TortoiseBots.Pool.Enable = 0` helps, but alone does not make a small server large enough. Keep the core's low-memory defaults `GridUnload = 1` and
`BaseMapLoadAllGrids = 0`; keeping all base maps loaded (`GridUnload = 0` with `BaseMapLoadAllGrids = 1`) costs
more memory, not less. See [Memory and swapping](settings/performance.md#memory-and-swapping).

## Database

See [Database installation](install.md#database) for how to apply the module's SQL.

| Log line | Level | What it means | What to do |
| :--- | :--- | :--- | :--- |
| ``TortoiseBots: world table `<table>` is missing, or lacks a column this query names: not read``<br>``TortoiseBots: world table `<table>` is missing, or lacks a column this write names: not written`` | error | The module skipped a read or write because the world schema check failed. | Check that the named table and its module updates are in the world database. |
| ``TortoiseBots: TortoiseBots.Pool.Enable is on but `<table>` or `<table>` is missing or lacks a column: the bot pool is off. Apply forever/sql/characters/2026_11_20_01_tb_pool.sql, 2026_11_20_02_tb_pool_rows.sql and 2026_11_26_01_tb_pool_lineage_claim.sql.`` | error | The pool cannot use its registry tables. | Apply the listed characters updates. |
| ``TortoiseBots: TortoiseBots.Commander.KeepBindings is on but `<table>` is missing or lacks a column: commander bindings are not persisted. Apply forever/sql/characters/2026_11_20_00_tb_commander_binding.sql.`` | error | Commander bindings cannot be saved to the characters database. | Apply the listed characters update. |
| `TortoiseBots: the hire ledger tb_hire is missing; the hire is refused (apply forever/sql/characters/2026_11_25_01_tb_hire.sql)` | error | The module refused a hire because it cannot record it. | Apply the listed characters update. |
| `TortoiseBots: the guild bot claims could not be read: no bot's items are sold or destroyed and no pool reset or purge runs until they are` | error | The module pauses those operations while it cannot check which bots a guild holds. | Check nearby characters database errors. |
| ``TortoiseBots: `ai_playerbot_texts` is missing from the world database; bot texts answer empty``<br>``TortoiseBots: `ai_playerbot_help_texts` is missing from the world database; help topics answer nothing`` | warning | Bot text or help topics are missing because the relevant world table is missing. | Apply the world update for the table named in the line. |
| `TortoiseBots: ai_playerbot_zone_level is missing; using uncached area levels` | error | The server calculates area levels in memory because the world cache table is missing. | Apply the world update for the named table. |
| ``ai_dungeon_plan: `interrupt_spells` is missing (apply the module's world migration); the interrupt order sees no listed casts`` | error | Dungeon plans load, but their lists of spells to interrupt are empty. | Apply the world update that adds `interrupt_spells`. |
