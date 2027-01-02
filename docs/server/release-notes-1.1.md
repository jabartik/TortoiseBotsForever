---
id: server-release-notes-1.1
title: TortoiseBotsForever 1.1.0 release notes
category: server
summary: Player changes, update steps, new settings, off-by-default switches and known limits for version 1.1.0.
tags: [release, upgrade, dungeons]
relates_to:
  - server-install
  - server-switches
  - play-dungeon-reference
  - play-known-limitations
---

# TortoiseBotsForever 1.1.0 release notes

TortoiseBotsForever 1.1.0. Version numbers follow [semantic versioning](https://semver.org): 1.0.x has only repairs, 1.x.0 adds features and settings, 2.0.0 would change something that worked before.

## What's new for players

- Boats and zeppelins: bots get off at every stop and come to you, and nobody walks into the water after the trip.
- Flights: your bots run to the flight master, take the same flight and land where you land, without paying or starting a second flight.
- Your own bot waits in place when you leave the party until you or another character on your account rejoins; in a dungeon it says it is waiting.
- A follower no longer stays behind on a stair when the height data misses the floor.
- A hired bot keeps its gear tier set when it upgrades its equipment automatically.
- Class repairs: druids revive dead party members with Revive; rogues poison their weapons and open from stealth; survival hunters use traps; retribution paladins swap seals for Echoes; fury warriors use Spearing Strike and Death Wish; affliction warlocks sacrifice the imp; mages and warlocks finish their area spells.
- Arathi Basin: bots stop enemies who open your banner and fight beside bases; `TortoiseBots.Bg.Ab.Plan = 1` (off by default) adds team plans that hold three bases and attack in groups.
- Bots answer every open loot roll, compare two copies of an item by their own stats, and skip developer test items.
- A tank with a bow or gun pulls with a shot, and a tank holding a boss stays on it.
- If the leader of a bot-led dungeon run logs out, followers keep fighting until the leader returns; after a wipe the party gathers closely at the boss door.
- The dashboard searches the world map for players and bots, searches Classic talent trees, and opens the 3D view in a large window.

## Off until you turn it on

- New settings ship as `0`: `AiPlayerbot.HumanLike`, `TortoiseBots.Bg.HumanLike`, `TortoiseBots.Bg.Ab.Plan`, `TortoiseBots.Run.HoldClearRunningChase`, `TortoiseBots.Run.PlayerTankGuideRaid`, `TortoiseBots.Run.RaidTrace`, `TortoiseBots.Run.SneakWalkOn`, `TortoiseBots.Run.StepOffOnMesh`, `TortoiseBots.Run.HazardSameSide`, `TortoiseBots.Run.RaidCloudWalk` and `TortoiseBots.Run.WalkFloorCheck`.
- Raid rules stay off by default (`AiPlayerbot.DungeonRunRaid = 0`); raid routes are drafts. See the [switches](switches.md) and [settings](configuration.md) docs for what each setting does.

## What server owners must do

- SQL runs by itself: copy `forever/sql` as usual; the core updater applies the three new world plan files at the next start when the three `updates_include` rows are set. Without those rows, apply the new files by hand.
- Core version: ForeverCore 0.1.45.2 at the commit in [`forever/PINNED_CORE`](../../forever/PINNED_CORE), the same as 1.0.1.
- Review the new settings under Off until you turn it on above; all ship as `0`. Compare your config files with the new templates; existing values stay in effect. See [Updating](install.md#updating) and the [settings guide](switches.md).

## Known limits

- A bot can stay behind on a pier in Booty Bay.
- A follower can stand still although his way is free; this is repaired in the version after.
- Each bot that a player commands writes a log file in the `bots` folder of the server logs. One file stops at 100 MB, but all files together have no limit, and on Windows old files are never deleted by themselves. Set `AiPlayerbot.EnableActionLog = 0` if you do not need them.
- Raid rules are off.
