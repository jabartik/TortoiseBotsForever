# #387 R3: the world-thread windows over 1 s on map entry

Round R3 of TortoiseBotsForever issue #387. Live 2026-12-02 on forever-test4: 365 `tb perf` windows,
two over 1 s (1978 ms, 2124 ms), both when the player and 4-5 bots were teleported into the Deeprun
Tram; the module's sessions+engines worst equalled the world worst in both, so the whole tick was the
module pass. A bot acknowledges a far teleport inside that pass (`BotSession::Tick` →
`AcknowledgeTeleports`), and the first arrival on a map makes the core create the map, its grids and
its vmaps/mmaps tiles. Until this round that whole piece was marked only `session/session/tick`, so
BOTSLOW could not name it.

The table below lists every call reachable on the world thread from the five paths the brief names.
"Cost class" uses the brief's words. "Bounded by" says what keeps it small. Core citations use the
pinned ForeverCore commit 909a69a07d (`forever/PINNED_CORE`). All module line numbers are this branch.

## A. The audit

### A.1 (a) A bot's far-teleport ack and its hook

| # | Path | Call site | Cost class | Bounded by | Evidence |
|:--|:-----|:----------|:-----------|:-----------|:---------|
| 1 | `BotSession::Tick` → `AcknowledgeTeleports` | `forever/src/TbBotSession.cpp:724` | plain | one bot per world tick | ticked from `BotMgr::Update`'s `updateOne` |
| 2 | gate for the live A/B (`FarTeleportAcksPerPass`) | `TbBotSession.cpp:644` | plain | one branch; no work at 0 | `MayAckFarTeleport` returns before the queue |
| 3 | `WorldSession::HandleMoveWorldportAck()` | `TbBotSession.cpp:664`; core `Handlers/MovementHandler.cpp:189` | map creation + grid/vmap/mmap file IO + packet build | once per far teleport; first arrival per map/instance | core `FindMap`/`CreateMap` at MovementHandler.cpp:215-217 |
| 4 | `CreateMap` / `FindMap` (maps lock) | core `MovementHandler.cpp:215-217`, `MapManager.cpp:232/365` | map object creation; instance-lock and group lookups | one map lookup; lock held for the call | live 12-02: the two >1 s windows are here |
| 5 | `CannotEnter` (instance rules) | core `MovementHandler.cpp:231` | instance/group scan | members of the destination instance | `InstanceMap::CannotEnter` |
| 6 | `SendInitialPacketsBeforeAddToMap` | core `MovementHandler.cpp:260` | packet build for N | player's own data | core packet writers |
| 7 | `Map::AddPlayerToMap` → `EnsureGridLoadedForActiveObject` | core `Map.cpp:394`, grid line 404 | file IO (terrain, vmaps, mmaps tiles) | the one destination grid | the core's own loading path |
| 8 | `Map::AddPlayerToMap` → `UpdateObjectVisibility` | core `Map.cpp:420` | packet build for N | objects in visibility range | visible-object update |
| 9 | `Map::AddPlayerToMap` → `ScriptMgr::OnPlayerEnterMap` → module `OnMapChanged` | core `Map.cpp:429`, `ScriptMgr.cpp:1643` | see A.2 | three module scripts | rows 10-12 |
| 10 | `SendInitialPacketsAfterAddToMap` | core `MovementHandler.cpp:307` | packet build for N | player's own data | core packet writers |
| 11 | zone/PvP/pet/delayed operations | core `MovementHandler.cpp:379-394` | plain | fixed work | `UpdateZone`, `Resummon...`, `ProcessDelayedOperations` |
| 12 | `_teleportAckHook` → `engine::HandleTeleportAck` | `TbBotMgr.cpp:470-476`, `TbEngineBrain.cpp:786-799` | plain | one brain | `brain->ai->HandleTeleportAck()` |
| 13 | `PlayerbotAI::HandleTeleportAck` | `ai/playerbot/PlayerbotAI.cpp:2580-2655` | plain | one bot | `StopMoving`, generation, near-branch skipped on a far ack |
| 14 | `PlayerbotAI::Reset(false)` | `PlayerbotAI.cpp:2658-2767` | plain (values, engine `Init`) | one bot | no DB call, no world scan |
| 15 | engine's own far ack branch (already acked; `IsBeingTeleportedFar()` false) | `PlayerbotAI.cpp:2647-2652` | plain | never taken twice | the session acks first |

### A.2 (b) The three `OnMapChanged` scripts

