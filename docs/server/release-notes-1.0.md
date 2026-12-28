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
Raid routes remain experimental and are off by default.

## Before you update

- The last release was 0.4.1. Follow the [update steps](install.md#updating) to update the module, core and core database files together.
- With the world server and its database on one machine and the shipped settings, the server needs at least 12 GB
  of RAM (16 GB recommended; measured on our test servers). The server reaches `ready` in 7 to 8 minutes, and the
  first database import takes about 50 minutes on a small machine. Less memory makes the server swap heavily and it
  may stop with `World Thread hangs ... forcing a crash!`; see
  [Memory and swapping](settings/performance.md#memory-and-swapping).
- Stop the server. Back up all four databases, configuration, programs and SQL, and save the ship link counts.
- To go back, [restore your backup](install.md#going-back). You will lose all play since the backup.
- Compare both installed configuration files with the new templates using the read-only [`tools/conf_compare.py`](../../tools/conf_compare.py).
- If you use the database updater, it applies pending SQL on the first start, including eligible dungeon route updates. The module can also carry saved boss plans over to known replacement boss entries.
- `AiPlayerbot.UpgradeStoredShipRoutes` ships as `0`. Set it to `1` in `aiplayerbot.conf` to refresh old or missing
  boat and zeppelin links at startup. If the refresh fails, the server keeps the old links. [A travel map rebuild can take
  longer](install.md#first-start-after-an-update).
- Without the updater, [apply the new SQL by hand](install.md#applying-a-file-by-hand) in file-name order before starting the server.
- All three databases get updates: world, characters and hotfixes.
- The update removes the two dodge rules for the instant Smite Stomp and Fire Nova. A rule row you changed is kept.
- Your configuration files keep their values. Missing settings use built-in defaults. See [Defaults that changed since the last release](install.md#defaults-that-changed-since-the-last-release) for the template comparison.
- Remove an old `AiPlayerbot.AvoidAoeKeepLanding = 0` line to let bots finish a selected escape move in five-man dungeon runs.
- If you use the offline auction buyer, set `CharacterDatabase.WorkerThreads = 1` in `worldserver.conf`. If the old buyer table exists and the archive name is free, the migration renames it to `tortoise_bots_ahbot_buyout_old`. Review any archived purchases marked `tb_settled = 3`.
- Newer route checks allow small rounding changes from a database dump and keep
  [dungeon routes you edited](install.md#dungeon-routes-you-changed).
- The dungeon run limit rises from three hours to twelve. Remove an old `AiPlayerbot.DungeonRunMaxMinutes = 180` line to
  use the new limit. An explicit `AiPlayerbot.DungeonRunAutoCc` value applies everywhere.
- Startup checks unfinished purchases from the old auction buyer, even when the buyer is off.

## New

### Dungeons led by bots

- The module ships 34 dungeon routes, counting wings separately. Bots have passed full runs on 33 of them. See the
  [route reference](../play/dungeon-reference.md#shipped-plans) for run details and exceptions.

  Ragefire Chasm, Wailing Caverns, The Deadmines, Blackfathom Deeps, Blackrock Depths, Blackmaw Hold, City of Dalaran,
  Dire Maul (East), Dire Maul (North), Gnomeregan, Krol'dok Stronghold, The Hall of Thanes, Lower Blackrock Spire, The
  Shaper's Terrace, Maraudon (orange side), Maraudon (purple side), Razorfen Downs, Razorfen Kraul, Scarlet Monastery:
  Armory, Scarlet Monastery: Graveyard, Scarlet Monastery: Library, Scholomance, The Stockade, Stratholme (live side),
  Stratholme (undead side), Shadowfang Keep, Uldaman, Sunken Temple, Dire Maul (West), Scarlet Monastery: Cathedral, Zul'Farrak, Ruins of
  Lordaeron, and The Drowned City.
- Blackrock Depths ships the 247-pull route that passed on 26 December on core 0.1.44. The party finished 965 of 965 steps
  in 4 hours 3 minutes and killed all 11 bosses, with no deaths, wipes, pauses or shut-door crossings. One pack at step 27
  was skipped because it was out of reach.
- The [undead side of Stratholme](../play/dungeons/stratholme-undead.md) passed a full run on core 0.1.44: 446 of 446
  steps and 6 of 6 bosses in 2 hours 30 minutes, with 2 deaths, no wipe, no pause, no outside help and nobody through a
  shut door.
- The Hall of Thanes route goes round the shut Iron Door by the north room and is proven at level 16.
- Alcaz Prison's route changed on 26 December so it opens the cell doors and gates; it is a draft, not live-checked yet.
- Upper Blackrock Spire has no shipped plan.
- Start with [`.bot run start`](../play/dungeon-run-leader.md#run-leader). Partway through a dungeon, the run can pick up at the first step that still needs doing.
- Bot-only parties can open supported locked doors with a key or a rogue who can pick the lock. The run can skip a key's loot step if a party member already carries it. Followers can wait or look for a clear way around shut doors.
- Tanks can fight nearby pull targets in melee, draw casters around corners and wait for approaching patrols before pulling.
- The party waits for stragglers before sneaking or crossing drops, and healers have more time to drink and renew buffs at rests.
- Bots take safer steps on ramps and out of fire or poison, and healers can step around corners to reach injured companions.
- Bots reject ledge escape routes that cross another damaging cloud left by a defeated enemy.
- Bots take turns interrupting dangerous casts and respond to some boss effects. Your own skull mark stays in place.
- Run reports count wipes, skipped walks, enemies left alive and crossings through shut doors so you can see where the run fell short.
- A run continues after you open a locked door it was waiting at. It can open several locked doors in one part and
  return to postponed steps or loot when the party is ready.
- The party can work through free-for-all loot and ask another bot to loot a corpse if the first one cannot.
- Bot-only parties can borrow healing and mana potions. Eligible party bots refill ammunition and return unused supplies
  when they no longer qualify. Your own characters get no free ammunition.
- A dead lead bot pauses the run instead of ending it. The party finishes fighting before it returns to following you
  after a stop.
- A stand pull can wait for a patrol, return to its firing spot and skip a pack only where the plan allows it. Full
  rests can extend while the party is recovering.
- Five-player runs leave automatic crowd control off unless you enable it. Crowd control you order still works.
- Use the step number shown in run status to resume from a chosen step. The party explains when run orders block your
  orders to follow, stay, attack or flee.
- Follow and formation moves check for shut doors while walking. Bots can wait for doors to open or follow a clear
  detour. Ordinary follow, formation and stay returns wait while the detour is underway or ready to retry. The run
  reports failed walks and can retry them before pausing.
- The party waits before taking a group invisibility potion and on ledges with stragglers. A party raised without a
  full wipe can walk back when its route is short enough.
- Runs leave harmless creatures and quest chests nobody can use alone. They can go back to a brazier when the party
  finds another torch, and they skip a finished boss step after a wipe.
- Dungeon enemies, bosses and spells use the updated core's damage values. Some boss targets and saved tactics
  are updated for the new game data.
- In bot-led runs, a gate that shuts a follower off can be opened again once its door wait has ended.
- In bot-led runs the party gathers inside a marked boss door before the pull. A follower that stands too far off gets its
  own walk order.

### Dungeons with your own party

- When you stop, bots pick places near you that keep clear of packs you have yet to pull. They stay inside when you stand near the exit.
- Bots waiting at an entrance can follow you inside, even if you formed the party in the dungeon. Lost companions get a clearer summon report.
- Between fights, bots stranded off the walking mesh in a dungeon or raid you lead try your recorded steps first,
  then look for a clear, dry walk of up to 15 yards back onto the mesh.
- Your tank reacts when an enemy attacks you, and melee bots can attack as soon as they reach their target.
- In a dungeon you lead, a bot tank turns to the enemy you open on and swings as soon as it is in reach. It can still
  save a healer or player and stop a cast during that opening.
- A hunter that stands up from Feign Death no longer runs to you when it can already shoot from where it stands.
- In a dungeon you lead, ranged bots and healers avoid walks that would draw in another pack.
- A low-mana healer can finish drinking while you stay nearby. An order to follow, attack or summon gets the healer moving again.
- Healers can walk to raise fallen party members when the path is clear and explain when they cannot reach a body.
- A healer who updates on another map or dungeon copy gives up her claim, so the second healer can keep raising.
- After a wipe in a dungeon you lead, a healer can walk part of a long way to a dead player and check again from there.
  She says once that she is still looking if the search takes long, and tells you when she cannot get there.
- A dead bot inside a dungeon you lead accepts a party member's resurrection at once while you are a ghost or on your way back;
  releasing does not interrupt a cast that raises another party member.
- In your own cleared dungeon copy, bots far behind you walk back in short checked legs; they do not start if an enemy pack
  would wake or a shut door lies on the way.
- In five-player dungeons with you, outside bot-led runs, bots do not hurt a group member that an enemy has mind-controlled.
  A mind control that damage is meant to break is the exception.
- Bots that release in a dungeon with several entrances return to their own wing and tell you if enemies block the way back.
- If return after disconnect is enabled, your own alts that were in your party can rejoin when you log back in on the same character within the configured time.
- When a run waits for you or your healer, it says who or what is holding it up. A pause for your absence ends when you return.
- If you release in a five-player dungeon you lead, bots stay in your copy while you are a ghost and for ten minutes
  after you revive outside. They can still follow their own living player inside the copy. Summon or follow ends the wait.
- A bot that releases outside can return to the dungeon entrance and revive inside. Outdoors, bots look for a safe spot
  to revive and can wait there while you are dead.
- Use `.bot uninvite <bot>` or **Kick from group** to remove a bot you control from your party and keep it online.
  Your own character that you added as a bot still leaves the world when you log out, unless another player has taken it
  into their party.
- `.bot summon` without a name lists up to eight of your online alts or hires that are away. A named summon works under
  low ceilings and can bring a bot stuck fighting alone on a retry after one minute, subject to combat rules.
- Use `.bot dungeon <dungeon>` to bring an eligible party to the entrance. It uses your talents if you have no role set
  and reports who could not come.
- Dungeon travel enforces the same party permissions as a direct summon.
- The server clears old dungeon teleport cooldown records after they can no longer affect a teleport.
- Use `.bot tactics` or the addon to set your party's boss tactics, including kill order and tank positions.
- If the game addon loses its message channel, it can ask for your roster, bags, items, professions, loot history, boss
  plans and guild orders over chat.
- Most dungeon guides now tell you how to lead the four bots yourself, with boss order, doors and places to stop for mana.
- The addon refreshes free bag slots, keeps roster details and behaviour settings, lists crafting spells, and reports
  the result of mailing from a bot's bag.
- Resetting a bot's AI keeps the positions and wait times you saved in named presets.
- Bots that refuse an equipment swap during combat now say “I can't do that in combat”.
- Your alts, hires and claimed bots refuse duels from strangers. Client party invitations explain refusals, and invites
  leave hires in their existing party.
- A new order or combat cancels a saved jump order. Bots left outdoors while you enter an instance defend themselves.
- Temporary supplies stay out of storage and auctions. Bots decline quests that need items borrowed from a dungeon run.
- Hunters can warn about low arrows or bullets when battle calls are enabled. A ghost can suggest `.bot revive all` and
  show the time left on a summon cooldown.
- When chat hiring is disabled, `.bot hire` points you to a recruiter. Dismissal reports whether it was queued, and
  eligible hires get raid keys and attunements you already have.
- After saved character cleanup finishes, opening hire contracts shows your saved boss kills right away.
- Where deep-water routing is enabled, swimmers can take a clear route toward allies and come up for air before
  following again. Healers can cast underwater as soon as they are in range and can see the patient.
- A follower already in the air finishes its dive if you change maps.
- A party bot explains when your follow order would wake enemies. A stealthed rogue or prowling druid takes its
  formation place while you lead.
- `.bot summon` can raise a distant ghost outdoors when revive rules allow it. A dungeon summon stops if you leave
  before it finishes.
- With raid chat enabled (`TortoiseBots.RaidChat.Enable`, off by default), bots announce dungeon boss deaths in player
  groups. With party chat enabled, healers share a limit on drink and readiness messages.

### Classes in a fight

- The rule that saves healer mana against five or more enemies uses the bot's combat strategies.
- Bots use more of the highest spell ranks they have learned, and healers low on mana can use a cheaper heal over time or shield.
- Bots retry area spells when ready. Besides urgent actions and orders, a channel can stop if targets clear out or a crowd-controlled enemy enters.
- Priests cast Holy Nova in place. Healers need at least three nearby enemies already fighting the party and avoid breaking crowd control. Priests save party stamina and spirit buffs for safer moments.
- Warrior tanks make better use of Shield Block and Revenge and save Shield Wall for critical health when they have Last Stand.
- Protection paladins save mana for taunts and stuns and can use Hammer of Justice to interrupt when the party has no other interrupt ready.
- Hunters can lay traps in combat without Feign Death, and they hold back Feign Death when it would leave the enemy with nobody to fight.
- Rogues keep attacking during party fights and can use Sinister Strike when they cannot use Mutilate. Cat druids favor Rip but can use Ferocious Bite early to finish a nearly dead enemy.
- Druids stay in combat form when a buff is due, and hired and free feral druids get weapon skill suited to their level.
- Newly hired or leveled shamans get their totem items immediately. Shamans can also keep useful totems down when they are alone.
- Fire mages can cast free Arcane Missiles when Missile Barrage triggers. Destruction warlocks can keep Bane of Agony alongside Curse of the Elements, and warlocks share Healthstones with party bots unless you turn it off.
- Older saved bot settings still allow mana potions and Dark Runes when potions are enabled. Healers can finish urgent
  heals before using them.
- Fury warriors save rage for Bloodthirst and Whirlwind and get suitable one-handed weapons with `.tb gearup`. Arms
  warriors can use Slam and change stance to interrupt.
- Protection warriors use Thunder Clap against groups and save rage for Shield Bash. Protection paladins can use Swift
  Judgement as another taunt.
- Retribution paladins judge Wisdom when a caster or healer is low on mana and return to Seal of Command. They keep
  Seals and Judgements you order.
- Holy priests can use Prayer of Mending before direct heals when the party is healthy enough. Shadow priests can use
  Shadow Word: Death to finish a target.
- Druids can use Rebirth outside combat when no nearby living party member can raise the dead. Bears can use Bash to
  interrupt if nobody else has an interrupt ready.
- Restoration shamans can use Mana Tide Totem when healers are low on mana. Elemental shamans spend spare mana on Chain
  Lightning. Enhancement shamans save mana for Flame Shock and use Lightning Bolt at five Maelstrom charges.
- Shamans and druids leave travel forms when nearby party members fight or need healing.
- Hunters who know Aimed Shot use Arcane Shot above 80% mana while standing or from 40% while moving. They use Sniper
  Shot as a filler and can Flare a recently seen hidden enemy.
- Assassination and Subtlety rogues receive suitable daggers, and rogues use their off-hand Shank by default.
- Fire mages favor Fireball over slow Pyroblasts and avoid starting Evocation while under attack.
- Affliction warlocks can put Curse of the Elements on bosses. Demonology warlocks can drain life when too low on health
  to Life Tap.
- Warlocks can move ordered curses to other targets even when their debuff slots are full. The old and new names for the
  Bane spells both work.
- Warriors without Last Stand can use Shield Wall sooner. Bears use Barkskin at medium health and keep
  Demoralizing Roar on a single elite or boss.
- Priests can buff with Power Word: Fortitude when the group spell is unavailable. Bots short of mana stop trying
  to walk into range to dispel.
- Player-ordered area channels have time to start hitting before bots cancel them for low target counts. Frost Trap,
  Magma Totem and Fire Nova respect nearby crowd control.
- Enhancement shamans can use Rage of the Farseer in hard fights. You get the reason when a totem order fails.
- Mage, hunter and warlock bots use area spells once the tank holds three enemies in the blast and they can afford them.
- Melee bots spread out behind the enemy instead of crowding one spot.
- Subtlety rogues refresh Slice and Dice with few combo points and use Ghostly Strike and Hemorrhage. They save Rupture
  for enemies that will live a while, and Eviscerate for five combo points or a nearly dead enemy.
- Bots restore a pet's earlier stance after holding it back, including after the pet is dismissed and brought back.

### The world and economy

- With gathering trips enabled, free bots travel farther to gather herbs and ore that improve their skills.
- On planned trips by boat or zeppelin, bots walk to the boarding point and can stay aboard until the stop on their route.
- Free bots duel where dueling is allowed, and bots stop at campfires more often for shorter rests.
- With the make-room setting enabled, battleground bots can give up places for players, including in matches already under way.
- Group Finder uses the dungeon's creature levels to decide when a bot is too high-level to fill a spot without reducing your experience gain.
- Free bots buy and post goods more often. If enabled, the offline auction buyer updates the listing, gold and items together.
- The offline auction seller works in small steps and can resume after a restart. It refunds the bidder on cancellation or lets the listing expire.
- Hired companions get bags on hire and keep their own gold through multi-leg flights and quest turn-ins. Dismissing one hire keeps your other hires in the party.
- Bots protect items when changing bags. Free rations and temporary supplies stay out of player sales and trades.
- Free bots can crowd-control or flee when a pack overwhelms them. Pool bots start with an amount of gold based on their
  level.
- Free auction buyers can consider slightly higher-level items and cap how much gold they spend on each item.
- The offline seller keeps track of listings after a restart and reports when selling is paused or a database update is
  missing.
- Without a travel link, bots refuse long walks. Saved travel maps drop unusable walk links and write changed points and
  flight costs.
- Boats and zeppelins on older saved travel maps now let bots off at the right stop.
- The saved ship route upgrade checks that the route search can use each ride and its dock walks before replacing old links.
- Outdoor repair works on start areas and capitals first. A saved map starts the repair with
  `AiPlayerbot.UpgradeStoredShipRoutes`. Unfinished work continues automatically on the next start.
- Hired rogues and warriors can fill an empty ranged slot from their bags or a starter thrown weapon. Bots avoid
  swapping to a bow or gun without matching ammunition.
- Group Finder can release a bot above the dungeon's experience cap once it is safe, even after earlier runs end.

### Tools for server owners

- The module is more robust against orders it cannot use.
- An invalid quest number or quest link leaves the bot's quest focus as it was.
- Startup checks treat a replacement as the same ride when it serves the same docks in the same direction.
- At startup the module reports explicit dungeon settings that differ from the tested values. The [switches guide](switches.md) explains selected shipped values.
- `.bot version` and `.tb version` show which module and core build is running when you report a fault.
- Pool resets and purges stop if the database does not answer. A reset protects bots in a player's party, even while the player is offline.
- You can run a group training-dummy test or check bot spell damage against reference data. Dummy reports count misses and critical hits.
- The 3D fight view shows which enemies a pull expects and why a bot is holding back. Bot paths are off by default. Set `TortoiseBots.Dashboard.PathCapture = 1` to show them.
- Saved fight replays keep bot decisions on disk across dashboard restarts. The dashboard can keep, open and delete
  replays. The default limits are 50 files, 200 MiB and 14 days. `.tb trace` can record several runs at once.
- The live list keeps up to 20 older boss fights in addition to the latest 50 fights. If the watcher list fills up,
  reporting gaps are dropped before death markers.
- The route checker points out pulls with enemies that may never come into reach and distinguishes patrols that may or may not spawn.
- Startup skips travel points whose maps are missing from client data and reports the affected maps in the log.
- During shutdown, bot character creation stops and pending saves get up to five seconds before bots log out.
- Startup can recover verified pool bots when both pool registry tables are empty. Old pool settings cannot force fixed
  race and class counts.
- Bots skip creatures and objects whose data is missing.
- Startup removes overlapping hire brokers when bots and hiring are enabled. If a reload enables hiring while they
  overlap, the server asks for a restart.
- The configured module log level applies at startup and on reload. Missing settings are summarized once, and resistance
  gear warnings name the files to apply.
- On Windows, the dashboard and its map art install beside the server. The dashboard script finds those files and
  accepts extra flags.
- The fight view keeps run details visible while you inspect a unit and shows the age of a path report. Replays keep
  marked fights and discard unmarked small fights first.
- If you use a Lua hook on a route, the run pauses or skips that step according to the plan when the hook is
  unavailable.
- The startup log shows the module's version and build and says whether bots are enabled.

### Speed

- Bots share a per-turn time budget for searches for jump shortcuts when they cannot walk to you.
- Portal destinations are read at startup so a free bot deciding where to travel does not make the running server load another map for that check.
- Long searches for travel destinations can run over several bot turns.
- A bot that gets no route can wait before repeating the same outdoor search. Dungeon trips and walks you order can still search straight away.
- Dungeon chases reuse recent paths so bots spend less time repeating the same route search.
- Healers make fewer path searches when they cannot reach a body and try again when conditions change.
- Bots share fixed tables and do fewer repeated action and enemy checks. The dashboard sends bot lists in batches and
  skips the work when nobody is listening.
- Pool character creation counts existing bots with fewer database reads. Bots starting a saved trip do less repeated
  travel work.

## Switched off, for you to try

These settings have a value of `0` in the 1.0 templates. See the [switches guide](switches.md) for where to set them.

- Tank and pull for your party while bots heal and assist you and the guide names the next step (`TortoiseBots.Run.PlayerTankGuide`).
- Let bots open locked route doors when a player is in the party (`AiPlayerbot.DungeonRunBotKeysForPlayers`).
- Hear party updates when bots drink, get ready or need someone raised (`TortoiseBots.PartyChat.Enable`).
- Give nearby players a chance to pick up quest items or dungeon keys first (`TortoiseBots.PartyChat.LeaveQuestItems`).
- Let a stranded party bot revive at the spirit healer when you are alive at the graveyard and out of combat (`AiPlayerbot.PlayerGraveyardRevive`).
- Save one interrupt for an enemy with a listed dangerous cast (`AiPlayerbot.InterruptKeepForListed`).
- Let damage dealers ignore some loose non-elite enemies for area-spell threat checks (`AiPlayerbot.AoeIgnoresLooseTrash`).
- Keep bots from stepping into an unpulled pack while they move out of a ground hazard (`AiPlayerbot.AvoidAoePackGuard`).
- Let the party walk to a nearby, reachable rest point in the dungeon plan before it stops to rest (`TortoiseBots.Run.RestWalksToPoint`).
- Bring a bot back to the lead bot when it is stuck on another floor with no way back (`TortoiseBots.Run.MemberFloorRescue`).
- In bot-led five-player runs, keep the tank on the boss marked to die first
  (`TortoiseBots.Run.TankHoldsKillFirstBoss`, off by default). The tank can still pick up an enemy within melee reach
  of the party member it is attacking, or an enemy the plan assigns to the tank.
- Leave distant fights in bot-led runs to the whole party until an enemy reaches the pull stand: set a distance in yards
  in `TortoiseBots.Run.StandPullAdoptMaxYd`.
- In five-player dungeons you lead, give hunter bots that are too close to shoot more ways out, or let them use melee
  (`TortoiseBots.Player.HunterDeadZone`, a trial).
- Call only the tank back when a fight takes it too far during a dungeon hold, while the others keep fighting
  (`TortoiseBots.Run.HoldLeashTankOnly`).
- Hire a whole raid with a price quote first, progress and a stop, also from the addon's Raid Hire page
  (`AiPlayerbot.HireAnywhere` and `TortoiseBots.Raid.Enable`).
- Optional dungeon settings cover extra hunter positions, walking into sight at range, deep-water routes and recovery
  from blocked paths. See the [switches guide](switches.md) and [run leader settings](../play/dungeon-run-leader.md).
- Optional reaction metrics record interrupt delay and time in hazards. Enemy scan sharing and background travel
  searches are also off by default.

## Known limits

- The bot engine is required for `.bot` commands. Without it the module can still provide bot sessions, the pool and `.tb` commands.
- The player-tank guide is experimental. The player tank controls the guide and must command the party's bots.
- Companion bots need you to lead them through a dungeon unless you start a route. Check the [dungeon reference](../play/dungeon-reference.md) for route status and exceptions.
- Bots can follow across up to 15 yards of magma in a dungeon or raid if the path ends on dry ground and they have
  enough health.
- Summon Hawk is off by default for hunter bots until the core has a fix for it.
- Bots can fill supported battlegrounds on their own faction's side. Arena fill is unavailable.
- Bots answer orders and a limited set of questions. Free bots living in the world do not hold general conversations.
- The pool creates its own bots. It cannot adopt old bot accounts or turn the character you are playing into a bot.
- Turtle-specific content such as the camp kit is unavailable. Bots use campfires. See the [full list of known limits](../play/known-limitations.md).

## Thanks

Thank you to everyone listed in [CONTRIBUTORS.md](../../CONTRIBUTORS.md) for contributing to TortoiseBotsForever.
