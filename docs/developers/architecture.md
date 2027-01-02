---
id: developers-architecture
title: Architecture Invariants & Core Boundaries
category: developers
summary: "How the TortoiseBots module sits on ForeverCore: optional build, module-owned bot sessions, script hooks, and world-thread ownership."
tags: [architecture, invariants, core, sessions, modularity]
relates_to:
  - developers-strategy-engine
  - developers-donor-hierarchy
  - developers-host-api
---

# Architecture Invariants & Core Boundaries

TortoiseBots is an optional module for ForeverCore (a TrinityCore-based core). The core builds and runs without it; everything bot-specific lives in the module.

The build targets ForeverCore 0.1.45.2 at the [pinned commit](../../forever/PINNED_CORE) on branch `forever`.

## Architectural Boundaries

```mermaid
flowchart TD
    subgraph Core ["ForeverCore"]
        Tick["World tick"]
        Hooks["ScriptMgr hooks<br/>WorldScript / PlayerScript / UnitScript /<br/>GroupScript / ServerScript / CommandScript"]
        Session["WorldSession<br/>(isBot flag, no socket)"]
    end

    subgraph Module ["TortoiseBots module<br/>forever/src + slice files"]
        BotMgr["BotMgr<br/>(records, sessions, lifecycle)"]
        BotSession["BotSession : WorldSession"]
        Brain["Engine brain<br/>(PlayerbotAI, slice build)"]
        Host["Host services<br/>(forever/src/host)"]
    end

    Tick --> Hooks
    Hooks --> BotMgr
    BotMgr --> BotSession
    BotSession --> Session
    BotMgr --> Brain
    BotMgr --> Host
```

The module is built by this repository's root CMake (`BUILD_TORTOISEBOTS=1`). The bot engine is a separate option, `TORTOISEBOTS_SLICE1`, which adds the `ai/playerbot` files listed in `forever/SLICE-W4.txt`.

The host synchronizes a bot's swim pose through the core's movement API from the world-thread session update, including
when the bot has no active engine. A local floor probe detects submerged ledges shallow enough to wade on.
A checked straight swim sets the pose before launch. Water contact preserves it through queued moves and active splines.
Water Walking excludes surface contact from that check.

Solo grind selection checks for nearby hostiles and creature assistance from its existing candidate lists without another grid visit.

## The four invariants

| Invariant | Rule | How the build enforces it |
| :--- | :--- | :--- |
| **1. Optional module** | The core compiles and runs with `BUILD_TORTOISEBOTS=0`. Bot AI, commands and host services never enter core source. | CMake returns early when the option is off; module sources live under `forever/src`. |
| **2. No bot AI in the core** | The core owns sessions, maps, spells and packets; the module owns bot records, decisions and strategies. The core's bot-specific surface is the session `isBot` flag and the generic accommodations that read it. | Module-only sources; the core is unmodified apart from the public script and session API. |
| **3. Module-owned bot sessions** | `BotSession` owns the headless login. | See the session rules below. |
| **4. One world thread** | Bot records, AI objects, strategy graphs and host services are touched on the world thread only. Hooks that can run elsewhere queue a copy and the world tick drains it. | `BotMgr::Update` runs from `WorldScript::OnBeforeMapsUpdate`; the addon channel has its own queue. |

The build also refuses to configure with the core's own PlayerbotV2 module enabled: two bot systems would register two `.bot` command sets and two session drivers.

## 1. Optional module

`CMakeLists.txt` declares `BUILD_TORTOISEBOTS` (default off) and returns immediately when it is off. The module target is a static library built from `forever/src`; the slice build adds the engine files from `forever/SLICE-W4.txt`, the replaced factory/context sources, and the trace, decision-capture and combat-monitor runtime units.

The world-start cleanup reads the module's hiring setting before the engine builds its quest travel table.
If a config reload first enables hiring while overlapping brokers are present, the log calls for a restart.
The database updater runs legacy migrations independently of these settings.

## 2. No bot AI in the core

The core knows a session can have no socket and that a player can be driven by a module; it does not know what a bot decides. There is no `WorldSession::GetBot()`, no `Player::m_bot`, no `sPlayerBotMgr` and no `PlayerBotEntry` anywhere in the core source.

The `isBot` flag is read by generic mechanics that must treat a socketless actor correctly, not by bot AI: session teardown and `online` bookkeeping, the group rolecheck/repop participants, battleground queue accounting, achievements, pet handling, death recap, and auto-equipping of new bags. Anything the engine needs from the world arrives through script hooks, public `Player`/`Unit` APIs, or the module's own compat layer.

The arena keeps spell-check casts and damage samples in a module-owned test session. It uses the core's normal spell
casts and combat hooks while the bot's AI is paused.

Quest payouts use the core's eligibility and inventory checks before the core consumes the quest or its objectives.

## 3. Module-owned bot sessions

`TortoiseBots::BotSession` subclasses `WorldSession`, uses its public members and sets the core's `isBot` flag. It:

- starts the ordinary character load (`LoginQueryHolder`) and checks it asynchronously before `HandlePlayerLogin` creates
  the player. The [bot login checks](host-api.md#bot-login-checks) keep a refused session outside the world until it can retry;
- sends nothing over the network. It copies `SMSG_SPELL_FAILURE`, `SMSG_CAST_FAILED` and `SMSG_SPELL_DELAYED` for the
  bot's own cast into a bounded queue for the engine. It copies guild offers into the host's slot for the world tick
  (`SMSG_GUILD_INVITE` for an owned alt and `SMSG_PETITION_SHOW_SIGNATURES` for any bot whose offer sink is on).
  See the [host contract](host-api.md#2-bot-sessions) for the other intercepted packets;
- has no socket, so the core skips socket teardown and the account-level `online` write, and clears only that character's online flag;
- is owned by the module's `BotMgr`, not by the core's session map.

`BotMgr::Login` refuses a second bot session on the same game account unless the account belongs to the active
owner's Battle.net account and every bot already on it is that owner's alt. A bot is also logged out when the game
account's real session begins loading, so an owner reclaiming the character keeps it.

Ordinary party adoption checks the owned bot's cached Battle.net account or the hire registry's hirer character.
Party leadership passes to a real member, with preference for the bot's owner.
The host can bind a masterless owned bot to its returning owner before the bot's AI restarts.
An ordinary masterless owned bot with a known owner account waits in place when no character on that account is in the party.

## 4. One world thread

The first configuration load tries to sweep saved rows for absent characters before creation or guild order loading.
While the sweep is pending, player creation queues one cleanup transaction for the new number before login can start.
Startup cleanup pauses contract kill credit and persistence. The first credit check after cleanup loads missing kill history.

The resistance-gear host checks recovery records before moving gear and replaces stale slot rows in one transaction.
The world tick retries unanswered guild order store reads. See [the host tick](host-api.md#5-world-tick).
The auction buyer keeps at most 2,000 failed account lookups in its retry cache.

An accepted player `come` can start the stay walk after waking the bot from a meal, before regular action selection.
During a meal, group loot votes use the regular roll trigger's clock and preserve the meal's action clock.
The roll action checks the core's open rolls by loot owner and slot to recover any missed start events.
When the bag floor blocks taking an item, the regular vote path submits a pass through the core, clears that slot after acceptance, and logs and reports the pass reason instead of the original one.

The engine checks for a deferred walk round a shut door after the bot's ordinary actions on the world thread.
The shared shut-door check reads the final launch vertices and the remaining vertices of running movement before the maps update.
The optional walk floor check samples those paths with up to 60 floor reads per path.
A stopped round can retry once the bot is idle. The run event queue records the launched spline and its ending as a `gate-wait` event.
A formation wait rechecks the latest formation spot supplied by follow, or the route to the leader if the spot is cleared.
A refused return keeps checking the leader's trail during the same wait, including after the door opens.
Turning both door settings off clears active waits and refusal clocks.
The hazard rest checks each candidate walk against the same door collision models within the existing walk budget.
The optional same-side preference orders fresh scans once and shares the existing walk budget and final route check.
An escape from a listed creature aura keeps its movement until arrival, an unsafe destination or the end of the movement time.
Its shut-door fallback adds near-edge candidates to the current scan and shares that scan's expiry and read budget.
Each dungeon run tick uses the existing combat facts and queued guard actions to record what happened to fleeing enemies.
The player-led chase guard builds one idle-enemy list per bot update and shares it across chase and fallback movement checks.
Player-led dungeon combat exit checks live party attackers before clearing the engine's combat targets.
An idle tank in a player-led dungeon party of up to five can launch a checked ground route toward a party attacker while the engine retains control of targeting.
The opening hold shares a spatial read across action checks for 250 ms per bot. Teleports discard that read and preserve the bot's fight clock. The chase supervisor matches the active chase generator's target to the target recorded when the bot installed the chase. This works before or after the core starts its movement.
Player-led dungeon and raid walks check the final route for unsupported drops of more than two yards before launch.
Between fights in player-led dungeons, a blocked swim leg can rejoin a later wet sample even just after joining the trail.
If the height check misses, ground walks and landings can use a walkable mesh polygon within half a yard
horizontally and two yards vertically.
Native follow and chase check for mesh near the floor before starting and during the existing movement checks.
Outside combat in a player-led five-player dungeon, a refused follow leg can add points from connected floor or use a short directed mesh connection.
On a complete normal route, a follower starting over missing height data can use mesh directly above similarly blind samples.
On a complete walking route, a follower can step down up to three yards where the height check and connected mesh agree on the floor.
A refused walk toward a stationary player uses the two-second retry clock to check a new route for shut doors and sleeping enemies.
After two returns at one footing spot in 30 seconds, a follower follows normally and keeps that spot as its anchor, walking only where the next step has floor.
If repair fails on a complete route, a follower can walk the supported part once,
stopping one yard before the failed sample from the check that verified the most ground along the route.
The next fallback joins the nearest reachable part of the recorded route at or after the last step the bot reached.
Ten seconds at the same spot can hand control to the existing stall rescue.
A trail join samples every yard or less and is limited to ten yards. Without floor or mesh, a sample can use a walked segment within one yard horizontally and 1.5 yards vertically, or the first yard from the follower's feet on a join within five yards horizontally and vertically. At most one sample in a row can miss all of those checks.
Before a follower walks a checked part of the refused route, a failed retry can send it back once to its last level position within eight yards, with a harmless drop and checks for shut doors, hazards and idle enemies.
Formation and spacing points more than one yard above the player need a recorded walking step within five yards horizontally and one yard vertically, including the actual endpoint.
Recorded walk segments use the player's heights and check for solid walls at three heights, ignoring thorns.
The walk to the live player uses ordinary clearance when it is longer than one recording step.
The jump projection only measures progress along the trail. Floor clearance applies to the walking join.
A walk following the player can use the player's latest recorded drop after the player walks on from the landing.
In a player-led group, follow, fight, heal and raise walks can take a short drop to a checked landing.
Blocked sight still requires a connected mesh corridor at the height of the sampled line.
A ground stop first checks for a floor up to one yard above the bot at its current position.
A lift under 0.05 yards sends no correction. A stop can use a nearby mesh polygon only when the height check finds
no floor at the same horizontal position within two yards above or below the bot.
A mesh-only stop keeps a known floor within three yards as the fallback for a later unsupported stop.
A refused native follow or chase waits at least two seconds before retrying the same unit.
A refused raise walk and its cast share a two-second retry. A two-yard move by the healer or body wakes it earlier.
Combat approach checks for a supported path when an enemy is over six yards higher or lower. Ranged bots can still attack in sight, and melee recovery looks for a reachable target or a safe crossing.
Rogue strike recovery uses the ordinary nearby-position search and walk guards, with a final landing check against the target's height.
In player-led five-player dungeons, new and running melee chases across gaps need a complete path or same-height support from the player's recorded trail.
In those dungeons, a bot that sinks more than 1.5 yards from supported ground or a completed walk returns there if no floor is within three yards below and the trail does not support its feet.
Off-mesh follow checks floor, sight, doors and hazards again for each leg of up to 15 yards.

Sliced destination searches hold the destination read lock for each visit. They check the destination generation before
reusing saved positions. A reload retires earlier searches and picks, and the picker skips missing points and unknown maps.

Boat and zeppelin graph nodes sit on walkable docks at timed stops, with directed ride costs for one lap.
The world-thread ride tick checks the bot's movement spline before starting the walk onto the deck.
Followers get four tries at unmarked stops, refreshed at a new stop or when the followed player steps off.
Dock approaches start standing at run speed. The retry checks wait until the bot can move and forget their walk spline then, so a blocked moment spends no try.
Dock walks can use dry, supported partial paths; with a saved pier the landing ends within 2.5 yards vertically of the pier or the deck.
At the sampled Booty Bay and Ratchet stops, followers outside boarding reach first try a dry, supported path of up to 60 yards to the known pier point.
At those stops, getting closer refreshes tries and a refused walk is retried after three seconds. The dry pier edge remains a boarding point.
The Booty Bay sample spans 34 yards horizontally and 2.9 yards vertically.
Ship follow holds ground movement aboard and clears the remembered pier, dock walk, and route cache when the bot leaves.
A ship passenger skips the deck reseat. Once off, it resumes following within a yard of its dry goal or checks for a complete dry walk every second, then every three seconds after the five-second deadline or ship departure.
New movement orders and holds discard the pending landing, as does stopping follow.
A changed master, a queued `fly` order or a started chat `taxi` flight also discards the pending landing.
Only a bot following its bound player can bypass the usual catch-up distance for a missed landing or a ship that has sailed on without the player.
When catch-up becomes due for another follow target, ordinary follow resumes. Every successful catch-up clears the landing.
A follower observed aboard the same ship can use host catch-up after losing its seat. The request waits through swimming and falling, and the destination needs a checked dry floor.
A passenger can leave any stopped boat or zeppelin for the followed player's dry position within 100 yards, supported by static ground or the dry navmesh.
A passenger still aboard catches up to the player's checked position after the player reaches dry ground.
The optional startup ship route upgrade writes its changes in one transaction and keeps existing nodes and walk links.
Outdoor walk repair saves its unfinished maps and failed pairs by node ID in the same transaction as the graph changes.
During startup, the travel graph tracks the navigation tiles it opens, including during the saved ship upgrade.
It releases those tiles before dropping its terrain references.

The host tick is `WorldScript::OnBeforeMapsUpdate`: it calls `BotMgr::Update` and then the pool, battleground, dashboard and (in the slice build) run/feed/trace services. Bots with a master and owned bots are visited first and whole; the rest form a turn queue that the per-tick budget may cut. Bot sessions that are still loading, teleporting or logging out are never cut.
The hired companion loot handler releases Group Loot turns for hires with looting disabled on the world thread after the core creates the corpse's loot. Items, rolls and money stay with the core's normal loot handlers.

The engine and the battleground objective step yield during an active banner Opening cast and interrupt it if its target is gone or unselectable.
The optional battleground pacing uses the existing tracked bot step for both clocks and the existing enemy list for target choice.
The queue service on the world thread is the sole writer of the Arathi Basin and Alterac Valley node caches and their per-base call clocks.
Arathi Basin reads the match roster during its objective step for nearby banner casts, opponents and backup. Its combat decisions can defer the shared objective walk.
Its opponent scan uses the combat engine's target eligibility check, including the unreachable-target cooldown and
retaliation exception.
The optional team plan shares one goal, target and group assignments per side and uses the same objective walk.

The packet hooks check the player's interaction before queueing an acceptance click or a confirmed hand-in.
The world thread finds eligible party bots. The bot's next engine step checks whether it can use the giver at the extended
range. It checks the player's quest result before taking a quest and uses the `talk` reward path for a finished copy.
The step logs successful accepts and whispers any enabled accept refusals to the owner.

The pool checks both registry lists against their counts before loading the roster. Reconciliation, pruning and reset
verification use the same complete read. The account limit uses a fresh, complete read of the account list.
Prune previews use read-only schema checks. Startup reset rechecks guild claims before draining or deleting a bot.
Reset verification counts active characters by ID and checks that their registry entries are gone.

When a trigger check throws, the engine clears every pending trigger order before the next tick.
The reaction engine releases a popped action node even when its check throws.

The one exception is the travel path workers (`host/travel/TbAsyncTravelPath.h`, `runtime/PathJobGate.h`, `AiPlayerbot.TravelPathWorkers`). A free bot's long travel route (`TravelNodeMap::getFullPath`, asked by `MovementAction::ResolveMovePath`) is queued instead of built in its turn. `BotMgr::Update` opens a slice before the pool turns, while the map threads are idle and the world thread waits, and only inside it do the workers read the bot, its map, the terrain and the travel graph. Nothing is unloaded or freed during a slice. A route longer than a slice parks its thread between two navmesh searches (`WorldPosition::getPathStepFrom` is the checkpoint) and resumes in a later slice; before each slice the world thread checks every parked search's bot (still in the world, same map and instance, not teleporting, not grouped) and ends the ones that fail. The navmesh searches of several workers run at once, each with its own Detour query and the core's read lock; the code between searches (the graph walk, the bot's values, the shared leg cache) runs under one token, one worker at a time. The route is handed back on a later turn on the world thread. Grouped bots and bots on transports build their route inline, as before.

Travel searches use the saved graph beyond 300 yards and limit each navigation-mesh query to that distance.
The one exception is the raise walk to the dead player of a five-player dungeon that player leads (`WorldPosition::GetRaisePathTo`): past 300 yards it makes one query, up to 1500 yards in a straight line.
Workers check the slice deadline before starting a search, and overruns reduce the budgets of later travel slices.
The slow travel path log times tile loading, query setup and lock wait, and the core calculation and result copy separately.

The offline auction-house service scans and changes listings under its own world-tick budget.
Scans retain house and auction IDs and resolve the live listings on each step.
The character database commits a sell batch and its remaining round count together.
The seller holds affected listings out of trade until confirmation or a database read of the affected IDs and saved round.
A resumed sell round starts its listing scan after all held listings have been settled.

The dashboard run feed takes step coordinates from the run’s in-memory dungeon plan. The 3D viewer uses the reported world height to choose a floor, so the sender needs no terrain query.

When turn cost logging is enabled, engine turns write to per-thread counters. The host tick switches those counters to a new
interval and collects the previous interval once its last turn has finished. The host resets the window while logging is off.

A hire's starter thrown weapon uses the shared temporary-item guard even when equipped directly into an empty ranged slot.
Casting, stun, combat and item cooldown refusals leave the next starter attempt eligible.
Lasting refusals are remembered for the hire's level and thrown skill. The cache clears above 4096 entries.

Pool poison upkeep checks the equipped weapon and waits for casts and channels while ignoring ranged auto-repeat.

Long rest walks request route reads on the world thread before moving and after each 40 yd gained toward the point.

A healer's party raise check clears her claim, refused mark and stall timer when the map or instance changes.

The host keeps dungeon follower notice cooldowns only for the current login.

Player-facing entry points:

| Entry | Thread and handling |
| :--- | :--- |
| `.bot` command | `PlayerScript::OnCommand`, inline on the world thread (chat opcodes are thread-unsafe and run there). It refuses without the engine or with the module off, and the core then answers the word normally. |
| TBM addon request | `PlayerScript::OnAddonMessageSent` and the supported `.bot` fallback commands copy the requester key and text into the same bounded queue. A separate world `OnUpdate` script drains it. Bots cannot drive the channel. |
| Bot chat (whispers/party) | `PlayerScript::OnChat` (`host/chat/TbChatIn.cpp`) hands a copy to the bot's inbox. The engine checks the resolved order and checks both the sender and the order again when it takes it from the queue. |
| Player text emote at a bot | `PlayerScript::OnTextEmote` (`host/TbEmoteIn.cpp`) keeps a targeted emote within emote range and raises the bot's `receive text emote` trigger with the packet a client would receive; the engine's `emote` action answers. |
| Failed buy/equip | `BotSession::SendPacket` copies the core's `SMSG_BUY_FAILED` / `SMSG_INVENTORY_CHANGE_FAILURE` into a bounded queue; the default strategy's tell triggers read it on the world thread (`host/TbFeedback.h`) and whisper the master. |
| `.tb` console/GM command | `CommandScript` table in `forever/src/TbScripts.cpp`; each handler validates the caller and reads live state through the public API. |
| Player `.tb order` and `.tb role` | The player hook routes through the order handlers, which apply player scope to each resolved target before dispatch. |
| Cast result | `BotSession::SendPacket` may be called from any sending thread; it only touches the cast-result queue's mutex and counters. The engine drains it on the world thread. |

For untargeted long buff orders, the bot's world-thread turn consumes one target at a time as the caster becomes available.
In combat the queue makes no early return and resumes after the fight; a dead bot clears it.
Dispatching a group variant requires the automatic buff quorum among eligible members and an active group-buff trigger.

The `.bot dungeon` trip checks pending summons on the world thread. Automatic portal following runs independently.

`.bot uninvite` uses the core's group hooks for commander bindings and leaves instance eviction to the core.
It clears the removed bot's master in both the host record and the AI.
The session remembers who added the bot so a masterless companion on the same account can use the same logout path.
Binding the alt to a player on its account records that player. Binding it across accounts or returning it to the pool clears the record.
Autonomous alt sessions use their own logout setting.

## Lifecycle and shutdown

At shutdown, ready character saves are confirmed and each remaining creation is logged and released before maps unload.
During shutdown, the pool pauses account selection, account creation and new name claims. If creation is refused,
the pool drops the name claim and keeps the job ready to resume after cancellation.
The seller skips the shutdown refusal in its log, and hiring returns it directly to the player.
Hire gear tiers stay in the active hire record across login, and restart recovery ends the hire.

In builds with the bot engine, the world script loads the module's log level at startup and on config reload.
Log call sites read the cached level, so logging during a bot tick needs no config lookup.
The world script also refreshes the live settings before the other loaders. Map and world updates read those values from memory.
The character deletion hook releases the add-on chat fallback record for that character.

The dungeon teleport order stores the resolved landing, the portal when known on the same map, and the dungeon map. It
uses the same arrival area for the caller's position and pending teleport destination. The area extends around each point
by their 3D separation plus 40 yards, or 40 yards around the landing alone when the portal is unknown. Inside the requested
instance, normal portal follow gets the rest of the wait.

The bot manager records the source instance when a catch-up teleport takes a bot outside. It clears the record on instance
arrival, a change of master or dismissal. The optional portal return extends the door range for the recorded dungeon copy.
The bot manager groups out-of-reach portal notices for two seconds and checks the dungeon copy and followers before sending.
Cross-map catch-up keeps the bot's engine and taxi movement in place until the flight lands.
Companion boarding can use the flight master's node beyond the NPC lookup range, up to the 300-yard local path limit.
Companion boarding saves the player's whole booked taxi route, so the last stop is the goal rather than the next stop.
Companion boarding clears its start time after the bot boards and ignores that same flight until the player lands.
The bot manager lets a taxi flight land before stopping the bot's movement when its owner logs out.
The bot session tracks companion fare waivers separately from the AI. The companion's own logout save keeps the current leg so it can resume without owing any further fares.
Battlegrounds, arenas and test fights cancel pending automatic portal walks and block automatic entry and catch-up teleports.
Party checks and engine startup still run, and the post-wipe return also skips portal entry during a fight.
A checked portal walk into a player-led five-player dungeon waits for movement control and stands the bot up before moving.
Portal walks can retry after an outside fight.
A distant errand can be reported while its own movement continues.

The real leader's death in a five-player dungeon records the map and instance before release. The bot manager holds
automatic exit and keeps the engine running until the player enters an instance, gives a follow, summon or exit order, leaves
the party, logs out, or spends ten minutes alive outside. A leader change or raid conversion lifts the hold and preserves
exit permission. Bots can still follow their living owner in the same copy. The corpse walk uses the stored copy to find
a bot's body from outside. Healers raise fallen members inside while a released player walks back.
The world tick retains the release request for up to 15 minutes while checking for a wipe or recovery. A surviving raiser
out of combat inside the copy ends the pending request; the leader returning alive does not, and the release starts even
when the leader is already inside again. A healer revived at the entrance by a release does not count as a raiser. A dead
member with a self-raise gets up to 30 seconds from the release request, and the two-second bot release window starts
when the wipe is confirmed.
It treats bots already returning from a death in that copy as part of the recovery. The core's normal entrance revive
is used when the script has an inside safe location. The portal's own landing can also be used for a same-copy revive.
An outside survivor returning from a death in that copy uses the existing checked portal entry. The 60-second entry
window starts when the leader returns to the original copy. Logout or a different copy cancels the recovery.
If the returning bot enters combat, the entry job leaves knockback motion intact.
A healer who dies twice on a solo return waits after landing at the same entrance and is skipped when choosing a raiser.
The healer keeps the attempt through ordinary conversation and clears it when a player command is recognized.

An outdoor corpse reclaim or automatic self-resurrection in a player's party starts a movement hold of up to 60 seconds.
The bot manager keeps the engine running for defense and skips the sight wait for catch-up. A successful catch-up, an
order or a living player within 100 yards clears the hold. Raise walks, hazard escapes and checked portal entry can proceed during the hold.

`OnUnitDeath` runs before the core changes the dying unit's death state. It cancels a pending pet load on the bot's update thread, using only the dying bot and its attached pet. The pending database callback owns the pet object and disposes of it after cancellation.

In a five-player dungeon outside a bot-led run, the charm guard applies if a real party member is in the same instance
or the real party leader is returning after release. The map-thread damage hook blocks damage and the next bot update
stops ongoing attacks. A living member whose charm ends through damage puts the party back on the existing damage-break rules.

`BotMgr` owns every bot record and session. A departing bot's engine brain is dropped before its `Player` is deleted.
When a dungeon leader logs out mid-fight, followers clear the leader pointer and keep their AI against enemies attacking the group. The run's target guards limit direct and area attacks while the master is away.
While an unsuppressed enemy reference remains, fewer living party members and pets combined or a drop in their total health at the same count also resets the quiet timer. Idle combat references can hold followers for up to 30 seconds of quiet.
At shutdown the module logs out every bot while the world is still up.
Automatic saves and logout require a successful read of the default settings, including an empty result,
or an explicit save or reset in that session.
A bot whose master logs out normally waits for the configured grace period, then logs out. An
owned bot leaves with its owner, and a quest buddy returns to the pool without using master grace. The dead-to-alive
transition in `BotMgr::TrackLife` is also where the post-revive rescue runs (`relocate::PostRevive`, rules in
`ai/playerbot/policy/death/RelocationPolicy.h`): it moves a masterless bot that keeps dying where it cannot survive,
and sends a stranded sub-10 bot home.

An empty combat or non-combat strategy list after loading is replaced with the strategies from the bot's class kit.
Unreadable strategy rows are logged and skipped while valid rows are kept in load order.
A saved position list keeps its valid entries. A list with only invalid entries keeps the current positions
and prevents automatic saves. An empty list clears the positions.
Attack delays outside 0 to 255 seconds leave the current value intact.

## Policy headers by domain

Guild order and pool lineage stores keep loaded state separate from schema availability. Empty reads need a zero count.
The world update retries unknown reads before resuming guild work or pool lineage rolls.
Saved rows of permanently deleted characters are locked, journaled and removed on the first configuration load.
The next configuration load retries unfinished cleanup before the guild order stores can load.
If removal committed, the retry only reads and reports the recorded removals.
Cleanup requires the audit table and its columns. The startup warning distinguishes a missing table from an incomplete one.
The guild order store is disabled for the run if the schema confirms the order table is absent at startup.
Pool spawn and scatter wait for lineage data before deciding whether a bot is an alt.

Pure decision rules live in `*Policy.h` headers grouped by domain: `ai/playerbot/policy/<domain>/` for bot-AI rules (ah, bg, class, combat, death, dungeon, gear, group, guild, heal, item, loot, move, profession, pull, quest, raid, rpg, town, travel, world) and `runtime/policy/<domain>/` for lifecycle/service rules (ah, class, guild, hire, infra, lfg, movement, pet, provision, pvp). Includes use paths relative to the existing include roots (for example `playerbot/policy/travel/TravelRoutePolicy.h`), so no new include directory is needed.

## Onyxia observer

The opt-in Onyxia observer is a module host service (`forever/src/host/TbOnyxia`). It exists only in the slice build.
A GM starts a watch with `.tb onyxia <bot> observe <boss-guid>` or `.tb onyxia <bot> ground <boss-guid> <tank>`.
Observations and watches are cleared independently for each bot and instance. Its core-free phase policy is covered
by `tools/test_forever_onyxia.cpp`.

The ground hold supplies the saved pet stance to the module's save and dismissal hooks. The next ground tick resumes the
hold on a pet still present after a save. A player's stance order takes priority over the ground hold for that pet number.

## Raid groups

Forever raid groups are module-only: the host converts and seats through the core's public `Group` API, and the raid layout reuses the plain-data `runtime/RaidLayoutPolicy.h` unchanged (`forever/docs/RAID-GROUPS.md`).

Level-60 raid healing and tank defensive timing read the unit's current attackers and the module's boss index.
Routine raid healing uses the same combat scope and reads the target's role, attackers and periodic damage auras.

## Dungeon run movement

The host selects the step-off point with sight and the run policy decides whether to order the walk.

The Deathwalker's Spirit uses the creature keep-out ring for all roles while the run continues past it.

On a direct update from 0.4.1 with the original route table schema, the world migrations back up all eight route tables
and reset shipped routes before applying pending updates. Notices cover keys shipped in 0.4.1 or written by a pending
file. If updater history still shows 0.4.1 and any route table columns differ, the backup step records a skip notice.
Startup checks the notice table and its columns before reading or marking notices.

Failed melee, spell and healing walks share a per-target retry clock across actions in player-led dungeons and raids.
Buff upkeep reads the run's active pull so it keeps the usual mana reserve while a shot or body pull is under way.
Fight-back pulls with an authored kill order and `cc_always` entries use the existing pre-pull Sap wait and opening
mark dispatch in bot-led five-player runs.
Short swims to a plan point use the existing move order, arrival check and follower orders.
The lead's breath hold keeps the floor rescue inactive while the bot refills just above the liquid.
In player-led five-player dungeons, the breath watch also runs when dungeon run swimming is disabled.
The walk made to open a door ends before the leaf, on the side the opener stands on, within the object's reach.
The bot with the order to open a gate is not held by the shut-door check of that gate.
The run policy recalls a fetching tank when the waiting party is attacked or a member dies.
The movement guard reuses a recent door refusal only while the same door is still closed.
An off-spawn wanderer can get a delayed retry after a dead-zone cancellation. Each retry checks the approach again.
A failed stand pull can retry its missing target with the existing body pull and route checks after a minute of waiting in a bots-only dungeon.
Stand pulls treat unselected slots in random creature pools as absent when checking the named pack and its formation.
Normal walks reuse the loose-pack pull for unassigned pool members along the checked route.
After the usual pull attempts fail against an enemy that stayed in place, the run pauses with the reason.
With away locate enabled, a confirmed stationary enemy can use the same route check before its stand-pull wait ends.
The shut-door watch remembers which side a member approached from while the member touches the door's middle.
Bot-led followers keep the core's usual follow and use the lead's feet for a goal that falls over three yards below the lead on foot.
A bot-only dungeon follower over 15 yards behind can clear its route and try a checked 3–6 yard floor walk after five
reported follow successes and eight seconds with less than one yard of motion. Each bot gets three attempts per run.
Rest and wait phases keep the watch. A follower can recover during those phases once the lead stops and any seated meal ends.
If the checked launch fails, the next attempt uses the point generator on a checked straight segment to the same goal.
After the two-second stall watch, a follower in a five-player run with only bots can join a fresh on-foot segment
within six yards in 3D. Bot-led parties with a player use four yards.
Gaps between follow actions preserve the track's stall time while the follower stays in place.
A stalled or unsupported standing follower near that trail stays on foot in a party of bots alone.
A stalled follower without floor support can take one checked downhill step onto the trail if no same-level join exists.
A stalled or unsupported standing follower also stays on foot or dismounts when this drop route is available.
A follower on confirmed floor with a complete path to the lead still uses ordinary follow.
The checked route keeps recorded heights in one walk to a sample within 1.5 yards of the lead
or the first supported sample at least eight yards along the trail.
With only bots, a seated or standing stop of at least one second also counts as an end.
A dry resting place after a recorded step down of more than one yard needs a floor reading at that point.
For a party of bots alone, checked shallow water also counts as an end once the lead has moved on or rested there.
Once the walk finishes, ordinary follow or stalled swimmer recovery takes over.
The short join allows up to 2.5 yards of height change and skips static sight through the slope model.
The crossing checks damaging liquid at the recorded walking height and still respects doors, exits, clouds and run holds.
Automatic meals can wait up to eight seconds while a follower is stopped without floor support within join range
of a fresh trail segment above the lead.
A stalled swimmer in a bot-led party can join a visible lead sample within 12 yards and replay up to 40 yards, with a clear vertical rise as a fallback.
A queued swimmer bring gives the follow attempt at least eight seconds to run before it can move that member.
In runs with a player in the party, the watch keeps sampling during pauses and the run moves any blocked stay or return point to that bot's current position.
During a pause, the live run door check uses the current walk's action, and the player's dungeon door checks cover walks to enemies.
The run keeps successful plain gate clicks by object and leg, gathers held members on their side, and holds the lead until they cross or the wait expires.
A shut gate can send an interrupted crossing back to a stand point. An open gate releases only the members in range when it opens.
An unattacked bot can reopen a timed gate that shut between the whole bot-led party and its enemies.
A refused leader stay walk can use a checked prefix inside its current key door's opening range (10 yd for a door that shut again).
For a key door outside the current leg's rules, a bot-led run clears its door hold on a death, regroup, or return walk, or when its leader moves more than 40 yards away.
The run checks for pets to hold before sending the boss-door gather walk, since a bot can still be between AI turns.
The full-wipe retry keeps the short timeout and requires both the inside door position and the normal gathering distance.
Exact hop chains use the shared follow and formation-station hold while scripted crossing orders keep their normal route.
The stand leash and idle-pack hold use the pull hold's saved stance only when they park the same pet number.
A pet save considers the pull hold only when it belongs to the pet being saved.
When the stand leash, idle-pack hold or charm hold ends, a pull hold for another pet lets the current pet regain its stance.
A cancelled Dismiss Pet parks a pet again only for a hold of that pet.
A stance order ends the holds, and a stance saved for another pet stays owed to that pet.
When only held bystanders remain, the party can follow the route while the core still reports combat.
The fallback gives scripted bystanders time to evade.
The reset-water rule keeps a twice-reset outsider out of target selection for the fight, even while the row's pack is engaged.
The active pull target takes priority over earlier water releases unless the target is deep underwater.
The same walk starts once only calm water enemies remain. The policy remembers serious harm even from an incomplete enemy list.
The lead bot keeps its combat engine for the active pull when the run would otherwise switch it to the non-combat engine.
For a forced combat drop, it checks a 60-second delay from the read that classified each enemy as calm and requires the party to be more than 40 yards from each of them.
Pausing clears the water-enemy history and disables the host's water target and drop gates. The first tick after a resume checks the live fight again.
The gate blocks the per-member drops for held, far, return, wedged and leftover combat, the whole-party sweep, and the walk order's unattackable drop. It also covers stop and finish cleanup, stale combat cleanup, and the AI reset timeout.
Rest rows wait for the real combat flags to clear for up to 60 seconds before carrying the rest to a later stop.
An ordinary bot-led pull's second attempt can reuse the body-pull approach and pullback return after a single route check.

## Run rituals

For player-started rituals, the module checks the starter's group and bot ownership before assigning any bot.
The fill yields to active runs and player orders. Automatic altar walks check the route for shut doors and idle enemies.
Only spawned multi-user ritual objects in dungeons, supported scripted altars and spell-created rituals qualify.
Summoning portals exclude the recipient recorded for the channel and require the core's interaction check before assigning a helper.
Automatic portal help requires the bot owner to be in the portal's map instance and outside a teleport.
Portal completion uses the core's participant count. Refused clicks consume a helper slot, and the portal keeps its attempts and whisper state until it disappears.
Group combat, an unusable object, the final ritual spell or enough counted users ends the target and releases its holds.
A new real-player click can start an altar again. The channel scan keeps a completed portal closed until the object is gone.

A run's `ritual` step (summoning-ritual altars such as Uldaman's, #872) is a module host task in the slice build (`forever/src/host/run/TbRunTasks.cpp`, rules in `TbRunRitualPure.h`, covered by `forever/tools/test_run_tasks.cpp`). Between world ticks it keeps only GUIDs, run/step identity and plain observations. Participant reservations exclude player autofill while allowing approach movement; the AI hold starts only at the altar. A token identifies the reservation, so cancellation cannot release a newer owner's hold. Every tick rechecks roster ownership, instance and explicit-order sequence. Pause, stop or step change releases the task's reservations and its own movement/casts, and a newer explicit order wins. The task starts only from an encounter at rest (NOT_STARTED, or a FAIL the script keeps), and only the instance event starting counts as success. No core changes or background world access are involved.

Loot bag snapshots identify their plan row. The run credits any holder it reads and can wait up to 10 seconds per row
for a connected member to enter the world.

The player-tank guide gives the player the ritual and other event starters. It follows the plan's object and encounter
reads and can send a bot to open an ordinary object. Its list of scripted opens keeps those interactions with the player
and gives each a warning. The guide records which states of each step it has announced so crossing the search boundary
does not repeat chat. While the tank or a party bot is dead, it clears those records for the current step so the instructions
can repeat after recovery. A fallen companion gets one notice per death and the steps continue.
The guide's combat check covers party members in the same instance. A bot checks for combat and deaths again before using
the object.
The guide's target selection and damage checks share the exception for visible guardians in a bot's sealed side room.
The world tick expires the guide's inactive attacker timers and player watches, including after the last guide ends.
It retires a finished guide's record after the bot it started with has logged out.
A bot-led run paused solely for a player can regroup after the roster confirms the player left and the party is out of combat.
With the raid guide enabled, the player leads and pulls, bot tanks keep their roles, and the guide issues no movement orders.
An untouched enemy that stays on a healer or wounded member for three seconds can be taken by one damage bot with single-target attacks.

The guide and the mid-dungeon start use an open door as proof that a conversation which opens it is complete.

## Related boundaries

Return walks on an incomplete path pause after the existing allowance for progress toward the lead bot runs out.

The runner guard shares targeting, movement and pet rules across active dungeon runs and eligible player-led dungeon parties. Each scope has its own setting, and both use the same cached pack read.
The run tick matches early casts to the runner's active effects at first sight of flight and carries early slow refusals into the event.
The player-led chase guard uses the attacker scan's cached nearby enemies and checks the straight approach before movement.
It checks the active movement path as well, using the points the core already calculated.

Player-facing boundaries, gameplay quirks and project non-goals are catalogued in [Known Limitations & Quirks](../play/known-limitations.md).

Placement order lifetime: a successful `guard` cancels queued automatic walk-backs and replaces the hold; a failed guard keeps it. `resume` waits for its own follow result even when another order is queued. A failed follow keeps the placement and tells the connected commander. Automatic walk-backs and row-release follows do not supersede a pending minimap ping; explicit commands still do.

Run glue holds no reference into a host table across an engine action or an order: the lifted lead's engagement copies what it needs, and writes its result through a fresh find that accepts only the same lift (`NoteLeadEngageResult`, `forever/src/host/run/TbRunHoldPure.h`); the order drain finds its record again before every order; `run::Update` uses a record pointer only while the run table still holds it. A bounded check of the run record's death containers (`forever/src/host/run/TbRunSanity.h`, `TortoiseBots.Run.CorruptAbort`) runs at fixed host sites and names the first site that sees a corrupt record. Covered by `forever/tools/test_run_heap_1215.cpp`.

An opted-in body pull stores its outbound path so the tank can retrace it. The combat engines hold automatic
attacks until the tank returns and an enemy reaches the fight point, or until the run pauses or stops.
The healer can cast support during the hold.
The last enemy out of sight on a fight-back pull can use the same checked path and return under the pack cleanup rule.
On resume, a gathered party at the firing stand can retry there when the regroup has seen no deaths or owed wipe return.

The tank remembers the enemy the player opened on and arms its melee swing in reach before the combat engine runs.
On pulls without a boss, the opening enemy takes priority until the tank lands a swing or damaging ability,
or eight seconds pass.
Ground reach and fight retries pause movement while the opening timer continues.
A known shut door rules out the opening enemy.
Healer rescue takes priority during that window when the selector finds an eligible enemy and keeps the tank in combat.
Boss fights include bosses attacking nearby party pets. They use the existing opening preference after orders, marks and
ordinary rescue checks. A damaging ability or the timer ends that preference.
The action engine uses that choice for queued and direct actions. Attack and pull orders take precedence.
The opening lock covers temporary target invalidation and allows target selection when the tank has no target or victim.
Combat exit still checks nearby hostile attackers once the opening ends.
Tank assist checks the taunt cooldown, threat lead and approach route before approving a switch to a loose enemy
on a healer or caster. A tank holding a dungeon boss stays on it; other tanks may switch. A successful switch starts the four-second pause.

The patrol wait can end a pull as uncleared while a patrol is alive. Later patrol checks can still see it.
If an enemy still holds loot the route needs, the run handles that enemy before skipping the pull.

Before pulling a boss with a marked door, a bot-led run checks the door state and which side each member is on.
It reads the boss's defeat on the approach and boss steps. Damage memory excludes idle bosses from self-defense
during a running dungeon plan.

Partial revive recovery uses the existing revive return to own movement until the party rejoins. It walks cleared plan points in either direction and keeps both refusal reasons for the bring event.

Run combat orders release movement in the host order layer, before native attack dispatch. An event policy emitting an attack is not evidence that stay was released: host dispatch and the subsequent out-of-combat leader hook are both covered by `forever/tools/test_run_attack_release.py`. Only registered run leaders suppress restored follow; other members keep it after attack/assist orders. This does not change core movement or navigation.

Ordered rogue openers use a single three-second clock per bot and target, checked before the next combat decision can sleep.
