---
id: developers-host-api
title: Host Seams & Module Contract
category: developers
summary: "How the Forever module attaches to ForeverCore: bot sessions, lifecycle, script hooks, command entry points, host services, and data mirrors."
tags: [host-api, seams, c++, sessions, packets, contract]
relates_to:
  - developers-architecture
  - developers-strategy-engine
---

# Host seams and module contract

**Target:** ForeverCore (TrinityCore-based, branch `forever`) at the commit pinned in `forever/PINNED_CORE`.

**Purpose:** describe the generic core/module boundary the Forever build actually uses.

The core exposes generic capabilities. TortoiseBots assigns bot meaning to those capabilities.

```text
ForeverCore
    -> sessions, script hooks, public Player/Unit/Group APIs, DB2 data
TortoiseBots
    -> bot records, sessions, AI, commands, host services, gameplay behaviour
```

Normal gameplay systems do not need bot state. Do not reintroduce `WorldSession::GetBot()`, `WorldSession::SetBot()`, `Player::m_bot`, `sPlayerBotMgr`, `PlayerBotEntry`, or scattered module singletons into the core.

## 1. Build contract

| Option | Meaning |
| :--- | :--- |
| `BUILD_TORTOISEBOTS` | Builds the module library. Off by default; the core then builds and runs with no bot code. |
| `TORTOISEBOTS_SLICE1` | Also builds the legacy bot engine: the `ai/playerbot` files listed in `forever/SLICE-W4.txt`, the replaced factory and context sources, the shared run/why-trace runtime units, and the engine-facing host services (`forever/src/host/TbHost*.cpp`). |

The module refuses to configure beside the core's own PlayerbotV2 module: two bot systems would register two `.bot` command sets and two session drivers.

Sources are compiled from `forever/src` (recursively) plus the slice list. `forever/src/host` holds the host services and ForeverCore helpers.

## 2. Bot sessions

A bot is a `TortoiseBots::BotSession`, a `WorldSession` subclass created with the core's `isBot` flag. It uses only public `WorldSession` members.

| Aspect | Behaviour |
| :--- | :--- |
| Login | `BeginLogin(characterGuid)` starts the core's `LoginQueryHolder`. It enters the world through `HandlePlayerLogin` on the world thread after the [bot login checks](#bot-login-checks) pass. |
| Transport | No socket. The core skips socket teardown and the account-level `online` write, and clears only the bot character's online flag. |
| Server packets | The session reads the packets listed below. |
| Cast-result queue | Thread-safe; any sending thread may push. The engine drains it on the world thread at the start of the bot's turn. A refusal the engine caused synchronously is counted instead of queued. |
| Failure queue | The core's failed purchases and equipment changes (`SMSG_BUY_FAILED`, `SMSG_INVENTORY_CHANGE_FAILURE`), reduced to the opcode and the core's result code. Thread-safe; the engine's tell trigger takes one on the world thread and the notice is consumed when it is raised, so the same failure is never whispered twice (`host/TbFeedback.h`). |
| Teleports | The session acknowledges pending teleports and calls the host's teleport hook so the engine sees the landing. |
| Logout | `RequestLogout(reason)`; the next tick logs the character out. The engine brain is destroyed first. |

The session drops other server packets. It copies `SMSG_SPELL_FAILURE`, `SMSG_CAST_FAILED` and
`SMSG_SPELL_DELAYED` for the bot's own cast into the bounded cast-result queue. It keeps the fields of
`SMSG_READY_CHECK_STARTED` for the engine's `ready check` trigger (`host/TbReadyCheck.h`). The bot replies through
the core's response handler. `SMSG_PARTY_UPDATE` discards a pending ready check when the bot leaves its group.
`SMSG_ROLE_POLL_INFORM` is kept for the world tick, which answers through the core's `CMSG_SET_ROLE` handler
(`host/TbHostLfgRoles.h`). `SMSG_BUY_FAILED` and `SMSG_INVENTORY_CHANGE_FAILURE` feed the failure queue.

The session keeps `SMSG_SUMMON_REQUEST` and `SMSG_PARTY_INVITE` pending for the world thread, which answers through
`Player::SummonIfPossible` and the core's `PartyInviteResponse` handler (`host/TbHostSummonFlow.h`). It records the
opcode of each quest-share offer. The share poll takes a hand share (`SMSG_QUEST_GIVER_QUEST_DETAILS`) with its
sharer as the quest giver and the game's party offer (`SMSG_QUEST_CONFIRM_ACCEPT`) with no giver.

The session copies an owned alt's `SMSG_GUILD_INVITE` and any bot's enabled `SMSG_PETITION_SHOW_SIGNATURES` into
a host slot per bot for the world tick (`host/TbHostAltGuild`). The signature-list packet carries no sender.
The service reads `CMSG_OFFER_PETITION` on the offering session (`ServerScript::OnPacketReceive`) and keeps
a short-lived record of the sender. An owned alt signs only offers from its own account and a pool or free bot
checks the sender's permissions (`host/TbHostCharterSign`). A request from anybody else can neither sign nor
clear a stored record. A queued client packet keeps its four opcode bytes at the front of the buffer
(`WorldSocket::ReadDataHandler`). The hook reads the offer from the packet's read position at the payload.

### Bot login checks

The bot session queues one asynchronous statement after the core batch. It returns one row of counts.
A missing count row or a positive count with an empty batch result leaves the bot outside the world, with
no player to save. The session logs the failed check without identifying the character and retries after
30, 60 and 120 seconds, then every five minutes. A player's bot sends that player one message after the
third refusal. Client logins use the core path.

The counts cover the following batch statements. `guid`, `owner` and `characterGuid` refer to the character ID.
The index column lists the leading key used for each lookup. Talents, PvP talents and glyphs cover every
spec, as their login queries do. Optional inventory joins only supply item fields. The inventory count
keeps the inner join that determines whether a row loads.

| Character table | Login statement | Rows counted | Index |
| :--- | :--- | :--- | :--- |
| `character_inventory` | `CHAR_SEL_CHARACTER_INVENTORY` | `guid` with an existing `item_instance.guid` | `idx_guid(guid)` and item instance `PRIMARY(guid)` |
| `character_queststatus` | `CHAR_SEL_CHARACTER_QUESTSTATUS` | `guid` and `status <> 0` | `PRIMARY(guid, …)` |
| `character_queststatus_objectives` | `CHAR_SEL_CHARACTER_QUESTSTATUS_OBJECTIVES` | `guid` | `PRIMARY(guid, …)` |
| `character_queststatus_objectives_criteria` | `CHAR_SEL_CHARACTER_QUESTSTATUS_OBJECTIVES_CRITERIA` | `guid` | `PRIMARY(guid, …)` |
| `character_queststatus_objectives_criteria_progress` | `CHAR_SEL_CHARACTER_QUESTSTATUS_OBJECTIVES_CRITERIA_PROGRESS` | `guid` | `PRIMARY(guid, …)` |
| `character_queststatus_objectives_spawn_tracking` | `CHAR_SEL_CHARACTER_QUESTSTATUS_OBJECTIVES_SPAWN_TRACKING` | `guid` | `PRIMARY(guid, …)` |
| `character_queststatus_rewarded` | `CHAR_SEL_CHARACTER_QUESTSTATUSREW` | `guid` and `active = 1` | `PRIMARY(guid, …)` |
| `character_queststatus_daily` | `CHAR_SEL_CHARACTER_QUESTSTATUS_DAILY` | `guid` | `idx_guid(guid)` |
| `character_queststatus_weekly` | `CHAR_SEL_CHARACTER_QUESTSTATUS_WEEKLY` | `guid` | `idx_guid(guid)` |
| `character_queststatus_monthly` | `CHAR_SEL_CHARACTER_QUESTSTATUS_MONTHLY` | `guid` | `idx_guid(guid)` |
| `character_queststatus_seasonal` | `CHAR_SEL_CHARACTER_QUESTSTATUS_SEASONAL` | `guid` | `idx_guid(guid)` |
| `character_talent` | `CHAR_SEL_CHARACTER_TALENTS` | `guid` | `PRIMARY(guid, …)` |
| `character_pvp_talent` | `CHAR_SEL_CHARACTER_PVP_TALENTS` | `guid` | `PRIMARY(guid, …)` |
| `character_glyphs` | `CHAR_SEL_CHARACTER_GLYPHS` | `guid` | `PRIMARY(guid, …)` |
| `character_aura` | `CHAR_SEL_CHARACTER_AURAS` | `guid` | `PRIMARY(guid, …)` |
| `character_aura_effect` | `CHAR_SEL_CHARACTER_AURA_EFFECTS` | `guid` | `PRIMARY(guid, …)` |
| `character_aura_stored_location` | `CHAR_SEL_CHARACTER_AURA_STORED_LOCATIONS` | `Guid` | `PRIMARY(Guid, …)` |
| `character_spell_cooldown` | `CHAR_SEL_CHARACTER_SPELLCOOLDOWNS` | `guid` and `time > UNIX_TIMESTAMP()` | `PRIMARY(guid, …)` |
| `character_spell_charges` | `CHAR_SEL_CHARACTER_SPELL_CHARGES` | `guid` and `rechargeEnd > UNIX_TIMESTAMP()` | `idx_guid(guid)` |
| `character_pet` (pets and slots) | `CHAR_SEL_CHAR_PETS` | `owner` | `owner(owner)` |
| `character_battleground_data` | `CHAR_SEL_CHARACTER_BGDATA` | `guid` | `PRIMARY(guid)` |
| `character_cuf_profiles` (raid frames) | `CHAR_SEL_CHAR_CUF_PROFILES` | `guid` | `PRIMARY(guid, …)` |
| `character_bank_tab_settings` | `CHAR_SEL_CHARACTER_BANK_TAB_SETTINGS` | `characterGuid` | `PRIMARY(characterGuid, …)` |

