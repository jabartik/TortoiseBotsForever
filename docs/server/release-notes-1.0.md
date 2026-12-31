---
id: server-release-notes-1.0
title: TortoiseBotsForever 1.0.0 Release Notes
category: server
summary: Player changes, update steps, changes since 1.0.0-pre.1, off-by-default features and known limits for 1.0.0.
tags: [release, upgrade, dungeons]
relates_to:
  - server-install
  - server-switches
  - play-dungeon-reference
  - play-known-limitations
---

# TortoiseBotsForever 1.0.0 release notes

31 December 2026

## What's new for players

TortoiseBotsForever 1.0.0 is a bot module for ForeverCore 0.1.45.1 (pin 42a1ca9472). The bots play dungeons
with you or by themselves. They also cover quests, travel, parties and a live 3D view.

These dungeons can be run by bots. Alcaz Prison, Blackfathom Deeps, Blackmaw Hold, Blackrock Depths, City of Dalaran,
Dire Maul (East), Dire Maul (North), Dire Maul (West), Gnomeregan, Krol'dok Stronghold, Lower Blackrock Spire,
Maraudon (orange side), Maraudon (purple side), Ragefire Chasm, Razorfen Downs, Razorfen Kraul, Ruins of Lordaeron,
Scarlet Monastery: Armory, Scarlet Monastery: Cathedral, Scarlet Monastery: Graveyard, Scarlet Monastery: Library,
Scholomance, Shadowfang Keep, Stratholme (live side), Stratholme (undead side), Sunken Temple, The Deadmines,
The Drowned City, The Hall of Thanes, The Shaper's Terrace, The Stockade, Uldaman, Wailing Caverns, Zul'Farrak.

## New since 1.0.0-pre.1

### In dungeons

- **The tank goes for your target.** When you open a fight in a dungeon you lead, the tank takes the enemy you hit first.
  He still helps the healer, and comes back to your target afterwards. A pull order from you always wins.
- **Bots find their next target faster** when an enemy dies. If you ordered them to move, they finish that first.
- **Kick, Pummel and Shield Bash** now always go through when an enemy is casting.
- **The healer comes back after a wipe.** If he dies twice on the way, he waits at the entrance and tells you. Bring him to
  you with `.bot summon <bot>`.
- **A fight ends when the last enemy is dead.** A bot that walks to a friend no longer keeps the party in combat.
- The [Stratholme undead guide](../play/dungeons/stratholme-undead.md) has a new tip for Baron Rivendare.

### Water

- In dungeons you lead, bots that run out of breath swim up for air.
- Fewer bots stay behind when you swim. They skip a blocked part of your route when the next part is close.
- Bots now look like they swim in deep water. In shallow water they walk.

### Quests

- A bot with full bags no longer loses a quest reward. It keeps the quest and tells you that it needs space.
- New, off by default: your own bots can take a quest together with you.

### Battlegrounds

- Bots pick up the flag in Warsong Gulch again. In 1.0.0-pre.1 on ForeverCore 0.1.45 they walked to it and stood there.
- Bots capture the bases in Arathi Basin again. ForeverCore 0.1.45 wants a short cast at the banner instead of a click.
- A bot that is on a flight lands before it accepts an invitation. Before, it never arrived, and its team was short of
  players. Thanks to Waterys for this repair. The wait in the queue can be a little longer.

### 3D view

- The live 3D view shows a whole raid: up to 40 members in their groups, the tanks, the healers' mana and the last deaths.
  You can turn it off under **View → Raid frames**.

### Updating

- Your own changes to dungeon routes are no longer lost when you update from 0.4.1. The server saves them and names them
  once at the start.

## Off until you turn it on

These settings ship as `0`. See the [settings guide](switches.md) for where to set them and for other options.

- Questing together: set `AiPlayerbot.QuestsWithPlayer = 1` so your own nearby bots can take eligible quests when you accept them.
- The request for water when a bot has none: set `TortoiseBots.PartyChat.Enable = 1`.
- Raids: set `AiPlayerbot.DungeonRunRaid = 1`. Raid routes are drafts.

## Updating

- From 0.4.1, back up first and follow the [installation and update guide](install.md#updating). Update the module,
  ForeverCore 0.1.45.1 at the [required revision](../../forever/PINNED_CORE), and the core database files together.
- From 1.0.0-pre.1, follow the same guide. Route edits made after that update stay. When the automatic route backup
  runs during a direct update from 0.4.1, it queues a startup warning for each changed plan or boss:
  `Your own changes to <name> before the update are saved in the tables ai_route_upgrade_*. Compare them with the
  rows in use now and put back only what is missing.`
- `AiPlayerbot.UpgradeStoredShipRoutes` ships as `0`. Set it to `1` to refresh old or missing boat and zeppelin links.
  Check the startup log and saved links if you use it.
- Compare your settings with the new templates. Existing values stay in effect. Remove an old line to use the new
  default. See the [full list of changed defaults](install.md#defaults-that-changed-since-the-last-release).
- After startup, confirm the server is ready, SQL finished, and the log has no database errors. Use `.bot version`
  to check the build. See [Checking the build](install.md#checking-the-build).

## Known limits

The two biggest limits:

- [Water](../play/known-limitations.md#water): a bot can still stay behind when you swim or wade.
- [Raids](../play/known-limitations.md#features-that-are-not-on-forevercore-yet) are not finished and are off by default.

Good to know: in five-player dungeons you lead, your bots wait for you while you are a ghost, and for ten minutes after
you revive outside.

See the [full list of known limits](../play/known-limitations.md).

## Thanks

Thank you to Waterys, Sagiroth and Karrz for their contributions.