| # | Script | Call site | Cost class | Bounded by | Evidence |
|:--|:-------|:----------|:-----------|:-----------|:---------|
| 16 | abandoned instance | `host/TbHostAbandoned.cpp:283` → `OnPlayerMapChanged` `:294` | party scan | bots of one master | loops `BotsOfMaster`; returns for bots and non-instance maps |
| 17 | hire world buffs | `host/hire/TbHireWorldBuffs.cpp:469-480` | plain | a fixed spell list | `RaidStripSpells` count, `RemoveAurasDueToSpell` |
| 18 | `.bot goto` admission | `host/player/TbPlayerCmd.cpp:2239-2244` → `RecordGotoAdmission` `:1386` | plain | one player | records the admitted map under a lock |

### A.3 (c) First Think / EnsureEntrance / engine turn on the new map

| # | Path | Call site | Cost class | Bounded by | Evidence |
|:--|:-----|:----------|:-----------|:-----------|:---------|
| 19 | landing bookkeeping / `UpdateEntry` | `TbBotMgr.cpp:2282-2305`, `:1519` | plain | one bot, a 500 ms step | `sMapMgr->FindInstanceIdForPlayer` (MapManager.cpp:365; no DB) |
| 20 | `Think` → `TrackLife`/`EnsureEntrance`/`DeadBackstop`/`Think` | `TbBotMgr.cpp:2300-2306`, `:1871-1938`, `:2670` | plain | `ThinkIntervalMs` = 500 ms per bot | `sObjectMgr` lookups are in-memory stores |
| 21 | engine turn | `TbBotMgr.cpp:2363` → `engine::Tick` (`TbEngineBrain.cpp:649`) | plain, existing budget | tick budget | engine's own tick and strategy graph |
| 22 | engine (re)build on landing | `TbEngineBrain.cpp:526-604` | plain but can be tens of ms | one per brain | existing `brain of X built in N ms` log |
| 23 | post-engine host services | `TbBotMgr.cpp:2370-2430` | plain per-service work | not budgeted for a commanded/teleporting bot | the services that run every tick, not specifically map entry |

### A.4 (d) `.tb enter` / `.tb tele` / the run's party teleport

| # | Path | Call site | Cost class | Bounded by | Evidence |
|:--|:-----|:----------|:-----------|:-----------|:---------|
| 24 | `.tb enter` default trigger search | `host/TbH4.cpp:478-490` | whole-store scan (in memory) | once per command, not per tick | iterates `sAreaTriggerStore` until the bot's trigger |
| 25 | `.tb enter map <id>` trigger lookup | `TbH4.cpp:456-470` | plain | hash lookup | `sObjectMgr->GetMapEntranceTrigger` |
| 26 | `StartEntry` checks | `TbBotMgr.cpp:1404-1449` | plain + fleet scan | once per ordered bot | `CheckEntry` → `Map::PlayerCannotEnter`; `FreeBotsOnMap` loops the bot table for a free bot |
| 27 | `UpdateEntry` while the entry runs | `TbBotMgr.cpp:1613-1630` | plain | every 500 ms per entering bot | `sMapMgr->FindInstanceIdForPlayer` |
| 28 | the walk / direct trigger teleport | `TbBotMgr.cpp:1660-1800` | plain | the bot's own movement | `Player::TeleportTo` sets the state; the map load is at the ack (row 3) |
| 29 | `.tb tele` → `TeleportBotNextTo` | `TbH4.cpp:867-940`, called at `:987`, `TbHostDowntime.cpp:620/760`, `TbHostSummon*.cpp` | plain + instance/group checks | once per command | `CheckEntry`; `Player::TeleportTo` only starts the transfer |
| 30 | run's stranded-lead rescue | `host/run/TbRunOrders.cpp:738-775` | plain | one near teleport | `NearTeleportTo` on the same map: no map load |
| 31 | run party movement into a dungeon | `host/run/*` | plain | orders/AI movement | no host party teleport: the run walks/follows or the commander uses `.tb enter` |

### A.5 (e) A bot login (cold start)

| # | Path | Call site | Cost class | Bounded by | Evidence |
|:--|:-----|:----------|:-----------|:-----------|:---------|
| 32 | `BotSession::BeginLogin` | `TbBotSession.cpp:61-78` | async DB | one holder per login | `CharacterDatabase.DelayQueryHolder`; callback in the session tick |
| 33 | login callback → `HandlePlayerLogin` | `TbBotSession.cpp:77-78`; core `WorldSession.cpp` | async results consumed (memory) + map load + packet build | one login | the holder's results are already loaded |
| 34 | player placed on its start map | core `Map::AddPlayerToMap` | map/grid/vmap file IO + visibility packets | one grid | rows 7-9 |
| 35 | module `PlayerScript::OnLogin` block | `TbScripts.cpp:800-880` | plain, many in-memory syncs | one login | start level, ammo, professions, talents, bags, mounts, cosmetics |
| 36 | `poolspawn::Resolve` → `StoredSpawn` | `TbPoolSpawn.cpp:104-108`, via `ApplyStartLevel`/`SeedSpawnKit` | sync DB (one SELECT) | first login of a fresh spawn, once per server run | `TbCharStore::Query` |
| 37 | `SeedSpawnKit` → `Player::SaveToDB` | `TbPoolSpawn.cpp:250` | queued DB transactions | once per fresh spawn | Begin/CommitTransaction, not Direct |
| 38 | scatter / start packet burst | `TbPoolSpawn.cpp:251+`, core login packets | packet build for N | one login | `ScatterFreshBot` may start a teleport |
| 39 | 4 logins in one 8 s window | live report 2026-11-27 | rows 32-38 × 4, sequential | one module pass | the original cold-start window |