Expiry between reads can reduce a cooldown or charge count. A reduction never causes refusal because the check
uses positive counts only and the count runs second. The core handles aura expiry after reading the rows.

The login count leaves out the following rows.

| Character table | Login statement and condition | Reason |
| :--- | :--- | :--- |
| `mail` | `CHAR_SEL_MAIL`, `receiver` | A delivery between the batch and the count can make a healthy empty result disagree. |
| `mail_items` | `CHAR_SEL_MAILITEMS`, joined to `mail` by mail ID and filtered by `mail.receiver` | A new delivery can add attachment rows during the same interval. |
| `character_pet_loyalty` | Separate read joined to `character_pet` by pet ID and filtered by owner | The core reads loyalty inside the stable loader, after the bot gate, without a batch result to compare. |
| `pet_aura`, `pet_aura_effect`, `pet_spell` | `CHAR_SEL_PET_AURA`, `CHAR_SEL_PET_AURA_EFFECT`, `CHAR_SEL_PET_SPELL` by pet ID | The core reads these when the pet is summoned, in a separate batch. |
| `pet_spell_cooldown`, `pet_spell_charges` | `CHAR_SEL_PET_SPELL_COOLDOWN`, `CHAR_SEL_PET_SPELL_CHARGES` by pet ID with their expiry filters | The summon batch reads these separately too. |

## 3. Lifecycle

`BotMgr` is the only owner of bot records and sessions.

```text
BotMgr::Login(characterGuid, master, free, pool, owned, engine, allowRaid)
BotMgr::Logout(characterGuid, reason)
BotMgr::LogoutAll(reason)
BotMgr::CreateCharacter(accountId, name, race, class, gender, surname)
BotMgr::Update(diff)            <- WorldScript::OnBeforeMapsUpdate
```

Rules the manager enforces:

- **An outdoor party bot waits up to 60 seconds after reclaiming or automatically reviving itself** while its player is
  dead, a ghost or more than 100 yards away. If the player is alive, the bot catches up as soon as the teleport checks pass.
  Walking to raise a party member, leaving a harmful ground effect and normal portal entry remain available during the wait.
- **One bot session per game account**, except when the game account belongs to the same Battle.net account as the
  active owner and all bots already on it are that owner's alts.
