---
id: server-release-notes-1.0
title: TortoiseBotsForever 1.0 Release Notes
category: server
summary: Draft release notes for 1.0, with update steps, player changes and known limits.
tags: [release, upgrade, dungeons]
relates_to:
  - server-install
  - server-switches
  - play-dungeon-reference
  - play-known-limitations
---

# TortoiseBotsForever 1.0 release notes

**Draft for 1.0**

TortoiseBotsForever is an optional module that adds computer-controlled companions and other bots to your server.
This release is for ForeverCore 0.1.44 at the revision in [`forever/PINNED_CORE`](../../forever/PINNED_CORE).
Raid support is outside the scope of 1.0.

## Before you update

- The last release was 0.4.1. Follow the [update steps](install.md#updating) to update the module, core and core database files together.
- Stop the server and back up all four databases, configuration, server program folder and SQL folder before updating.
- To go back, [restore your backup](install.md#going-back). You will lose all play since the backup.
- Compare both installed configuration files with the new templates using the read-only [`tools/conf_compare.py`](../../tools/conf_compare.py).
- If you use the database updater, it applies new SQL on the first start. It can update dungeon routes and move saved plans for renumbered bosses.
- Without the updater, [apply the new SQL by hand](install.md#applying-a-file-by-hand) in file-name order before starting the server.
- Your configuration files keep their values. Missing settings use the built-in values in [Defaults that changed since the last release](install.md#defaults-that-changed-since-the-last-release).
- Remove an old `AiPlayerbot.AvoidAoeKeepLanding = 0` line to let bots finish stepping out of fire and poison in five-man dungeon runs.
- If you use the offline auction buyer, set `CharacterDatabase.WorkerThreads = 1` in `worldserver.conf`. The update renames its old table to `tortoise_bots_ahbot_buyout_old`, where unclear purchases marked `tb_settled = 3` wait for a game master.
- If you edited dungeon routes, check [how to keep your changes](install.md#dungeon-routes-you-changed) before updating.

## New

### Dungeons led by bots

- Full runs passed on routes including The Deadmines, Blackfathom Deeps, all three Dire Maul wings, Lower Blackrock Spire and Scholomance.
- Blackrock Depths still needs a full run that respects its locked doors. The undead side of Stratholme is still a draft. See [route status and exceptions](../play/dungeon-reference.md#shipped-plans).
- Start with [`.bot run start`](../play/dungeon-run-leader.md#run-leader). Partway through a dungeon, the run can pick up at the first step that still needs doing.
- Bot-only parties can open locked doors with a key or a rogue who can pick the lock. Followers can wait or look for a clear way around shut doors.
- Tanks can fight nearby pull targets in melee, draw casters around corners and wait for approaching patrols before pulling.
- The party waits for stragglers before sneaking or crossing drops, and healers have more time to drink and renew buffs at rests.
- Bots take safer steps on ramps and out of fire or poison, and healers can step around corners to reach injured companions.
- Bots take turns interrupting dangerous casts and respond to some boss effects. Your own skull mark stays in place.
- Run reports count wipes, skipped walks, enemies left alive and crossings through shut doors so you can see where the run fell short.

### Dungeons with your own party

- When you stop, bots pick places near you that keep clear of packs you have yet to pull. They stay inside when you stand near the exit.
- Bots waiting at an entrance can follow you inside, even if you formed the party in the dungeon. Lost companions get a clearer summon report.
- Your tank reacts when an enemy attacks you, and melee bots can attack as soon as they reach their target.
- A low-mana healer can finish drinking while you stay nearby. An order to follow, attack or summon gets the healer moving again.
- Healers can walk to raise fallen party members when the path is clear and explain when they cannot reach a body.
- Bots that release in a dungeon with several entrances return to their own wing and tell you if enemies block the way back.
- If you disconnect, your own alts that were in your party can rejoin when you log back in on the same character within ten minutes.
- When a run waits for you or your healer, it says who or what is holding it up. A pause for your absence ends when you return.

### Classes in a fight

- Bots use more of the highest spell ranks they have learned, and healers low on mana can use a cheaper heal over time or shield.
- Bots retry area spells when ready and keep area channels going unless healing, an order or another urgent action interrupts them.
- Warrior tanks make better use of Shield Block and Revenge and save Shield Wall for critical health when they have Last Stand.
- Protection paladins save mana for taunts and stuns and can use Hammer of Justice to interrupt when the party has no other interrupt ready.
- Hunters can lay traps in combat without Feign Death, and they hold back Feign Death when it would leave the enemy with nobody to fight.
- Rogues keep attacking during party fights and can use Sinister Strike when they cannot use Mutilate. Cat druids keep Rip ahead of Ferocious Bite.
- Druids stay in combat form when a buff is due, and hired and free feral druids get weapon skill suited to their level.
- Newly hired or leveled shamans get their totem items immediately. Shamans can also keep useful totems down when they are alone.
- Fire mages use free Arcane Missiles when available. Warlocks keep their Bane of Agony alongside a curse and share Healthstones with party bots.

### The world and economy

- Free bots travel farther to gather herbs and ore that improve their skills. Herbalists still gather Peacebloom and Silverleaf on this core.
- Free bots duel where dueling is allowed, and bots stop at campfires more often for shorter rests.
- Battleground bots give up their places when players need room, including in matches already under way.
- Group Finder uses the dungeon's creature levels to decide when a bot is too high-level to fill a spot without reducing your experience gain.
- Free bots buy and post goods more often. If enabled, the offline auction buyer updates the listing, gold and items together.
- Hired companions get bags on hire and keep their own gold through multi-leg flights and quest turn-ins. Dismissing one hire keeps your other hires in the party.
- Bots protect items when changing bags. Free rations and temporary supplies stay out of player sales and trades.

### Tools for server owners

- The first start lists dungeon settings that differ from the tested values, and the [switches guide](switches.md) explains selected defaults.
- `.bot version` and `.tb version` show which module and core build is running when you report a fault.
- Pool resets and purges stop if the database does not answer. A reset protects bots in a player's party, even while the player is offline.
- You can run a group training-dummy test or check bot spell damage against reference data. Dummy reports count misses and critical hits.
- The 3D fight view shows which enemies a pull expects and why a bot is holding back. Bot paths are off by default. Set `TortoiseBots.Dashboard.PathCapture = 1` to show them.
- Saved fight replays keep bot decisions across dashboard restarts, and `.tb trace` can record several runs at once.
- The route checker points out pulls with enemies that may never come into reach and distinguishes patrols that may or may not spawn.
- Startup skips travel points whose maps are missing from client data and reports the affected maps in the log.

### Speed

- A shared time limit keeps searches for jump shortcuts from holding up the server when bots cannot walk to you.
- Portal destinations are read at startup so a free bot deciding where to travel does not make the running server load another map for that check.
- A bot that gets no route can wait before repeating the same outdoor search. Dungeon trips and walks you order can still search straight away.
- Dungeon chases reuse recent paths so bots spend less time repeating the same route search.
- Healers make fewer path searches when they cannot reach a body and try again when conditions change.

## Switched off, for you to try

These settings ship at `0`. See the [switches guide](switches.md) for where to set them.

- Tank and pull for your party while bots heal and assist you and the guide names the next step (`TortoiseBots.Run.PlayerTankGuide`).
- Let bots open locked route doors when a player is in the party (`AiPlayerbot.DungeonRunBotKeysForPlayers`).
- Hear party updates when bots drink, get ready or need someone raised (`TortoiseBots.PartyChat.Enable`).
- Give nearby players a chance to pick up quest items or dungeon keys first (`TortoiseBots.PartyChat.LeaveQuestItems`).
- Let a stranded party bot revive at the spirit healer when you are alive at the graveyard and out of combat (`AiPlayerbot.PlayerGraveyardRevive`).
- Save one interrupt for an enemy with a listed dangerous cast (`AiPlayerbot.InterruptKeepForListed`).
- Let damage dealers use area spells even when a loose non-elite enemy is nearby (`AiPlayerbot.AoeIgnoresLooseTrash`).
- Keep bots from stepping into an unpulled pack while they move out of a ground hazard (`AiPlayerbot.AvoidAoePackGuard`).
- Let the party walk to a nearby, reachable rest point in the dungeon plan before it stops to rest (`TortoiseBots.Run.RestWalksToPoint`).
- Bring a bot back to the lead bot when it is stuck on another floor with no way back (`TortoiseBots.Run.MemberFloorRescue`).

## Known limits

- The bot engine is required for `.bot` commands. Without it the module can still provide bot sessions, the pool and `.tb` commands.
- The player-tank guide is experimental. Its player controls belong to the tank, and it cannot start with bots commanded by someone else.
- Companion bots need you to lead them through a dungeon unless you start a route. Check the [dungeon reference](../play/dungeon-reference.md) for routes still awaiting proof.
- Bots refuse to follow you across magma if there is no dry path. Hunter bots leave Summon Hawk off because of a core crash.
- Bots can fill supported battlegrounds on their own faction's side. Arena fill is unavailable.
- Bots answer orders and a limited set of questions. Free bots living in the world do not hold general conversations.
- The pool creates its own bots. It cannot adopt old bot accounts or turn the character you are playing into a bot.
- Custom content from the earlier build is unavailable, and bots use campfires instead of tents. See the [full list of known limits](../play/known-limitations.md).

## Thanks

Thank you to everyone listed in [CONTRIBUTORS.md](../../CONTRIBUTORS.md) for contributing to TortoiseBotsForever.