Rows 35-38 run only for a bot login; rows 7-10 run for a real player too, so the cold-start window is
not a module-only path unless the four logins were bots. The instrumentation added this round separates
a bot's map load from module work, which the next live run needs.

## B. What part A proves

1. **The >1 s windows are the core's map load.** The whole tick was inside the module pass, and the only
   module-pass work that creates a map, loads its grids/vmaps/mmaps and builds the arrival packets is
   `HandleMoveWorldportAck` (rows 3-11). The module's own landing work (rows 12-23, 16-18) is plain,
   per-bot work with no DB and no world scan. `created=1` on the new `step=worldport` line will confirm
   it live: it says `sMapMgr->FindMap(map, instance)` was null before the ack.
2. **No synchronous DB call is reachable from paths (a)-(c) per tick or per teleport.** The audited
   files contain no `DirectExecute`, `DirectCommitTransaction` or synchronous `Query`; the engine turn
   and the three `OnMapChanged` scripts are plain. The one sync SELECT on the login path (row 36) is
   per fresh bot, once per server run, and the login path is (e), not (a)-(c).
3. **No whole-world or whole-map scan is reachable from (a)-(c) per bot per teleport.** The largest is
   `FreeBotsOnMap` (row 26), O(bots), once per free-bot entry command, not per bot tick, and
   `OnMapChanged`'s `BotsOfMaster`, O(bots of one master).
4. Therefore the bounded fix is attribution plus a stagger lever, not a module code path to move off
   the world thread; a module "fix" for the core's map load would be invented.

## C. Instrumentation added (decisions)

- `AcknowledgeTeleports` times `HandleMoveWorldportAck()` and `_teleportAckHook()` separately with
  `steady_clock` only when `AiPlayerbot.PerfSlowStepMs > 0`, marks them `ScopedStep("worldport")` and
  `ScopedStep("teleport-hook")`, marks the near ack `ScopedStep("teleport-near")`, and writes one
  `BOTSLOW bot=<name> step=worldport|teleport-hook map=<map> instance=<id> created=<0|1> ms=<n>` when a
  half is over the threshold, sharing the bot's 10 s rate limit.
- `created` is `!sMapMgr->FindMap(destMapId, destInstanceId)` read from `player->GetTeleportDest()`
  before the ack; a destination without an explicit instance reads instance 0.
- `OnMapChanged` bodies publish `entry/map-changed` with the script name; `PlayerbotAI::Reset` publishes
  `reset`; a brain build publishes `brain-build`.
- `WindowCounters` counts `ScopedStep("pathfind")` and `ScopedStep("travel")` entries per pass, keeps
  the window maxima, records the slowest completed pass with the mark it ended in, and BOTPERF and
  `.tb perf` print `paths=`, `travel=` and `worst=<phase>/<step>/<detail>:<ms>`.
- `AiPlayerbot.FarTeleportAcksPerPass` (0 = unlimited, 1..20) is a pure `AckLimiter`: a bot waits when
  `limit` acks that became due before it are still waiting; it acks in a later pass, in due order. The
  fixed queue fails open when full and lets a logging-out bot's place go; an entry not asked about for a
  whole pass is dropped, so a session that left cannot hold the queue. The key is read when the engine
  config loads; `0` costs one branch.

## D. Tests

`forever/tools/test_perf_guard_pure.cpp` and `test_bot_perf.cpp` pass; `test_perf_guard_wiring.py` passes
(11 tests). The red-first check was the three mutations the round asks for, run against the pure test:

| Mutation | Red |
|:---------|:----|
| `WindowCounters::BeginPass` does not reset the pass counts | `Assertion failed: counters.paths == 0` |
| `AckLimiter::MayAck` returns true whatever the key says | `Assertion failed: pass1.size() == 2 && pass1[0] == 1 && pass1[1] == 2` |
| `created` is always 0 | `Assertion failed: worldport.find(" map=369 instance=0 created=1 ms=1980")` |

## E. Not done / for the live session

No server run was possible in this worktree (no live database, no slot-5 session). The branch is built
and gated for the lead's live run: baseline map load, party acks at 0 and at 1, cold login, 30 min of
pathing, and every >1 s window named by `created=`/`ms=` are the checks listed on the PR.