- **A new character gets a rolled look.** `CreateCharacter` picks one valid choice for every customisation group the race and gender have (from ForeverCore's own DB2 tables), checks the set with the core's appearance check and keeps the default look if the check refuses. Only creation rolls; an existing character keeps the look it loaded.
- **Free mode requires a masterless bot and an engine.** A bot in free mode grinds, loots and corpse-runs on its own.
  A masterless bot without the engine stands still.
- **A masterless bot that keeps dying is moved out.** On the dead-to-alive transition `BotMgr::TrackLife` calls `relocate::PostRevive` (`host/TbHostRelocate.cpp`, rules in `ai/playerbot/policy/death/RelocationPolicy.h`): a pool or otherwise free bot, with no master and no real player in its group, standing where the validated area level exceeds its own by more than five (or in a guarded hostile town, an isolated start zone or a town death loop) after the deaths the rule needs, is teleported once to a validated level-fitting zone; a sub-10 bot woken outside its band is sent home instead. `AiPlayerbot.RelocateHopelessDeaths = 0` turns both off.
- **The owner reclaims the character.** If the account's real session starts loading while a bot is in the world, the bot is asked to log out after a short guard window; its `Player` leaves and the human keeps the character.
- **Master grace.** A bot whose master logs out normally waits for `TortoiseBots.Slice.MasterGraceSeconds`, then logs
  out. A player's own companion alt leaves without grace when that player logs out, even if the alt has no master.
  In a dungeon fight, five quiet seconds end the combat hold. Only unsuppressed PvE references can extend it to 30 seconds.
  A returning master ends the hold immediately.
  Alts playing on their own follow `AiPlayerbot.AltBotsLogoutWithOwner`.
  A quest buddy returns to the pool without using master grace.
  Logging out clears the cooldown for notices about followers falling behind in dungeons.
- **Owner leaves the party.** An ordinary owned bot with a known owner account stays with the surviving party and waits in place for orders until a character on that account rejoins.
- **Party removal.** A successful `.bot uninvite` clears the master in the bot manager and the AI.
- **Creation during shutdown.** A shutdown countdown pauses new bot characters, including hires. Cancelling it allows them again.
- **Pool during shutdown.** The pool pauses account selection, account creation and new name claims.
  A creation refusal removes the name claim and preserves the job's races and retries.
- **Seller during shutdown.** The seller pauses its updates and keeps its one-time error log available for creation failures.
- **Hiring during shutdown.** A shutdown refusal goes to the player without a retry or an error log.
- **Hire set tiers.** The host resolves a set's tier from the first hire gear tier that includes one of its pieces.
- **Shutdown saves.** The world script gives pending character saves five seconds total before it saves and logs out bots.
- **Saved bot settings.** Automatic saves and logout can write the default settings after a successful read,
  an explicit save, or a reset in that session.
- **Pool bot settings.** An unassigned pool bot keeps its stored values until it loads them after a player takes it.
- **Startup travel graph.** `GenTileScope` holds each `TerrainInfo` through startup travel graph loading.
  It tracks newly opened navigation tiles from construction and releases them before dropping its terrain references.
- **Ship boarding.** A finished movement spline lets the ride start its approach even when a movement flag is still set.
- **Travel workers.** The travel pass deducts slice overruns from later passes. Logout lets a cancelled search reach its next checkpoint so it releases the player before deletion.
- **Module verbosity.** With the bot engine built, the world script applies `TortoiseBots.LogLevel` at startup and on
  config reload. The level gates `TB_LOG_BASIC`, `TB_LOG_DETAIL` and `TB_LOG_DEBUG` at their call sites.

## 4. Script hooks

The module registers no core patch. `AddSC_tortoisebots` creates the scripts below.

Both config hooks load `host/TbLiveKeys.cpp` before the module's other settings. The run tuning loader uses the shared
cache for the shut-door, idle-pack floor and Blink gates. It copies the raid shut-door setting into run tuning for
decision capture and replay. `OnConfigLoad` reports a single count of missing settings.

At world start the engine reads its settings. If hiring is enabled, the world script removes overlapping core hire brokers.
The script removes their spawn records before quest travel indexes them and queues their deletion from the world database.
If a config reload first enables hiring while overlapping brokers are present, the log calls for a restart because loaded
creatures stay in the world when their spawn records are removed.

| Script | Hook | Use |
| :--- | :--- | :--- |
| `tortoisebots_world` | `OnConfigLoad`, `OnWorldInitialized`, `OnBeforeMapsUpdate`, `OnAfterReload`, `OnShutdownInitiate`, `OnShutdownCancel`, `OnShutdown` | Run the bot pass and services, manage character creation during shutdown, and save bots. |
| `tortoisebots_player` | `OnCreatureKill`, `OnPlayerKilledByCreature`, `OnQuestStatusChange`, `OnLootItem`, `OnMoneyChanged`, `OnSpellCast`, `OnChat`, `OnChatSent`, `OnLogin`, `OnLevelChanged`, `OnFreeTalentPointsChanged`, `OnTalentsReset`, `OnLogout` | Dashboard events, bot life counters, commander chat orders, per-login/level syncs, engine teardown, and a count of executed auto-repeat ranged shots (the run leader's participation clock, `runtime/RangedShotLedger.h`). |
| `tortoisebots_player` | `OnSpellCast` | Queues ritual completion casts and copies the summon recipient with the caster and cast GUIDs for the world thread. |
| `tortoisebots_unit` | `OnDamageSpell`, `OnHealOutcome`, `OnUnitDeath` | Death and fight numbers, and the copy in which the real leader died, for the world tick. Cancel a dying TortoiseBots character's pending pet load before the core clears the active pet slot. |
| `tortoisebots_unit` | `OnHitOutcome` | Landed normal swings supply the target and time for rogue strike recovery. |
| Hired companion loot turn (`TbHireLootTurn`) | `UnitScript::OnUnitDeath`, `WorldScript::OnBeforeMapsUpdate` | In the engine build, queue the creature's identity on death and release the turn on the world thread through the core's creature release path. The holder can release without opening the loot window. |
| `tortoisebots_group` | group hooks | Group bookkeeping used by the host services. |
| `tortoisebots_abandoned_instance` | `PlayerScript::OnMapChanged` | Preserves the wait when the leader releases outside a five-player dungeon and can still be linked to its copy. An instance arrival ends the wait. The bot manager also lifts the hold when the party changes leader or becomes a raid. |
| `tortoisebots_server` | `OnPacketReceive` | Reads the minimap ping for a pending commander placement and queues object clicks. The world thread checks ritual objects for automatic fill when enabled and uses the summon routes only for meeting stones. The core handles the original packets. |
| `tortoisebots_server` | `OnPacketReceive` | Records the real dungeon leader's release request and copy. The world tick waits up to 15 minutes; a healer released at the entrance is not a raiser, a leader already back inside alive still gets the release, and a surviving raiser at the bodies holds it. It releases the bots at the entrance after confirmation and uses checked portal entry for bots already alive outside. |
| `tortoisebots_commands` | `CommandScript` table | The `.tb` GM/console commands. |
| Player command script | `PlayerScript::OnCommand` | Claims `.bot` before the core's lookup; without the engine or with the module off it declines and the core answers. |
| Addon script | `PlayerScript::OnAddonMessageSent` | TBM addon channel; queues requester key + text for a separate world `OnUpdate` drain, and records that the character's client has the add-on (which stops the one-time add-on hint). |
| Chat-in script | `PlayerScript::OnChat` | Copies whispers/party lines into bot inboxes. |
| Other host scripts | `PlayerScript::OnCommand` for `.autogear`, `ServerScript`/`PlayerScript` fight-monitor and battleground/LFG hooks | Registered by their host services in the slice build. |
| Mimic consumable | `PlayerScript::OnItemUse` | A real player's item use is copied as its item entry to each of his bots that has the mimic toggle (`host/TbHostMimic.*`); the bot's trigger poll hands it to the engine, which casts the class/level equivalent. The hook returns false, so the master's own use is untouched. |
| Raid chat | `WorldScript::OnUpdate` (1 s tick), `PlayerScript::OnSpellCast`, `UnitScript::OnUnitDeath` | The party/raid mechanic calls (`host/TbHostRaidChat.cpp`, rules in `host/TbRaidChatPure.h`). The cast and death hooks run on a map thread; they read only the unit in hand and the actor's own group reference, queue guids, entries, the map instance and that group id, and never a member list. The world tick resolves the queued group by its id, checks the audience and the wipe count, runs the rate limits and sends; a boss line goes to every group on the creature's tap list, and a priest in Spirit of Redemption counts as lost for the wipe test. Off by default (`TortoiseBots.RaidChat.Enable = 0`): every hook returns at its switch check and the tick does nothing. The config is read on `OnConfigLoad` and again at world start, when the spell store can resolve the bomb ids. |
| Charmed party members | `UnitScript::OnDamage` | In eligible [five-player dungeons](../play/dungeons-and-raids.md#crowd-control), the hook checks live charm state for bot damage, including pets, periodic effects, and shots in flight. A living party member in the same instance with a damage-break charm keeps the existing combat rules. |
| Player-led chase guard | `UnitScript::OnHitOutcome`, `UnitScript::OnDamage` | Records creature attacks on party members, including resolutions that deal no damage and periodic damage. The chase guard reads the latest contact for five seconds. |
| Player-led opening hold | `UnitScript::OnHitOutcome`, `UnitScript::OnDamage` | Starts the clock on the party's first damage dealt or taken. A landed melee hit on a living party member ends the hold even when fully absorbed. The clock and release clear once the party leaves combat. |

For `.tb spellcheck`, the arena passes the caster from the spell damage hook so the check can read Serpent Sting's
ranged attack power at the tick. The healing hook supplies the raw amount before the missing-health cap.

## 5. World tick

The server packet hook reads quest acceptance and reward clicks from a copy and checks the owner's interaction.
It queues eligible accepts and queues a reward click only after the core sends the same player and quest's completion reply.
The world thread distributes the notes to eligible party bots. Each queue keeps up to eight notes per player or bot.
On the next engine step each bot rechecks its eligibility in the original instance. It checks the player's quest state on
accepts. Hand-ins require a finished bot copy and use the reward path shared with `talk`.
The bot records one quest ledger event on acceptance. If refusal messages are enabled, it whispers the owner the reason
once per bot and quest.
Notes expire after five seconds.

`WorldScript::OnBeforeMapsUpdate` calls `BotMgr::Update` first; that pass drains the chat arrivals queued since the last tick, confirms pending character creations and then updates the bots. After it the world script runs the pool reset and (slice build) passing buffs, the pool scheduler and character creation, the battleground service, the dashboard, and the slice-build run/feed/trace services.

The battleground objective layer casts Opening on banners with the shared node lock and uses the object handler for unlocked flags.
It checks the core's battleground eligibility and the banner's selectability before touching movement, and stops attacks only when the cast starts.
Arathi Basin passes a walk deferral during local fights and exposes its chase limits to enemy player selection.
The fight origin stays in place during pursuit and clears after five seconds without a living target or on the queue's
death step.
The optional Arathi Basin team plan reads match scores and base ownership and records its decisions in battleground events.
A refused cast puts the banner's GUID on a five-second retry delay in the bot's objective state.
With `TortoiseBots.Bg.HumanLike` on, the queue service times opening departures and spirit release for free bots in Arathi Basin
and Alterac Valley. The engine's automatic spirit release checks the same clock. The core handles the repop request and waves.
The objective layer checks collision and terrain before changing a route, and checks flag visibility and standing clearance for idle steps.
The world-thread queue service sends calls to the defender's team and keeps one cooldown per base, including calls sent at clock zero.

Pool creation confirms ownership for up to 30 seconds. If the check is still unanswered, the pool keeps the unfinished entry
for reconciliation. It marks a pool character ready after verifying its matching ready account row.

Pool reset checks the target's ownership by character ID and verifies registry removal after sending the delete.
Before requesting deletion, startup reset checks the current guild claim and skips bots it cannot prove unclaimed.
Prune previews check the registry schema without repairing it and read the current rows without reconciliation.

The resistance-gear tick retries unanswered scans and recovers records for bots already online. Login reads the bot's
own records when the table is available. See [resistance gear recovery](../play/resist-gear.md#surviving-a-crash-or-a-restart).

Bot scheduling and the per-tick budget are described in [Strategy Engine & Action Scheduling](strategy-engine.md).

The bot session refreshes the swim pose after teleports and while idle. The host uses the core's water state and sends a
swim update when the pose changes. Above deep water, the pose extends up to 1.2 yards when there is no ground in reach.
The host uses the supporting floor to check for shallow water in reach of the bot's feet.
Straight run swims set the flag after the door check. While the bot touches water, the flag stays set through a queued
point move or an active spline so the core can select swim speed at launch or restart.
The surface bit counts even when the floor bit is also set. Water Walking excludes the surface case only.

Player-led ground walks check for an unsupported drop of more than two yards before sending the checked spline.
Walk and stop checks use one local mesh query for height misses. The fallback accepts ground, road or steep ground
within half a yard horizontally and two yards vertically. Each missed sample makes one nearest-polygon read.
An approved short drop uses a straight spline, and its spline ID keeps the ground stop check from braking it in midair.
The landing needs a height reading within 1.5 yards or the mesh fallback. It must be within three yards of the
target's height.
When sight is blocked, the straight drop needs a connected mesh corridor throughout. This uses two nearest-polygon reads,
one mesh ray and one height read per interior sample plus at most 63 reads when advancing across polygons.
With clear sight, the start, landing and half-yard samples each make at most one fallback read.
An incomplete path can reach the landing if its end gap is under 1.5 yards.
The basic follower checks for a nearby mesh before it starts native follow or chase and can walk checked legs over the floor.
A complete normal follower route starting over a deep height miss can use a polygon up to 2.5 yards above a blind sample.
The complete-path check can accept a descent up to three yards when the sampled floor matches the mesh height and the mesh connects across the step.
The same check can use a stair tread up to two yards above the path sample when the floor and mesh agree.
A complete-path mesh check samples at half-yard intervals or less. If it proves more ground than the old floor check, its failure point and path index set the stop for the checked walk.
Trail joins with missing floor and mesh can use the line between consecutive walking steps or the first yard of a nearby join, with at most one unsupported sample in a row.
The ten-second rescue can return once to a saved position within eight yards after a harmless drop, checking shut doors, landing hazards and idle enemies. The bot saves its position when it is at most one yard above the player or a walking step within five yards horizontally, and discards it when the leader or instance changes.
Formation and spacing points more than one yard above the player require a recorded walking step within five yards horizontally and one yard vertically. The check uses the current trail for each choice and adjusted landing.
Recorded floor above an ordinary liquid surface can support walking. Deep and hazardous liquid still stop the walk.
A blocked swim leg can rejoin a wet point within 12 yards after a full line check, even just after joining the trail.
The recorded trail spline skips ground-stop sampling and records the last timestamp reached on arrival.
Clearing the trail, changing leader or map, teleporting, or starting the ten-second land retry resets that progress.
For checked player follow, the spline ID carries the approved connection indices into the periodic ground check.
The ground check can return the location and reason of the first failed sample for a refused follow walk.
The short walk uses the same checked start at launch and wakes follow when its spline ends.
Player-led ground stops look for the nearest floor at or up to one yard above the feet and use it as the anchor.
A lift under 0.05 yards sends no packet. The restore result is true only when the bot returns to its previous anchor.
The stop and anchor checks use the mesh only if the height read finds no floor within two yards above or below
the same point.
A mesh-only stop keeps the bot in place and preserves a known floor anchor within three yards.
In player-led five-player dungeons, recovery requires more than 1.5 yards of height loss and no floor within three yards below. Recorded steps support points within three yards horizontally and 1.5 yards vertically. Other player-led ground stops recheck their last supported spot within three yards before returning.
A spline stop reads height once per candidate and at most twice more at the spline start and twice after stopping.
After the upward search, a restore reads height at most twice at each of the feet and the old anchor,
with one mesh read per point.

The host tick passes the interval to the recorder, which resets its window at zero and publishes the two [turn cost log lines](../server/settings/logging.md#aiplayerbotturncostlog) after an enabled interval ends.
Travel search stage timings appear in the [slow path log](../server/settings/performance.md#naming-the-step-behind-a-stall).

The shut-door check runs at movement launch and on active run splines before the maps update. A walk round deferred by that check can retry after ordinary actions
have run, so an order they send takes priority. The run drains round endings through the same `gate-wait` event queue
as wait endings. Each round ending includes the spline ID, start time and position, and the replacement spline ID if
another movement took over.
The host uses the movement clock for the wait duration even when a run ending supplies its own event timestamp.
The detour timer renews when the follower makes progress along a safe route or reaches the leader.

The run caches loaded gates once per active instance on each refresh, including gates that are open.
Hazard rest checks their live state in dungeons and raids even when the follow wait and raid movement checks are off.
The escape hold checks for a real party leader in a five-player dungeon. Existing ground-effect geometry keeps its run-based default.
It records door refusals per candidate walk so the scan can check nearer exits when the normal search finds no clean one.
Checking an escape candidate can report a shut door without queuing a recovery walk.
The optional same-side rule uses the live mesh route even with firm escape off.
Stationary bots outside unchanged hazards can resume expired scans.
The gate watch matches movement refusals to confirmed clicks, checks the floor at separate stand and crossing points, and uses the ordinary object action for the nearest eligible bot.
The lead's ordinary reopening can run after 20 seconds of active waiting. A dead lead clears the hold and leaves queued run work eligible to go out.
With the optional player-led chase guard enabled, the damage hook records which party member an enemy last hit and when.
The idle tank walk runs after the engine turn and reads live party attackers even when the tank's core combat flag is clear.
The damage and hit outcome hooks report damaging abilities and landed weapon swings separately for the tank's opening lock.
Target validity uses the opening lock. Before combat exit, the engine checks nearby party members for live hostile attackers.

Each visit of a bot in the world pass opens with `BotManager::CheckNewPetSpawn` (before the engine's throttled step, so not only when the AI runs): the first time a bot's current pet guid is seen, the pet's position and line of sight against the owner decide whether it is moved beside the bot once (thresholds in `runtime/policy/pet/PetSpawnPolicy.h`). The check runs before the maps update, so a pet a summon or Call Pet cast created inside the previous map update is moved before its own update can act on the bad spawn.

The scan that classifies every bot also pushes the core's 4 s login pet resummon out while the bot is in combat or badly hurt (`runtime/policy/pet/PetResummonGuardPolicy.h`; host entry `tbhost::pet::DeferPetResummonInDanger`). The core fires that resummon from `Player::Update` without a combat check, and a pet load started in the tick a bot dies is an abort: `Player::setDeathState` clears the stable's current-pet row while the pet is still loading, and the death's `RemoveAllControlled` then UnSummons it into `Player::RemovePet`'s assert. The push lands before the maps update, so the timer is moved before the tick reads it; the pet comes back when the fight is over.

The module is inert when `TortoiseBots.Enable = 0`: no bot is created or logged in, `.tb login`/`.tb create` refuse, and `.bot` hands the word back to the core. Building a bot's brain needs the engine config; if `aiplayerbot.conf` is missing or `AiPlayerbot.Enabled = 0`, the brain cannot be built and the bot keeps its basic behaviour (a bot with a master follows and assists; a masterless bot stands).
Basic bots check all running ground walks in player-led dungeons and raids before the maps update, including native chase.
Braking can continue a checked path from an in-place lift. Returning to the previous anchor ends that path.
The basic assistant waits two seconds before retrying a refused follow or chase.
For enemies over six yards above or below, basic assistants require a walkable route and look for reachable attackers when the route fails.

## 6. Command entry points

| Entry | Path | Rules |
| :--- | :--- | :--- |
| `.tb …` | `forever/src/TbScripts.cpp` and `host/player/TbTbPlayerCmd.cpp` | See the permission rules below. |
| `.bot …` | `host/player/TbPlayerCmd.cpp` | Player words (help/version/features, who/roster/list, add, logout/remove, follow/stay/attack/flee, summon, revive, stats, maintenance, choice/service/totem/blessing/behavior, autogear, lfg). Inline on the world thread. |
| TBM addon messages | `host/TbAddonChannel.cpp` plus the `TbAddon*` verb services | Prefix `TBM`, bounded queue shared with supported `.bot` fallback commands, separate world `OnUpdate` drain and Send/Ack/Err answers. |
| Bot chat | `host/chat/TbChatIn.cpp` | `PlayerScript::OnChat` copies the line; the engine's `chat` strategy turns registered words into triggers/actions. |

Party buff orders check the duration for the caster before queuing eligible member GUIDs, then recheck each before casting. A bot that was sitting keeps the member for one more try and retries it at most once.
Both checks use the automatic buff target filter with the normalized spell name.
With no eligible targets, the bot replies to the requester and queues nothing.

`.tb` provides the server operator's test and administration commands. The console may use most command table rows.
`.tb create` needs the account-creation permission. `.tb pool prune` needs GM permission, and its `confirm` form also
needs the account-deletion permission. Players can use `.tb los` and the scope-checked subset in
`host/player/TbTbPlayerCmd.cpp`. Party leaders, masters and commanders can give tactical orders. Other orders and bot roles
require the owner or hirer, as does changing the master of an owned bot. `.bot` is the main player command.

Temporary party strategy edits affect the live engine. Saving other settings excludes those edits, and leaving the group ends them.

The chat fallback requires a TBM message from the same character during the current server run.
The observation is kept in memory even when the one-time addon hint is off.
Deleting a character clears its chat fallback record from memory.

The `.bot dungeon` order takes its landing and same-map outside portal from the meeting stone, safe location and exit data.
It reads the caller's destination during a teleport and rechecks party membership while late bots are pending.
With portal return enabled, both door picks use the copy the bot manager recorded on exit.
The bot manager reports followers outside portal reach, including bots away on errands, through the existing system chat.
Cross-map catch-up defers movement and engine cleanup during a taxi flight.
The money-change hook waives a companion's fare when its taxi advances a leg. The logout save keeps only the current leg if the companion is still in flight, including during an orderly shutdown.
The travel graph reserves autonomous taxi legs for free bots and checks again at boarding in case a cached route is reused.
The portal entry job stands a follower up before walking into a player-led five-player dungeon.
It gives the follower its movement back if a fight starts outside.
The post-wipe entry job preserves a returning bot's knockback motion if combat starts.
One check blocks automatic portal walks, dungeon catch-up summons and post-wipe entry in arenas, battlegrounds and test fights.
The bot manager still checks the party and starts the engine when the bot reaches its player there.

`.bot uninvite` and the matching addon verb use the same owner check as invite and delegate removal to the bot manager.

## 7. Host services

`forever/src/host` holds the server-side features the engine and the commands ask about. The main groups:

A party buff can check whether an active run in the bot's dungeon copy has ordered a pull.
Pool poison upkeep stocks one guarded dose outside combat and uses the item's on-use spell on the equipped weapon.
Mail, trade, bank and auction paths use the hire kit guard for items registered as temporary. Replaced gear can use
direct mail when the bags are full, so that path checks the temporary item registry before creating an attachment.
Hire restock uses the guarded equip path for bagged thrown weapons. It logs each lasting equip refusal once per hire and result code until the log cache clears above 4096 pairs.
A failed swap after a successful equip check logs once per hire in the same cache.
The offline seller uses the core's cancellation mail in the same transaction as listing removal.
The seller uses the write confirmation or a later read of the listing to settle the held listing and update counters.
The trade service reads the active window again after the core handles the trade and only serves the same open window.
The trade window runs during meals, and the automatic warlock stone service waits until the bot finishes eating or drinking.
The bot session uses the core's loot vote broadcast to confirm submission before the addon or chat reports the vote.
Turning bots off clears the trade window and warlock service state held by the module.
The refund pass records the remaining guild gold before clearing a repaid order.
The first configuration load locks, journals and removes saved rows of characters absent from the character table.
Unfinished cleanup retries once immediately and again on the next configuration load.
After removal commits, a retry only reports the recorded removals. Guild order stores wait until cleanup finishes.
If the audit table is missing, the warning names the required SQL file. If the table is incomplete, it names the table.
While startup cleanup is pending, configuration load records the available tables for the player creation hook.
The hook queues cleanup for the new number. After cleanup, the contract store loads saved kills before awarding credit.
Module bot creation clears its allocated number in the save transaction.
Deletion evicts cached gear modes and contract kills. Restorable characters keep their saved rows.
The sweep skips a database with a character number above 4,294,967,295 and excludes saved rows above that limit in its query.
Stores with 32-bit keys also skip those characters.
Auction, vendor, repair and trainer charges use the same guild order spending check.

Graph-planned rides pass the destination dock to the host so the bot can stay aboard at intermediate stops.
For followers at a stopped boat or zeppelin, the host can check whether a deck point is within boarding reach of the dock.
A follower outside boarding reach gets four attempts at an unmarked stop, reset when the followed player steps off.
The land walk starts standing at run speed and a blocked moment forgets its spline before charging a try.
The walk uses dry, supported paths; with a saved pier the landing ends within 2.5 yards vertically of the pier or the deck.
At a known pier, followers outside boarding reach first take a checked dry path of up to 60 yards toward the pier point.
Getting closer refreshes the attempts. A refused walk is tried again after three seconds for as long as the ship stays stopped.
Dock pathfinding starts only when the follower has no transport state and uses world coordinates.
At the sampled Booty Bay and Ratchet stops, a failed deck approach can board from the dry pier edge within 50 yards
horizontally and 3.5 yards vertically of the player, with line of sight to the player or the boat and both out of combat.
The `pier-board-check` log records the first refused boarding check on each due attempt at these piers.
At any boat or zeppelin stop, passengers can teleport to the followed player's dry position on the same map within 100 yards once static ground or the dry navmesh supports it.
New movement orders, stays, guards, passive mode and holds or placements clear the pending landing, as does stopping follow.
A changed master, an accepted `fly` order or a successful chat `taxi` activation also clears it.
The near-distance catch-up exception for a missed landing or a departing ship requires the current follow target to be the bound player.
After leaving, a bot within one yard of its dry goal resumes following. Complete dry-route checks run every second until five seconds or ship departure, then every three seconds while the landing remains pending.
At that deadline the host releases other follow targets to ordinary follow. Every successful catch-up clears the landing.
The engine build remembers a shared ship so a detached follower can catch up even with line of sight, once the player has dry footing and the host finds a checked dry floor.
For followers still aboard, the host checks the player's own dry position and uses it directly for catch-up.
Dungeon runs use the host's ride state to recognise a member waiting at a dock.
When the startup logger accepts warnings, the host submits pending route backup and skip notices and marks them as shown.
The route backup notice read and write both use the world database schema guards.

`TbHostSocial` clears an ordinary owned bot's master when that player leaves a surviving group and keeps the bot in it.
The host can restore the master when the owner rejoins the group in world, allowing the normal AI startup path to run.

| Group | Files (representative) | What they answer |
| :--- | :--- | :--- |
| Pool | `pool/TbPoolCreate`, `TbPoolRegistry`, `TbPoolReset`, `TbPoolScheduler`, `TbPoolDayRhythm` | Pool accounts/characters, the registry, reset, the login/logout scheduler, and the day rhythm: the world clock, the real-player snapshot, the busy fact, the walking departures and the stored logout points. |
| Commander/orders | `cmd/TbCmdBinding`, `TbCmdOrders`, `TbCmdFeeds`, `TbPlace`, `TbOrders` | Commander bindings, party orders, position feeds, placement, stored orders. Player scope separates ownership from the running-run gate and checks each target before queuing an order. |
| Guild | `TbHostGuild`, `TbHostGuildJoin`, `TbHostAltGuild`, `TbHostCharterSign`, `TbHostGuildMail`, `TbHostGuildOrders*`, `TbHostGuildOrder*` | Guild participation, the player-asked invite into a bot-run guild, the owner's invite and charter for an owned alt, the security-checked charter answer of every other bot (pool/free and hired), mail, order board, farm/craft/enchant/disenchant/fish services. |
| Auction house | `TbHostAuction`, `TbHostAhMarket*`, `TbHostAhBot` | Market reads and supply, with a shared tick budget for the offline seller and buyer. |
| Errands/professions | `TbHostCapitalErrands`, `TbHostDowntime`, `TbHostProfession`, `TbHostFishing`, `TbHostThievery` | Capital errands, the player-ordered downtime town errand (walk to a class trainer, vendor, repair NPC and back; the engine and Think stand down while the window walks the bot), profession travel/craft, fishing, pickpocketing. An attack order cancels fishing through the host before the first swing and restores the displaced gear. |
| Mail and trade gold | `TbHostMail`, `TbHostMailPure` | The `sendmail` and `trade <money>` whispers: a mailbox send through the core's mail handler, the item/money refusal rules (soulbound, conjured, guild-order stock, more than the purse), cash-on-delivery for an unclaimed pool bot's item, and the coins placed through the core's trade-gold handler. |
| Group Finder fill and bot crews | `TbHostLfgFill`, `TbHostGroupFinder`, `TbHostBotLfg`, `TbHostLfgRoles` | The Classic Group Finder listing board and the dungeon fill: a listing starts a fill timer, a search posts bot-led listings through `GroupFinderListings`, and an Apply or invite joins the player to one. `TbHostLfgRoles` remembers the role a player picked in the Group Finder window or with `CMSG_SET_ROLE` (the core drops a solo player's role) so the fill counts it, and answers a party role poll for bots through the core's set-role handler. `TbHostBotLfg` also forms server-owned crews of four free bots from `ai_bot_lfg_plan`, advertises them in LookingForGroup and takes a whisperer into the open role. Nothing writes `sLFGMgr`. |
| Open-world PvP | `TbHostWorldPvp` | Gives the seek role to a share of free bots and honours the core's PvP state. |
| Raids | `TbTactics`, `TbH3`, `TbH4`, `TbOnyxia`, `TbOnyxiaGround` | Raid tactics, group-fight commands, boss observation. |
| Raid orders | `TbHostRaidTactics` | The player's `raid status`, `raid tankface` and `raid douse` orders: one status read per bot, one step along the checked route away from the raid for the tank a boss holds, and one item cast on a rune object. The only raid-specific facts are the rows of `forever/data/raid/douse.csv` (item, game-object and instance-record ids), checked against the core's item and game-object stores at startup; the code names no boss, map or item. |
| Raid swing estimate | `TbRaidCombatHealing` | Reads a raid boss's weapon damage and applies the core's armor calculation. |
| Raid healing economy | `TbRaidCombatHealing` | Checks raid combat, tank role, attackers, and periodic damage to identify eligible routine heals. |
| Raid groups | `TbRaidLayout`, `BotMgr::Login`, `BotMgr::JoinParty` | Behind `TortoiseBots.Raid.Enable` (default 0) the host's party joins form raids up to 40: a sixth member converts the party with the core's public `Group::ConvertToRaid`. `.tb layout` applies the legacy `runtime/RaidLayoutPolicy.h` plan through the public `Group` subgroup and member-flag calls. No new core seam; see `forever/docs/RAID-GROUPS.md`. |
| Raid consumables | `TbRaidConsumables` | The compiled consumable table, the map and mode gate for one bot, and the held/due/uncovered answers `.tb state` prints; every row is checked against the item and spell mirrors at startup, a free cast is chosen from that checked index by the bot's role and category (a weapon row only for the main-hand weapon family the table names), and a weapon slot counts as kept only for one of the table's own temporary enchantments. The brain's due list (the same held/due answers, plus `GroupHasRealPlayer`: a group with a real player in it) drives the `raid consumable` trigger and action; mode 1 uses the bag item the host hands with its target (`BagUseFor`: a weapon row's equipped main hand, refused when the weapon does not fit), mode 2 casts the checked index row; both paths skip a row Forever's stacking would make add nothing (`host/TbConsumableStack.h`: a weaker elixir than the one already up, an elixir whose stat a raid buff covers, unless it carries another effect the stat group does not count such as the Mongoose's critical strike) and take the next row or category, while any aura of the core's one-flask group (the Natural flasks included) fills the flask slot and keeps a second flask from going over it. A use the core refuses is held on one named cooldown (`RefusedUseRetry`, 30 s) so it is not repeated every trigger. |
| Automations | `TbAutoTrain`, `TbAutoSkillSpells`, `TbClassQuestSpells`, `TbTalents`, `TbAutoProfs`, `TbAutoTools`, `TbAutoHunterPet`, `TbAutoFood`, `TbAutogear`, `TbMountShop` | Login/level syncs that keep bots trained, profession-skilled and specialized, geared, fed and mounted. |
| Quests | `TbQuestHelpers` | Checks core eligibility and storage for all rewards together before a direct payout. |
| Rolls/party state | `TbLootHelpers`, `TbRollVote`, `TbRollWon`, `TbPartyState` | Loot-method votes, won-roll reporting, party state queries. The loot vote helper submits a pass when the bag floor blocks taking the item and reports that to its caller. The host remembers accepted votes by loot GUID and slot while a roll remains open. |
| Alt-bots | `TbHostAltBots`, `TbHostAltLevelZone` | A player's own character playing on its own after it leaves the group, and the one-time move of a starting alt to a zone that fits its level. |
| Instance tidiness | `TbHostAbandoned`, `TbHostAbandonedPure` | The 15-second sweeps that bring pool and autonomous bots home from an instance no real player is in, and that disband orphaned bot-only parties (skipping bot-only parties explicitly formed with `.tb party`, per `ExplicitPartyPolicy.h`, until disbanded or a real player joins or leaves), plus the map-change pass that lets an owned bot follow its player out of an instance. |
| Ready check | `TbReadyCheck`, `TbReadyCheckPure` | The bot's answer to the core's party ready check (the session's `SMSG_READY_CHECK_STARTED`), TB's readiness checkers and thresholds, the readiness line whispered to the player, and `.bot action ready` / the addon's `action ready`, which run the same engine action. With `AiPlayerbot.ForceRebuffOnReadyCheck` on, an out-of-combat check is reported and held (`Defer`, a raised session start), the top-off window runs, and the `ready reply` action answers the held start by serial; a manual order and a bot in combat answer at once. The defer/cap rule is `ai/playerbot/ReadyRebuffPolicy.h`. |
| Summons | `TbHostSummon`, `TbHostSummonFlow`, `PlayerConvenience` | A bot's answer to a party invite (`SMSG_PARTY_INVITE`, through the core's `PartyInviteResponse` handler) and to a summon request (`SMSG_SUMMON_REQUEST`, through `Player::SummonIfPossible`), the summon-on-accept condition dials, the meeting-stone/innkeeper routes started by a meeting-stone click, and the summon service shared by `.bot summon` and the engine's catch-up calls. |
| Runs/plans | `run/TbPlanCommands`, `TbRunCommands`, `TbRunHooks`, `TbPlanUnits`, `TbRunTasks`, `TbRunPlan` | Dungeon plans and the run controller. `TbRunPlan` is the engine-facing read of a bot's run: its plan (`PlanOfMember`, the plan's must-interrupt list), the current step's fight anchor (`FightAnchorOfMember`, the runner chase's leash centre), the live packs around a chased runner (`RunnerPacksOfMember`, the run's own flee read, cached per runner) and the `interrupt` event a rotation kick appends to the run ring. The player-led dungeon runner guard uses `RunnerPacksOfMember` with `runOnly` set to `false`. `TbRunHooks` answers the engine's few questions about a running run (`BotCommands::IsInRunningDungeonRun`, `IsRunKillFirst`, the armed area triggers, the plan map, and `RunEscortNpc`: the NPC an escort event protects, whose attackers the tank's taunt value takes off it). |
| Dashboard/observability | `TbDashboard`, `dash/TbDashLink`, `dash/TbDashRuns`, `host/TbDashboardLauncher` | Dashboard state, UDP feed (including the plan row’s `x`, `y` and `z` for each reported run step), run summaries, and the one dashboard program the server starts and stops itself (its decisions are the core-free `host/TbDashboardAutostartPure.h`, the busy-port check is the core-free `host/TbDashboardProbe.h`, and `host/TbDashboardWorkerThread.h` joins the start worker on every exit path). |
| Lua API | `TbLuaBots` | Provider for the ForeverLua bot API; compiled only with the engine and `BUILD_FOREVER_LUA`. |

The run's hit log keeps a 60-second damage window for each attacker and recipient in watched instances. Only tracked water enemies add a damage history check to a fight read, with one attacker lookup and up to one lookup per party member per enemy read.

Guild orders and guild bank access wait for verified database reads before changing held value or rights. The world
update retries unreadable snapshots after 30 seconds. After a bank tab purchase, it checks for missing bot-rank
rights on all stored tabs at two, six and twenty seconds.

`TbOnyxiaGround` provides the saved stance to the save and dismissal hooks until the player orders a stance for that pet.

The run update expires guide combat tracking even when no run remains, and flushes a finished guide's record before removing it after its bot logs out.
`BotRunFollowUnstickId` identifies the active bot-only dungeon run outside combat and reports waits and recovery holds
without losing the run identity between phases.
`NoteRunnerGuard` queues casts, holds, and refusals for the active dungeon run's `runner` event, including slow refusals before flight.
For a bot-led dungeon stand pull with a fight-back point, a kill order and planned crowd control, the host reads the
rogue's Sap spell even with automatic crowd control off and respects the rogue's Sap setting.
For a standing or missing stand-pull target, the host checks the planned route and the tank's active path for damaging
liquid and shut doors. Both route guards treat the target's formation and its summons as part of the pull.
A body pull with a single approach point checks the generated ground route before the tank takes it.
The early away locate read requires idle default and current movement within 5 yards of home, without a waypoint path or a walking formation leader.
The spawn index counts creature pool members at load, and stand reads use the instance's selected slots.
`python3 forever/tools/plan_spawn_pools.py <core-path>` lists pool choices for shipped pulls at the pinned revision.
Its walk intersections use straight route segments and indicate where to check for extra packs in game.

The run door watch keeps the cached door models available during pauses with a player in the party, so run-owned movement can check a route against the live door state.
While paused, a new walk outside the run clears the action remembered by the run's live door check.
The watch reads combat targets only at a shut gate during combat in a bot-led run with the gate wait enabled.

For a boss door gather, `TbRunFacts` uses the door's collision model to read which side each party member is on.
Every boss-door retry requires a known inside position within 1.5 yd for the lead bot and 3.5 yd for everyone else, including when the party walks back.
For an altar retry after a wipe, the host reads the door from the open step immediately before the ritual in the same leg.
`BotRunDoorOpeningYd` gives how near the run opens a door. `BotRunDoorApproachClear` checks the current key door's opener and reads for idle packs along the shortened leader walk.
`BotRunOpenGateTarget` names the game object an active open order of a bot targets, so the shut-door check leaves that gate to the opener.
`TbRunPlan` reads the live boss from the spawn index so a bot can release its pet as soon as the boss engages.
`TbRunPlan` holds bound followers in the run's dungeon copy during exact-hop chains in bot-only parties out of combat.
On the approach step it also reads the upcoming boss's encounter record or dead spawn.
The dead-zone approach reads the active pull row's bound spawns, and the lead's next facts read takes its cancellation once.

`host/TbHostRaidTactics.cpp` is one-shot world-thread code with no engine key and no new registry entry: `raid status` reads each bot's own strategy graph and the boss-tactic map tables, `raid tankface` refuses a tank that is feared, charmed, confused, stunned, possessed or rooted (the step would replace the core's own control movement at equal top priority), then picks a landing point from the live group's centroid, checks the route to it and walks that checked route once (no second pathing at launch or after an interrupt), and `raid douse` casts the table item's on-use spell on the nearest rune the owning instance script does not record as doused, counting only that record's move to done. It reads no database: the douse rows are checked against the object manager's item and game-object stores at startup, and a row the core does not know is logged and dropped; the rune record ids are only read in the instance script that owns them. The pure half (`host/TbRaidTacticsPure.h`) holds the geometry, the path rule, the pick, the rune-record test, the refusal text and the answer caps, and is tested standalone.

A host service is engine-facing code. It may include legacy headers and read `Player`/`Unit` state on the world thread; it must not keep a `Player` pointer across ticks.

`host/TbHostAltLevelZone.cpp` runs once per alt start (from `TbHostAltBots.cpp`'s `TryStart`, and only when the exit picker asked for nothing, so an instance or battleground release stays first). A bot outside the zone band that fits its level is moved once to a graveyard spot of a zone that does; the rule is core-free (`host/TbAltLevelZonePure.h`), and the spots are the committed table `forever/data/zones/alt-level-spots.csv`, compiled into `host/data/TbAltLevelSpots.gen.h` and checked row by row at startup against the core's safe-loc, map and area stores and its loaded terrain data (the destination's tile is loaded first, so a cold grid answer never decides): a row is kept only when the core places its point in the zone the row names, and its level is the world's own zone level, the lookup the start check reads, never the level compiled into the table. It adds no engine registry key: the switch is `TortoiseBots.AltBots.LevelZone` in `tortoisebots.conf`, and the engine facts it needs (the validated zone level, `AiPlayerbot.AvoidHostileTowns` and the guarded hostile-town test) come through `host/TbEngineBrain.h`, so the file includes no legacy header and no database query.

`pool::dayrhythm` (`forever/src/host/pool/TbPoolDayRhythm.{h,cpp}`) is core-facing code that compiles in both slice builds and includes no engine header. The scheduler calls `BeginPass()` once a pass (a snapshot of every real player's map, instance and position), `Busy(bot)` from its sync, and `ArrivalAllowed(guid)` before a login; `BeginDeparture` / `TickDeparture` / `EndDeparture` drive a walk with `MotionMaster::MovePoint` and read the core's `RestMgr`, `Map::GetHeight` and `IsWithinLOS`. The inn index is one pass over `sObjectMgr->GetAllCreatureData()` on a continent map, built once. Nothing here queries a database or runs off the world thread. The one `TbBotMgr.cpp` change is the pause gate: `pauseEngineForErrand` is also true while `dayrhythm::HasActiveDeparture(me)`, so a walking bot's brain does not fight the walk.

The `.bot dungeon` catch-up summary reports the shared summon service's starts and the trip's reasons for skipping bots.
It gives the battleground reason for bots already in-world and settled there, even when the caller lacks summon authority.

### The Lua bot API provider

`host/TbLuaBots.cpp` is the module side of the ForeverLua bot API. It is compiled only when the engine and `BUILD_FOREVER_LUA` are both present, registers one provider for the server's lifetime, and answers nothing while `TortoiseBots.Enable = 0`; a shutdown holds it unavailable even if a later config load turns the module back on.

It gives scripts two things:

- A per-tick snapshot of the bots in the world (owner, group, role, spec, master, commander, last order, run) and the run ring's step/stop events. A plan `lua` row's named hook is handed over through the engine's separate 2.1 `takeRunHooks` callback when the engine carries run hooks; the provider registers with the versioned entry point and keeps the legacy unversioned path (with one log line) for an older engine.
- Orders. Every verb reaches the same module entry point the `.tb` command uses, so a script gets the console's checks, refusals and behaviour rather than a copy. A script has the server console's authority, not a player's: the checks that ask who is calling pass, and every check about the world still applies.

Run events and run hooks wait in bounded streams of 4096 rows each. If the engine does not take them in time, the oldest rows are dropped and the next event take starts with one `RUN_LOST` event that carries how many were dropped; a shutdown still hands over what it holds with one last take after the provider turned unavailable, and a disabled module keeps nothing. The run's `lua` row raises its hook only when the provider registered successfully, the engine built with run hooks has pumped it recently, and the module is enabled; a Lua error in a hook handler is reported back through `noteRunHookError` so the row ends with a clear note without stopping the run.

Order rules a script can see:

| Rule | What happens |
| :--- | :--- |
| Ticket lifetime | A queued order answers a sequence number and ends once with `ok` or `fail:<code>`. A synchronous verb (crowd control, place, the run verbs) answers at once, unless the run stop came in a fight: that ticket ends on the next pass, once the run has really stopped (the run stops at once; only the party release waits for the fight). |
| Run stop in a fight | The verdict is accepted and the ticket ends `ok` only when the run has ended (or its record is gone), which a stop makes happen at once; the party release (the bots' `stay`) waits for the fight, at most 90 s. |
| Place | The player's own refusal code travels back in the verdict. The `cursor` anchor is refused with `cursor-needs-ping`, because it completes on the commander's minimap ping and a script cannot send one; the replies still go to the commander's chat. |
| Follow / assist member | The named character must be in the world, another member of the bot's own party, and not the bot itself. A follow of a named member also needs the `follow target` action at hand-off, the same as `.tb order`. |
| Outcome store | The newest word of at most 4096 orders is kept. Past that, the oldest order ends `fail:evicted` immediately instead of timing out as `lost`. |

Player orders, including the first `place` and `fallback`, lift a healer's entrance wait before dispatch.
Automatic placement repeats and run leader orders preserve the wait.

The provider reads no database and keeps no `Player` pointer across ticks; `snapshot`, `submit`, `outcomes`, `takeRunEvents`, `takeRunHooks` and `noteRunHookError` run on the world thread.

## 8. Data helpers

The run's patrol timeout reads waking range and boss flags from the core and checks route items against cached loot tables.

`host/TbGridHelpers.h` counts each creature once if it threatens a melee approach, shares a linked formation or can answer the core's family assistance call. The assistance radius excludes both creatures' combat reaches.

The module reads item and spell data through ForeverCore's own `ItemTemplate` and `SpellInfo`. Three headers keep
the classic values and rank links the core does not expose directly:

- `host/TbItemTemplateHelpers.h` — item facts the core keeps behind accessors or in another table (damage rows, required level, stack size, effect category/spell id, resistances).
- `host/TbSpellHelpers.h` — classic spell values from the core's `classic_spell_value`/`classic_spell_cost` rows (effect base points, dice, mana), the school index of a school mask, the Classic name for a core-renamed spell, and the immunity/power questions.
- `host/TbSpellChains.h` — the rank chains (the core's own chain, the SkillLineAbility links, the trainer prerequisite links and the module's own links in `host/TbSpellChainLinks.h`, which win over the others; refresh the spell snapshot the guard test reads with `forever/tools/spell_chain_extract.py`), so no rank question is answered by name or level.

Features that do not work yet are listed in `forever/docs/UNPORTED.md`, counted through `host/TbUnported.h`, logged once (`TortoiseBots: not ported yet: <name>`) and printed by `.tb unported`. A helper returns "the action did not happen", never an invented value.

## 9. Ownership model

The loot bag reader records when a member is connected and outside the world. Offline and loading members supply
no inventory facts.

The run task adapter's `BeginRitual` accepts only the current plan's altar and
owned named roster. It shares `Update`, `Cancel`, `StateOf` and `Busy` with the
object tasks. Its aggregate reply confirms the following hold's `InstanceScript::GetData`
event start, not packet delivery. Ritual facts read this reply and the same event
id. Core interaction remains the typed `GameObjUse` session handler; the module
never writes encounter state. `TbRunRitualPure.h` holds bounded transition rules.

The player-tank guide reads encounter and object progress from the player's instance. It uses the player's distance to
the plan step's point to distinguish an object beyond the 60-yard search range from one the player needs to wait for.
Its bot task is an ordinary open, and the task releases its own walk back to the player.
The task records the opener's order sequence when issued.
Before use, the task checks the current party for combat in the same instance and for a dead tank or party bot.
Run control accepts the player tank and retains the usual access for the server console and scripts.
The raid guide resolves the raid roster once per tick and passes that roster to the encounter and object reader.
The same roster read tracks how long enemies have attacked healers and members below half health.

The guide's combat check lets a bot behind a shut Scholomance gate attack visible guardians before the tank hits them.

| Responsibility | Owner |
| :--- | :--- |
| Network session lifetime | Core `World` |
| Bot session lifetime | Module `BotMgr` |
| Character load/save, map, spells, combat | Core |
| Bot AI, strategy graph, decisions | Module (engine brain, slice build) |
| Bot commands and chat | Module |
| Pool registry rows | Module (`forever/sql` tables) |
| Durable module tables | Module migrations in `forever/sql/{world,characters,hotfixes}` |
| Module settings | `forever/conf/tortoisebots.conf.dist` |
| Engine settings | `forever/conf/aiplayerbot.conf.dist` (generated from the code's reads) |

### Engine config path

Set `AiPlayerbot.ConfigFile` in `worldserver.conf` to read the engine settings from a custom path.
When it is empty, the module looks for `aiplayerbot.conf` beside `worldserver.conf`.

## 10. Checks

Before claiming a module/core pair works:

- `python3 forever/tools/slice_registry_check.py --quiet` checks the generated keys and creators.
- `python3 forever/tools/gen_aiplayerbot_conf.py --check` — the shipped engine config is current.
- `python3 tools/verify_okf.py` — the docs graph and links resolve.
- Configure and compile with `BUILD_TORTOISEBOTS=1` and `TORTOISEBOTS_SLICE1` both `ON` and `OFF`.
- Configure and compile the core with `BUILD_TORTOISEBOTS=0` to check the optional module boundary.

[`UNPORTED.md`](../../forever/docs/UNPORTED.md) and the notes in `forever/docs/` record why a feature is out and what porting it needs.

Placement order lifetime: a successful `guard` cancels queued automatic walk-backs and replaces the hold; a failed guard keeps it. `resume` waits for its own follow result even when another order is queued. A failed follow keeps the placement and tells the connected commander. Automatic walk-backs and row-release follows do not supersede a pending minimap ping; explicit commands still do.

For a long rest walk, the host checks that the path reaches the point and that each route scan has enough coverage.
The run uses the lead bot's movement and stay position to confirm a stop before resting.

### Body-pull routes

The host checks a tank's route to a loose enemy while its taunt recovers. It checks doors, sleeping packs and the
distance from each path segment to crowd-controlled enemies.

The host reads the navmesh, enemy waking ranges and sight lines. The run policy owns the choice and return.
The host launches the checked points through the core's movement spline API. A refused return pauses the run
and releases the party's attack hold.
During an emergency return, the host stops the tank's pending pull shot before launching the return spline.
For the last enemy out of sight on a fight-back pull, the same route read checks the path and the enemy's
surroundings before the tank can leave. A shut door, another nearby pack or a missing path leaves the pull paused.

For a boss row with a closing door, the host reads that door during the gathering move and the boss step. The run uses
the door state, existing aggro range read, and current party positions to decide when it can send the pull.
For key doors outside the leg's rules, the host reads the door that refused the leader's walk and uses the gate walk and click for nearby members.

The host returns the path type for an accepted member walk so the run can detect an incomplete return path.
The walk floor check reads existing follow splines on the bot update and final path vertices before an ordinary follow or stay walk launches.
With `TortoiseBots.Run.StepOffOnMesh` enabled, a plain stand pull can check up to six visible candidates per unit per read.
In running bot-led five-player dungeons, the host checks the lead's position every update and keeps two minutes of on-foot
points for stalled followers. A paused run, a missing lead or movement outside the trail rules breaks links between points.
The recorder usually spaces samples 1.5 yards apart and keeps the lead's exact stop in parties of bots alone.
For parties of bots alone, the map also links wading and surface swimming in harmless water up to ten yards deep.
Deep water, dives more than two yards below the surface and harmful liquids break the foot trail.
The same recorder keeps a separate swim trail through the first dry step, with wet samples available for 30 seconds.
In a party of bots alone, consecutive points can link across a missing update or a short fall.
The gap can be at most 1.5 seconds and four yards in 3D, with at most one yard of rise.
The clock for the next link starts at the last reading of a seated or standing stop.
After one second, the stop can be used as an end. If the previous step dropped more than one yard onto dry ground,
the stop needs a floor reading.
Teleports, jumps, charges, knockbacks and other travel off foot break links. Mounting clears the bots-only trail.
Parties with a player use the one-second limit and four-yard join.
The follower in a bots-only party can join within six yards in 3D and 2.5 yards in height.
If that join is missing and the stalled bot has no floor underfoot, it can join within three horizontal yards and 2.5 to
14 yards down. The first step checks static and object collision, then the route uses the usual rules for where it can end.
The whole route gets a shut-door check.
The route checks liquid against the recorded walking height before dispatch.
Door movement keeps its existing trail and sampling rules.

### Instance-data holds and combat

The run treats combat links from the Deathwalker's Spirit as ambient and leaves the spirit out of its target lists.
The run avoids bystanders with permanent creature flags and the listed scripted prisoner while idle or at his health floor.
While the run is running, the same target, spell and pet checks also leave calm enemies that repeatedly reset in water alone. The host stops attacks and clears queued targets while the core keeps the combat flags. A pause lifts these checks and the bot AI's water-specific combat reset gate.
The host checks the same attack paths for other water enemies the run has left and preserves the lead bot's active pull.
The bot session records resolved melee and ranged attacks against the accepted pull target for the no-answer timer.
The host checks whether the fish is a planned spawn on its second return to full health, including near the water's edge.
Dungeon combat references can survive a walk away, so the 75-second fallback gives the script time to evade first.

The unit damage hook forwards the party leader's opening hit.
The spell damage and melee hit hooks end priority on a damaging ability or a landed swing, including a fully absorbed swing.
It passes over damage from a spell with a damage shield or proc damage aura.

An instance-data hold with listed creature entries reads those units inside the existing bounded event area as well as the instance completion value. The combat guard needs the awake units even when combat starts before the hold's first non-combat tick. That read enables the event guard; the instance value remains the completion authority. Dormant, immune, evading and held-CC units remain excluded from attack orders. A hold without listed entries and object-completed holds retain their existing read behavior.

The run's ordinary move/come order parks its leader using stay. Tank assist inherits the movement action's stay usefulness gate, while melee has its own usefulness rule. Stay blocks replacement via tank assist and closing movement, but does not itself invalidate a valid current target. The hold's existing bounded attack order ends stay for an awake event unit; it does not globally remove player stay or change target validity.

For a short swim to a plan move point, the host checks the water, sight line and doors at dispatch and before the queued move starts.
The host checks the lead bot's breath hold again before any off-floor rescue teleport.
The breath trigger, surfacing action and tracked shore check share the host's breath watch gate.

For a partial revive in a bot-led dungeon, the host checks the actual navmesh path for shut doors, live packs and liquid before sending either walk.

The host `attack`/`assist` order cancels queued movement and ends stay before dispatching its mark-based attack. Run-owned attacks on registered run leaders also remove restored follow from the non-combat and reaction engines (other members retain follow): a brief out-of-combat gap between event waves must not re-park the tank before it reaches the next awake unit. Autonomous attacks retain their existing movement rules. The compiled host-seam regression is `forever/tools/test_run_attack_release.py`; it covers repeated Keeper deaths and out-of-reach replacements, including the next leader-parking tick.

For a plain pull due for its second attempt, the host checks the path once for sight, nearby living packs, deep water and shut doors.
