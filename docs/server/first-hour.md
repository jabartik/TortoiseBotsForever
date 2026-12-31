---
id: server-first-hour
title: Your First Hour with TortoiseBots
category: server
summary: Prepare the files, start the server, check the bot pool, try a dungeon and shut down safely.
tags: [server, getting-started, startup, pool, dungeon]
relates_to:
  - server-install
  - server-configuration
  - server-bot-pool
  - play-getting-started
  - server-dashboard
  - server-log-messages
---

# Your First Hour with TortoiseBots

Use this guide after [building and installing the server with the bot engine](install.md#quick-build).

## 1. Put the files in place

Find the folder that holds `worldserver.conf`. Copy the installed templates to these live paths,
without `.dist` in either name.

| Template | Live path from that folder |
| :--- | :--- |
| `worldserver.conf.d/tortoisebots.conf.dist` | `worldserver.conf.d/tortoisebots.conf` |
| `worldserver.conf.d/aiplayerbot.conf.dist` | `aiplayerbot.conf` |

If a template is missing, check the install folder and [configuration file instructions](install.md#configuration-files).

On a fresh install, [import the core databases and restart the database service](install.md#first-import-on-a-fresh-install)
before adding any module SQL. Set [the realm and client login settings](install.md#realm-and-client-login).
The default realm in ForeverCore 0.1.45.2 needs `RealmID = 70` in `worldserver.conf` before it can start.

Follow [SQL delivery](install.md#delivering-it-through-the-core-updater) for all three folders under `forever/sql/`.
With the updater, check for the copied files under `<SourceDirectory>/sql/tortoisebots/` and the matching
`updates_include` row in each database. If you apply SQL by hand, [use the matching databases](install.md#applying-a-file-by-hand).

## 2. Start the server

Start `worldserver` and watch its console. With the updater on, it shows which new SQL files it applies.
Look for `Bot configuration read from` with the path you set up, and `TortoiseBots: engine configuration loaded in`.
The `loaded in` line comes only after the travel map is built. With the databases already imported, the server
took 7 to 11 minutes from startup to `ready` in tests.
If the world is ready and there is no `loaded in` line, check the path, file access and `AiPlayerbot.Enabled = 1`.

An empty travel map logs `TortoiseBots: building the bot travel map; it can take several minutes.`
It reports progress while removing unused paths. Leave the server running until the map is saved and
`(worldserver-daemon) ready...` appears. Stopping during the build means it has to build again.
If startup stops, read the first SQL or travel map error in the [server log](log-messages.md#start-of-the-server).
Once the world is ready, start `bnetserver`.

For a closer check with the updater on, save the log as `startup.log` and
[export the ship-link counts](install.md#checking-startup-and-saved-ship-links) to `links.tsv`.
From the module checkout, run `python3 tools/start_verdict.py --log startup.log --links links.tsv --mode first`
after a new map build. Read the reason next to any `FAIL` or `NOT SEEN`.

## 3. Check the module and pool

In the worldserver console, enter `tb status` and `tb version`. A GameMaster can use
`.tb status` and `.tb version` in chat. Expect `TortoiseBots: enabled, ... bot session(s).`
and a version line with the module and core build details. If the commands are missing in the console,
check that you started the build with the module. If it says disabled, check `TortoiseBots.Enable`.

With the shipped settings and an empty pool, the server makes up to 50 characters at up to 30 per minute.
It schedules logins as characters become available, up to 30 per second, and aims to keep 20 pool bots online.
Enter `tb pool status` in the console to see the pool size, target and online count.
If the count stays at zero, check `TortoiseBots.Pool.Enable = 1` and the [pool startup and login rules](bot-pool.md#enabling-and-creating).

## 4. Set the population for your machine

More active bots use more CPU and memory. The [performance page](settings/performance.md) explains
how the population and loaded map areas affect memory.

For fewer free bots, lower `TortoiseBots.Pool.TargetOnline` in `tortoisebots.conf` before starting.
For a smaller reserve, lower `TortoiseBots.Pool.MaxCharacters` before the first start too.
Set `TortoiseBots.Pool.Enable = 0` to start without the pool and keep your own bots available.
Set `TortoiseBots.Enable = 0` to start without any bot services.
After starting, check the free bot count with `tb pool status` and the module with `tb status`.
If the settings did not take effect, check the live file.

## 5. Play with one bot

Use the worldserver console to create a Battle.net account with the core's account creation command.
Use the syntax shown by the console help. The console makes the account only.
For Ragefire Chasm, sign in with it in the game client and make five Undead characters there:
a warrior, a warlock, a priest, a mage and a rogue. Log into the warrior first.
If sign-in fails, check the login server, the account creation reply and the
[realm and client settings](install.md#realm-and-client-login).

With the shipped `TortoiseBots.Player.Commands = 1`, anyone can use these chat commands on their
own bots. Replace `<alt>` with one of your offline characters' names.

1. Use `.bot add <alt>` with your warlock. Expect `ok queued for login; it joins your party` and wait for it to join.
2. `.bot summon <alt>` brings it to you. Try this while both of you are out of combat.
3. `.bot follow <alt>` tells it to follow. Take a few steps to see it move with you.

If an order fails, read its reply. Check that the alt is yours and has finished logging in.
See [Your first party](../play/getting-started.md#your-first-party) for summon limits and more orders.

## 6. Try Ragefire Chasm

While the warlock is still your bot, enter `tb level <warlock> 16` in the worldserver console. Expect `is level 16`.
Log out of the warrior. Wait for the warlock bot to log out, then sign in as the warlock.
Use `.bot add <alt>` once each for the warrior, priest, mage and rogue. The shipped `TortoiseBots.Player.MaxBots = 4` lets all four join.
For each online bot, enter `tb level <alt> 16` in the console and check the same level reply.
In chat, use `.bot role <warrior> protection` and `.bot role <priest> holy`. Check for `ok` with the tank and healer roles.
The mage and rogue deal damage alongside you. In the console, use `tb gearup <alt>` for each bot.
It also puts plain bags into the bot's empty bag slots. Check the `gearup-end` equipped count; `bags=` counts the new bags.
A run needs 12 free bag slots on each bot. If the start is refused for bags, the reply names the bot and its free slots.
Whisper that bot `t <item>` to take an item in a trade, or `destroy <item>` to destroy every stack of it in its bags;
`c` lists what it carries
([whisper words](../play/commands/whispers.md#words-that-work)).
If a command fails, check that all four alts are online in your party and out of combat, then read the reply.
See the [Ragefire Chasm guide](../play/dungeons/ragefire-chasm.md) for the route.

1. Out of combat, type `.bot dungeon rfc`. Expect `ok started` with four bots following to the meeting stone or entrance.
   Wait for all four, then walk through the portal together. If the trip is refused, check the
   [group and travel rules](../play/commands/roster-and-hiring.md#dungeon).
2. Near the entrance inside, type `.bot run start ragefire_chasm`. The bots lead the run.
   Stay close to the lead bot: a pull or boss waits while you are more than 60 yards from it.
   The reply shows the plan, state and step. If refused, check that everyone is in the same instance
   and `AiPlayerbot.DungeonSelfClear = 1`. See [Run commands](../play/commands/commander.md#player-runs-bot-run)
   for other refusals.

## 7. Check the dashboard and log

If the dashboard program was installed, open `http://localhost:8095/dashboard` on the server.
Use the address in the startup log if the port differs.
Sign in with the Battle.net e-mail and password, not the game account name. Its game account needs GM rank 2 or higher.
To give the rank, enter `account set seclevel <game account> 2 -1` in the worldserver console.
The game account made with a Battle.net account has a name like `1#1`.
Look for the bot roster. If the page does not open or stays empty, see [Dashboard help](dashboard.md#sign-in-problems).

Read the worldserver console or `Server.log` in `LogsDir` from `worldserver.conf`.
If `LogsDir` is empty, look in the server's working folder. The dashboard writes `dashboard.log`,
normally in the same folder. Bot world-entry lines are normal.
An `error 1452` line for `fk_battlenet_item_appearances` from random bots is harmless.
Check SQL update failures and bot login errors against [Server log messages](log-messages.md).

## 8. Stop and back up

In the worldserver console, enter `server shutdown 10`. Wait for the countdown, bot logouts
and the process to exit before stopping `bnetserver`. If it does not exit, check the last log lines.
Before the next update, [back up all four databases, the settings, programs and SQL](install.md#updating).
