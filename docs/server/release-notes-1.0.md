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

DATE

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

- On pulls without bosses in five-player dungeons you lead, your tank keeps the enemy you hit first and returns to
  it after helping the healer. Boss fights use the usual target priorities, even when the boss attacks a party pet.
  A plain pull order wins over the opening target, and a tank with no target can pick up the enemy you opened on.
  A brief pause preserves the target, a fully absorbed hit counts as the first hit, and missed, evaded or immune
  swings do not. A known shut door can rule out the enemy you opened on.
- Bots stay in combat while a living enemy attacks a party member within 40 yards. A friendly party member walking
  toward an ally no longer keeps bots in combat after a fight. Bots retry their target choice sooner after losing
  an enemy, and your movement orders keep their full duration.
- Kick, Pummel and Shield Bash can stop active casts through the threat limit, including enemy heals. A healer who
  dies twice on the same solo return waits at the entrance and asks you to use `.bot summon`. Chat releases a waiting
  healer only when the message is a command by itself, such as `follow` or `attack`.
- The Stratholme undead guide shows a leading player how to use a mage against the skeletons. The Onyxia test command
  no longer stops the server.

### Water

- In dungeons you lead, bots low on breath swim straight up for air even when `AiPlayerbot.DungeonRunSwim` is off.
  Between fights, a follower can skip a blocked part of the swim using a checked nearby point, even just after joining your route.
- Bots show a swimming pose in deep water and through shallow moves, and a walking pose with Water Walking at the
  surface. With party chat on, your bots can ask you for water when they are low on mana and have none to drink.

### Quests

- With questing together on, your own nearby bots can take eligible quests when you accept them. Questing together
  checks that you can use the giver, each bot checks that it can use the giver, and bots in flight skip automatic
  acceptance. Bots whisper quest refusals when bot texts or party chat are on, and the quest activity log records
  the quests they take with you.
- If a bot cannot take a quest reward from the giver you chose, the quest stays ready and the bot leaves other nearby
  givers alone. Bots explain reward refusals at most once a minute, unless set to silent.

### 3D view

- Raid frames in the live 3D view are on by default; turn them off under **View → Raid frames**. They show up to
  40 raid members by group, a tank row with health, power and the enemies targeting them, and a heading with survivors,
  living tanks and healers, average healer mana and recent deaths. Raid cells flag large health losses, removable
  effects and enemies targeting someone other than a tank. Hover over a member for details or click to open the unit
  panel; members keep their places as health changes, and groups of five or fewer keep their party cards. Fold the
  panel with its heading; on a phone held sideways, members appear as two rows of dots. The 3D view sends you to the
  login page when you are not logged in.

### Updating

- A direct update from 0.4.1 saves and switches off edits to shipped routes and boss rules when the route tables have
  their original columns. If any columns differ, the backup step leaves the routes alone and queues a warning.
  Startup warnings also name saved custom plans and bosses whose keys the update uses; logging settings decide where
  they appear. The install guide's steps to restore shipped dungeon rows work after a fresh install or an update.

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

The two biggest limits are [water](../play/known-limitations.md#water): a bot can stay behind when you swim or wade;
and [raids](../play/known-limitations.md#features-that-are-not-on-forevercore-yet): raid routes are drafts and raid
runs are off by default. In five-player dungeons you lead, bots wait in your copy while you are a ghost and for ten
minutes after you revive outside. See the [full list of known limits](../play/known-limitations.md).

## Thanks

Thank you to Waterys, Sagiroth and Karrz for their contributions.
