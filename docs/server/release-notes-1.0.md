---
id: server-release-notes-1.0
title: TortoiseBotsForever 1.0 Release Notes
category: server
summary: Player changes, update settings, repairs and known limits for 1.0.
tags: [release, upgrade, dungeons]
relates_to:
  - server-install
  - server-switches
  - play-dungeon-reference
  - play-known-limitations
---

# TortoiseBotsForever 1.0 release notes

> **This is a pre-release.** Most of 1.0 is in. ForeverCore 0.1.45 changed enemies and patrols in several dungeons,
> and we are still testing the updated routes. Bots can also stay behind in water (see
> [Known limitations](../play/known-limitations.md#water)). Please tell us what you find.

## What's new for players

- **Bot-only dungeon runs.** Use [`.bot run start <plan>`](../play/dungeon-run-leader.md#run-leader). These dungeons can be run by bots.
  Alcaz Prison, Blackfathom Deeps, Blackmaw Hold, Blackrock Depths, City of Dalaran, Dire Maul (East), Dire Maul (North),
  Dire Maul (West), Gnomeregan, Krol'dok Stronghold, Lower Blackrock Spire, Maraudon (orange side), Maraudon (purple side),
  Ragefire Chasm, Razorfen Downs, Razorfen Kraul, Ruins of Lordaeron, Scarlet Monastery: Armory, Scarlet Monastery: Cathedral,
  Scarlet Monastery: Graveyard, Scarlet Monastery: Library, Scholomance, Shadowfang Keep, Stratholme (live side),
  Stratholme (undead side), Sunken Temple, The Deadmines, The Drowned City, The Hall of Thanes, The Shaper's Terrace,
  The Stockade, Uldaman, Wailing Caverns, Zul'Farrak.
- **Play with your own party.** Bots avoid extra fights and recover better after a wipe.
  See the [dungeon guides](../play/dungeons-and-raids.md#dungeon-guides).
- **Classes.** Tanks pick up enemies sooner. Healers save mana and use tools such as Prayer of Mending and Mana Tide.
- **Addon.** The addon shows more about bags and crafting. See the [command guide](../play/commands/README.md).

## Before you update

- From 0.4.1, back up first and follow the [installation and update guide](install.md#updating). Update the module,
  ForeverCore 0.1.45.1 at the [required revision](../../forever/PINNED_CORE), and the core database files together.
- With the server and database on one machine, allow at least 12 GB of RAM. The guide recommends 16 GB.
- The database updater applies pending world, characters and hotfixes SQL automatically on first start when enabled.
  For direct updates from 0.4.1 with the original route tables, this update saves and switches off all your edits to
  shipped routes and boss rules. If any route table columns differ from 0.4.1, the backup step leaves those routes alone.
  When the backup runs, it queues a warning for each changed plan or boss. "Your own changes to <name> before the update
  are saved in the tables ai_route_upgrade_*. Compare them with the rows in use now and put back only what is missing."
  For manual updates or recovery after 1.0.0-pre.1, see [Dungeon routes you changed](install.md#dungeon-routes-you-changed).
- Compare your settings with the new templates. Existing values stay in effect. Remove an old line to use the new
  default. See the [full list of changed defaults](install.md#defaults-that-changed-since-the-last-release).
- `AiPlayerbot.DungeonRunMaxMinutes` rises from `180` to `720` (three to twelve hours).
- With no explicit value, `AiPlayerbot.DungeonRunAutoCc` is off in five-player runs and on elsewhere.
  `AiPlayerbot.AvoidAoeKeepLanding` keeps escape destinations in five-player runs and player-led five-player dungeons.
- `TortoiseBots.RitualFill.Enable` changes from `0` to `1`. Bots help with supported rituals.
- `TortoiseBots.Run.MidBindResume` ships as `1`. A run can look for the first unfinished fight or task in your dungeon.
- `AiPlayerbot.UpgradeStoredShipRoutes` ships as `0`. Set it to `1` to refresh old or missing boat and zeppelin links.
  Check [the startup log and saved links](install.md#checking-startup-and-saved-ship-links) if you use it.
- The [offline auction buyer](settings/economy.md#aiplayerbotahbotbuyerenabled) ships off. If you enable it,
  set `CharacterDatabase.WorkerThreads = 1`. Check the startup log for any old purchases that still need review.
- After startup, confirm the server is ready, SQL finished, and the log has no database errors. Use `.bot version`
  to check the build. Log in, bring in a bot, and check it follows an order. See [Checking the build](install.md#checking-the-build).

## Switched off, for you to try

These settings ship as `0`. See the [settings guide](switches.md) for where to set them and for more options.

- `TortoiseBots.Player.DungeonTeleport` lets eligible players use `.bot dungeon` to travel to a dungeon entrance with their bots.
- `TortoiseBots.Player.BossPlans` lets players set boss plans with `.bot tactics` or the addon.
- `TortoiseBots.Player.ReturnBotsMinutes` lets your own party bots rejoin after a disconnect within a positive number of minutes.
- `AiPlayerbot.PartyHealthstones` lets warlock bots give Healthstones to other party bots.
- `TortoiseBots.Bg.MakeRoomForPlayers` lets free bots give up seats in full battlegrounds for waiting players.
- `TortoiseBots.Run.PlayerTankGuide` gives directions while you tank and pull for your party.
- `AiPlayerbot.DungeonRunBotKeysForPlayers` lets bots open supported locked doors in runs with a player.
- `TortoiseBots.PartyChat.Enable` adds party messages about drinking, readiness and resurrection.
- `TortoiseBots.RaidChat.Enable` announces dungeon boss kills to player groups.
- `TortoiseBots.Player.HunterDeadZone` helps hunters that are too close to shoot in five-player dungeons you lead.
- `TortoiseBots.Run.HoldLeashTankOnly` calls back the tank when a fight moves too far during a planned stop.
- `TortoiseBots.Dashboard.PathCapture` shows where bots are trying to move in the fight view.

## Repaired

- **Dungeons.** Locked doors, pulls, loot and recovery after a wipe were repaired. Bots can resume runs after a pause.
- **Following and walking.** Dungeon entry and return, paths around doors and hazards, and boat and zeppelin travel were repaired.
- **Fights and healing.** Interrupts, crowd control, healer rests and walks to fallen party members were repaired.
- **Items and money.** Bag changes, temporary supplies, auction sales, mail, guild bank rights and gold handling were repaired.
- **Server load.** Repeated path searches, slow updates and some server crashes were repaired.
- **Commands.** Summons, party orders, quest selection and addon replies were repaired.

## Known limits

- The bot engine is required for `.bot` commands. The module can still provide bot sessions, the pool and `.tb` commands without it.
- The player-tank guide is experimental. The tank controls the guide and must command the party's bots.
- Companion bots need you to lead them unless you start a route. Upper Blackrock Spire has no shipped plan.
  Alcaz Prison ships a plan that has yet to be checked in game. See the [dungeon reference](../play/dungeon-reference.md#shipped-plans).
- In five-player dungeons you lead, bots wait in your dungeon while you are a ghost and for ten minutes after you revive outside.
  Return to the same dungeon copy or give a summon or follow order.
- In dungeons and raids, bots can cross up to 15 yards of magma while following if they have enough health and the path ends on dry ground.
- Summon Hawk is on by default and requires ForeverCore 0.1.45 or newer.
  On older cores, leave `AiPlayerbot.HunterSummonHawk` at `0` because the server can stop.
- Bots fill supported battlegrounds on their own faction's side. Arena fill is unavailable.
- Bots answer orders and a limited set of questions. Free bots cannot hold a general conversation.
- The pool creates its own bots and cannot take over bots from another pool. The character you are playing cannot become a bot.
- Bots use campfires. Turtle-specific content such as the camp kit is unavailable. See the [full list of limits](../play/known-limitations.md).
- Raid routes are experimental. `AiPlayerbot.DungeonRunRaid` ships as `0`.

## Thanks

Thank you to everyone listed in [CONTRIBUTORS.md](../../CONTRIBUTORS.md) for contributing to TortoiseBotsForever.
