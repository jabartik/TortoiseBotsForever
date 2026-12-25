# Run knobs and the player-led run (TortoiseBotsForever issue #139)

## Owner decision (2026-11-22, taking the ticket)

**The player-led mode is built as an OPT-IN mode. The default stays decision D1: a bot tank leads the run.**
A run is player-led only when the starter asks for it with the word `lead=player` on `.tb run start`. Without the word nothing changes.

Branch `feat/run-knobs-139` on `tbf/dev`, **zero ForeverCore changes**. Everything below is module code and data: the knob table
(`forever/data/run-knobs-139.tsv`), the generated config template, and the player-led start (`forever/src/host/run/TbRunPlayerLed*.{h,cpp}`).

## Part 1: the knobs

TB reads **109** `AiPlayerbot.DungeonRun*` / `AiPlayerbot.BossStand*` keys (`ai/playerbot/PlayerbotAIConfig.cpp`, `LoadDungeonRunKeys` and
its neighbours); the config reaches TBF unchanged (the same `PlayerbotAIConfig.cpp` is in the slice list). "Read" means a source of the
TBF build reads the config member: `forever/src/**`, the files of `forever/SLICE-W4.txt`, `runtime/CombatMonitorService.cpp`
(`forever/tools/test_run_knobs.py` computes this, it is not a hand count).

| status | keys | meaning |
|---|---|---|
| read | 59 | the run glue (`ReadConfig` in `TbRunFacts.cpp`, `TickRun` in `TbRun.cpp`, the item-need glue in `TbRunGiveItems.cpp`, the pull hold in `TbOrders.cpp`) and the bot-side files that are compiled (threat, taunt, charm yield, aura targets, ...); where only the bot side reads a key the run-glue half is not ported, and the table says so |
| ported-now | 3 | `DungeonRunPlayerLed`, `DungeonRunPlayerLedPullYd`, `DungeonRunPlayerLedAwayMinutes`: read by Part 2 |
| ported-other | 1 | `DungeonRunLootFfa`: the detour is never needed on ForeverCore, a run starts and goes on only on group loot or need-before-greed (`StartRun` refuses `loot-method`, `TickRun` pauses on it every tick) |
| hard-coded | 7 | raid keys (the run refuses a raid group, `StartRun` `group-raid`), `RezHold` = 1, `DryWalk` = 0, `FactJudgeCharmedLead` = 1 |
| not read | 39 | no TBF source reads them; the template line has no effect and says so |

The per-key table is `forever/data/run-knobs-139.tsv` (key, TB default, status, where, note). It is the source of the PR table and of the
notes in `forever/conf/aiplayerbot.conf.dist` (`gen_aiplayerbot_conf.py` writes `TBF: not read ...` / `TBF: hard-coded to <v> ...` under each
key, as AGENTS.md asks: a key that is read but unused says so in the template). `forever/tools/test_run_knobs.py` keeps all of it honest:
every key has one row, a `read` row names a real line of a built file that names the config member, and a `not-read` / `hard-coded` /
`ported-other` row fails the test when a built file starts to read it (a port that forgets the table). Run it with
`python3 forever/tools/test_run_knobs.py`.

### Why the "matters for a 5-man run" keys are not ported (the evidence)

The owner's list: tank post, pull gate, seek, stand, loot rules, boss spread, carrier.

* **Tank post, seek, boss spread, carrier, pull gate, heal reserve, avoid cast, burn mana, ranged only, use object (51 keys)** are *row-driven boss tactics*:
  the action layer is `ai/playerbot/strategy/actions/BossTacticsActions.cpp` and `.../triggers/BossTacticsTriggers.cpp`, neither is in
  `forever/SLICE-W4.txt`, and they act only on `ai_boss_tactic` rows of their kind. The rows TB ships (`data/sql/world/*.sql`, kind per map): `tank_post` Onyxia
  249; `seek_aura` / `seek_pull` / `spread` / `pull_gate` / `heal_reserve` / `avoid_cast` Zul'Gurub 309; `burn_mana` / `use_object` / `swap_on_aura` AQ20 509;
  `add_crew` Onyxia 249. **No 5-man map carries a row of any key-gated kind**: the 5-man maps (Deadmines 36, WC 43, Uldaman 70, Zul'Farrak 209, Scholomance 289,
  Stratholme 329, ...) carry `interrupt`, `kill_first` and `behind` rows only, and those kinds have no key. The TBF world schema has the table but ships 0 rows
  (`forever/sql/README.md`). The TBF run refuses a raid group (`StartRun`, `group-raid`). So these keys cannot change a 5-man run in either codebase.
* **Stand (pull stand, stand clearance, stand discipline, stand pull pre-cc), the aggro estimate (4 keys), straggler pull, respawn nest, totem focus, pack focus,
  auto cc above/risky (14 keys)**: these are the 5-man keys that do matter, and they are not ported here on purpose. `ApplyConfig` forces them off
  (`TbRunFactsPure.h`) because the readers are not ported; each reader is a 100-600 line geometry search in `commands/Commander.cpp` (hostile scans, navmesh and
  line-of-sight queries; for example `ReadStandPullHold` 11115, the clearance read 10640, the ahead estimate 11265) whose result only a live run can tune. Porting
  them blind would put 14 switches in the template that look live and were never walked. They are the follow-up (one key family per PR, each with a live check),
  listed in the table with their TB reader line.
* **Loot rules**: covered, see `ported-other` above.

## Part 2: the player-led run (opt-in)

**Start.** `.tb run start <tank> <plan> lead=player`, typed in game by the player who leads his own party (`lead=bot` is the default said out loud; any
other `lead=` value is `bad-argument`). `<tank>` is the bot that pulls (the run's `leader` as always: `.tb run status|stop|pause|resume|events <tank>` work as before).
This is the smaller of the two options the ticket allows: a word on the existing command, no new config switch to forget. The existing key
`AiPlayerbot.DungeonRunPlayerLed` (TB default 1) is the master switch: 0 refuses the word (`disabled`) and ends a player-led run already going on the next tick.
Without the word nothing changes: `StartRun` is untouched and a bot-led run behaves as before (the default, D1).

**What it does** (the Turtle human-lead behaviour, `runtime/PlayerLedPolicy.h` unchanged, 1242 lines, 54 KB of tests in `tools/test_player_led_policy.cpp`):
the player leads the party and walks wherever he wants; the bots follow *him* (they keep him as their commander, nothing is rebound); every second the run reads
where he stands (`PlayerLedPick`), picks the plan's open pack or boss step nearest him within `AiPlayerbot.DungeonRunPlayerLedPullYd` (default 40 yd, on the
same floor and team, a navmesh way no longer than 1.5 times the straight line) or the one the party is already fighting, and the tank pulls it once he stands still
near his bots (the gate, the rest, the crowd control, the revives and the fight ceilings are the bot-led step machine's own). The run never orders a walk (`move`,
`walk`, `escape`, `rescue` are dropped: "you lead the way"); the plan's rows are the *order of the packs and the places of the bosses*, not a route. A player's own order
never pauses the run (`move` classes are obeyed, a fight order is his pull, `stay` holds the next pull until his `follow`); only `.tb run pause` / `stop` do. He down (ghost) or off the
plan's map: the bots hold; back: they follow again; away longer than `AiPlayerbot.DungeonRunPlayerLedAwayMinutes` (10): the run stops. Every pack and boss down: the run is done.
The end of a player-led run (stop, done, time limit) sends the bots `follow` (not `stay`): they go on following him.

**Refusals** (nothing changes, in the order checked; `forever/src/host/run/TbRunPlayerLedPure.h`, the bind gate of the Turtle policy `PlayerLed::CheckBind`):
`no-commander` (the console), `not-bot` (the tank), `no-plan`, `disabled`, `commander-is-bot`, `not-grouped`, `raid`, `not-leader` (the starter must lead the party),
`group-too-large`, **`no-bots`** (no bot in the party) and **`not-controllable`** (a bot that is not the starter's own: its host master and its commander are somebody else's),
`not-live` (a bot out of the world), `hired`, `bot-bound` (a bot of his in another commander's binding, for example a bot-led run's tank),
`tank-not-in-party`, `tank-not-bot`, `not-commanded` (his own bot with no commander yet: bind the party first, `.tb master party`, the run never binds or rebuilds a kit),
then the executor's tank check (`no-engine`, `no-tank`: a warrior tank or a bear druid with a pull kit, `PlayerLedStartCheck`), `already-running`, `wrong-map` (he and every bot stand in his instance of the
plan's map), `bags`, `loot-method`. "Owned" means the bot's host master or its commander is the starter. Other real players in the party are allowed (they are never ordered).

**Engine facts used** (all in project files; no ForeverCore change):
* the bot-led run is keyed by its tank and requires the tank to lead the group (`TickRun`, `group->GetLeaderGUID() != rec.leader`): the player-led tick expects the player
  as group leader instead;
* `SyncBinding` would bind every member to the tank (`SyncBinding`, `BindMember`): skipped for a player-led run, as is the real-player pause and `OutsideOrder`'s pause (replaced by `PlayerLed::NotePlayerOrder`);
* the executor requires followers bound to the lead bot (`ReadParty` in `TbRunOrders.cpp`, `expectedCommander`): the new `Party::commander` is the player for a player-led run, so `follow` and `revive party` line up with the bots' real commander;
* the tank is not held from following (`HoldRunLead`, read in `TbOrders.cpp` `BeforeEngineTick`, is not called): it follows the player like the other bots, and pulls on the run's orders;
* the run orders only the roster it accepted at the start: the executor's party is the tank plus `bound` (`Issue`, `TbRunOrders.cpp`, `party.members`), never every bot the group holds now;
  every second `SyncPlayerLedRoster` drops a bot that left the party or is commanded by somebody else (one `roster` event each), and the run ends when its tank is rebound ("the tank bot is no longer commanded by you");
* `follow` (the player is back) and `revive party` go to the tank too in a player-led run (a bot-led run's lead gets `stay` there, `TbRunOrders.cpp` `DoPartyWide`/`DoReviveParty`): the player, not the tank, walks;
* the party-wide reads (`PartyGuids`: the tank and `bound`) list the owned bots, so a stop, a pause and the combat read cover them; `ReleaseMember` leaves their binding alone because their commander is not the tank (`TbRun.cpp` `ReleaseMember`);
* a group's run is found by the group leader or, for a player-led run, by its commander (`RunOfGroupLeader`, `TbRun.cpp`): the hooks the bot engine asks (`BotInRunningRun`, ...) answer for a player-led party too.

**Not done / limits.** A bot that joins the party after the start is not part of the run (Turtle: the same). `summon` is still not supported on ForeverCore (decision D3), so the straggler
ladder's `summon <bot>` is refused `unsupported` by the executor and the run's note says so; the player brings the straggler. The run rows' `from step N` start of
`run/wc-r9` is not combined with `lead=player` (a partway start of the picker exists, `PlayerLed::State::started`, but is not wired). A player-led run is not offered to the dashboard feed beyond what a run record already shows (`mode=player commander=<name>` in `.tb run status`).

## Tests

* `python3 forever/tools/test_run_knobs.py` - the table against the source and the template (mutations below).
* `g++ -std=c++17 -Wall -Wextra -I. forever/tools/test_run_playerled.cpp -o /tmp/test_run_playerled && /tmp/test_run_playerled` - 143 checks: the `lead=` word, every start refusal, and the scripted headless
  check: a GM walks a seven-step plan from its entrance, the run pulls pack one, two, three and then the first boss each only when he stands near it and still, in plan order, never orders a walk,
  and never touches the pack after the boss; the default (state off) still walks the plan itself; the GM away is `stay`, back is `follow`.
* `python3 forever/tools/test_run_playerled_wiring.py` - 16 source pins for the glue no standalone test can run: a bot-led run is untouched (`StartRun`, `SyncBinding`, the real-player pause), the player-led tick (group leader,
  roster, tank rebound, key off, pick before the facts, the player-led `Tick`), the executor (roster only, followers lined up with the player, the tank follows), the end sends `follow`, the three keys are read by the glue.
* the policy's own tests stay in `tools/test_player_led_policy.cpp` (`tools/verify_all.sh`).

Mutations the tests catch (run by hand, 2026-11-22; the knob test: a built file starting to read a not-read key, a moved `read` citation, a stale code statement; the wiring test: the tank given `stay`, a bind in a player-led run): a not-read key that a built file starts to read; a `read` row whose line moved; the `lead=` word taken from the leader or plan position; `DecideStart` skipping the owned-bot
refusal or the commander rule; `Pick` never picking a step (the boss is never reached); `Dropped` letting a walk through; a bot-led tick routed through the player-led policy.

## Review decisions (Codex adversarial, 2026-11-22)

* **"Enabled by default": not changed.** The opt-in is the explicit word `lead=player` on the start (owner decision 2026-11-22: "an explicit option ... default stays D1"): with no word no run is ever player-led, whatever
  the key says. `AiPlayerbot.DungeonRunPlayerLed` is only the server owner's kill switch and keeps the Turtle default 1: the same shared `PlayerbotAIConfig.cpp` sets it for the Turtle build, and a TBF-only default would
  break the AGENTS.md rule that the code fallback equals the shipped template. Set it to 0 to refuse the word everywhere.
* **Orders to a bot that joined or was rebound after the start** (real): fixed, the roster above. Round 2: a dropped bot's queued run orders and run pull are cancelled before the entry goes
  (`CancelRunWork` cannot reach it afterwards), and `RunOfBot` gives a late joiner or a dropped bot no run policy (kill-first, armed triggers, plan map).
* **The recovery `follow` made the tank stay** (real): fixed, the tank follows in a player-led run.
* **Two player-led runs in one party** (real): `StartPlayerLedRun` refuses `already-running` when the player has a live player-led run or any bot of the party (the tank included) is in another live run.

## Live check

`LIVE-QUEUE.md` row (READY, forever-test2): a player-led RFC start with a GM leading, the bots follow to the first pull.

## Setting audit and restoration notes

The shipped engine template is generated from `PlayerbotAIConfig.cpp` and a scan of the compiled source.
A loader assignment or clamp can fool the scan. A read elsewhere in the loader can too, as can copying a flag
into facts that lack the rest of their inputs. The run knob table adds notes to the template. The older CSV and
its generated template under `forever/data/waterys/` are reference data. `TbDungeonDefaults.h` is a separate table
that compares explicit values for a startup warning. It makes no gameplay decisions.
`TbIniConfig.cpp` accepts and stores arbitrary valid INI keys. The removed lines can remain in an old file.
The startup comparison skips the three retired run keys. An explicit config inspection can still list them.

The history below comes from `git log -S` on settings, readers and fact writes. The legacy run supplies the four
run rules in `860deffd38^:commands/Commander.cpp`. `860deffd38` deletes that file and its readers as part of the
explicit removal of the legacy build. No merge drops a working Forever run reader for any of these four settings.

### `AiPlayerbot.DungeonRunPackFocusSparesTacticUnits`

- `db58f90e48` added the legacy reader. `Commander.cpp:11730` supplies the flag that `PickPackFocus` and
  `PackFocusSparesEntry` use in `runtime/DungeonRunPolicy.h:27935,28151`. The fallback skull skips enemies with
  their own live tactics, or named by a tactic for this fight. The commit describes live fights with the rule.
- `cb1734888e` deliberately forces the fact false in `TbRunFactsPure.h:363`. The port notes in `f6b69d8225`
  explicitly defer it. The Forever config read ended at the assignment, and the generator counted its value as
  wired. The pure selector and its decision-capture fields remain available to policy tests and replay.
- When an add runs in early, a fallback skull can send every bot after it even when a boss tactic needs it alive
  for another job. The usual boss-step exceptions still apply.

### `AiPlayerbot.DungeonRunGuardLeavesAssignedTank`

- `20009b69da` added the legacy reader at `Commander.cpp:11896`. The raid fact gates the assignment grace clock
  and `RaidGuardTick` in `runtime/DungeonRunPolicy.h:53610,52283`. After the grace period a loose enemy may still
  be picked up. The rule is runnable in the legacy path and covered by policy tests.
- `e4a11f3701` explicitly turns off raid boss sub-rules when adding raid-size runs. `RollUpRaid` still forces
  the fact false at `TbRunFactsPure.h:658`. The Forever config had only the assignment. The generator counted
  that assignment, while the run knob table called the flag hard-coded. Capture and replay list the pure fact.
- A five-player run misses nothing. A raid run has no guard rule that reserves a loose enemy for its assigned tank.

### `AiPlayerbot.DungeonRunAggroRingYd`

- `6cd690921e` added the radius. `789426620b` added a look-ahead read. In the legacy run,
  `Commander.cpp:10287,11280` passes the radius into `EstimateAggroRing`, which estimates help calls along
  the pull and approach. The policy reads the resulting joiner and look-ahead facts at
  `runtime/DungeonRunPolicy.h:29360,44445,45591`; the radius itself never belongs to the policy facts.
- `cb1734888e` and `f6b69d8225` deliberately omit that geometry read. `5b240bc0fe` later copies the estimate,
  ceiling and ring switches via `ReadConfig` and `ApplyConfig` but still supplies no joiner or look-ahead estimate.
  Before removal, the Forever radius reached only the 5–40 yd clamp, plus the separate startup default comparison.
- Before walking up to a pack, the run cannot warn or rest based on how far help calls would wake nearby groups.

### `AiPlayerbot.DungeonRunRespawnNest`

- `245e691c11` and `7d64025812` supply the legacy nest behavior and its switch. `Commander.cpp:8626,8638,8657`
  reads static-spawn delays, distance from home and nearby nests. `860deffd38` removes those suppliers. The first
  Forever host forced the feature off. `5b240bc0fe` copied the setting in and recorded the missing reads as follow-up.
  Forever has never supplied the full set of inputs. The incomplete port was already present before the cleanup.
- `LoadDungeonRunKeys` reads the INI at startup and on reload. `TbRunFacts.cpp:830,5798` copies the flag through
  `ApplyConfig` in `TbRunFactsPure.h:342`. The policy uses the flag in `NestLeavable` for `NestOnlyCombat` and
  in `GatherAnchorInNest` for `SendGather`. Those decisions require `UnitFact::respawnSec` and `homeYd`, plus
  `Facts::nestUnits` for gathering. The generated decision-capture fields can record or replay those values.
  They supply no observations to a live run. `6b9100f7dd` added the separate `spawnRespawnSec` for clearing a
  respawned pack. The copies at `TbRunFactsPure.h:1100,3654,3905` write that field. `AddEngaged` reads home
  distance only when the stand-pull wander wait is on, and `EngagedFact` has no nest delay to copy.
- If fast-respawning enemies near their spawn keep party members flagged in combat without attacking them, the run
  can still wait for a fight that keeps coming back. It can also gather the party next to those enemies.
- To restore it, add a static-spawn delay to `EngagedObs` and copy it to `UnitFact::respawnSec` in
  `TbRunFactsPure.h:2950,2957`. In `TbRunFacts.cpp:1586,2223`, read that delay and home distance for nest-enabled
  combat observations, including each member's list. Preserve the current wander and respawned-pack reads.
  Before policy dispatch in the same file, read nearby living hostiles within `kNestGatherYd + kNestYd` only
  when the policy is about to gather, with the same search margin as the legacy host. Fill `nestUnits` and set
  `nestUnitsRead` on a complete read. Reuse the
  bounded local creature visit. Keep the policy's static-spawn, party-hit and plan-objective checks. About
  60–100 lines plus tests. Risk is medium because an incomplete or over-broad read can dismiss real combat or
  move the gather to a different point. Test an objective, a temporary summon and a nest enemy hitting the party.

### `AiPlayerbot.ClassRace.UseFixedClassRaceCounts`

- The inherited loader and legacy `RandomPlayerbotFactory.cpp:880,908,982` created from the fixed counts.
  `RandomPlayerbotMgr.cpp:1184,1366,1391` used them for the allowed online mix and shortage reporting. The
  historical code paths were live. `956a7efef2` deletes both files in a cleanup. The merge `f3bd675ec2` inherits
  those deletions. The commit text says cleanup and gives no decision on dropping fixed-count population control.
- `PlayerbotAIConfig.cpp:1338,1403,1437` still parses `ClassRaceProb.<class>.<race>` into `fixedClassRaceCounts`
  and can issue validation messages. The generated census saw the loader's own branch. No pool code reads the map.
  `TbPoolCreate.cpp:424–453` uses the host's census or rotating composition and the allowed class and race pairs.
- A live fight misses nothing. A new pool cannot use exact race and class headcounts to stock the parties.
- To restore it, branch the normal creation path at `TbPoolCreate.cpp:424–453` on the loaded flag. Count matching
  existing and pending pool records by pair once per create job, then choose a valid pair with a positive remaining
  quota. Debit only after a creation is accepted, stop at the quota, and keep lineage creation on its own path.
  For parity with the old online mix, account for the quotas when planning logins in `TbPoolScheduler.cpp:736–844`.
  Rebuild the parsed map on a full config load. About 100–160 lines plus tests. Risk is medium to high because a
  scarce role, a retired race, failed asynchronous creation or concurrent refill can skew or stall the pool.

### `AiPlayerbot.GenerateFishLocations`

- `480dfae928` made the legacy rebuild opt-in. `e633774241` deliberately forced it off because the pinned core
  lacks the needed area query. `76f3406052` removed the last downstream switch readers and the unreachable engine
  generator. `14b689b03a` deleted the remaining stubs and points an empty fish store to the named-location migration.
- The remaining config read only logged an error on true and reset the flag. The generator counted that branch as
  wired. `TravelMgr.cpp:3141` reads persisted fish locations and uses local fishing if the store is empty.
  Nothing changes during a dungeon run. Missing fishing destinations cannot be rebuilt from the old switch.

### `TortoiseBots.LogLevel`

- `8093cdc817` says the first shipped key had no reader and adds working legacy startup and config reload calls.
  `860deffd38` removes both calls with `host/BotHostAdapter.cpp` in the legacy cleanup. The commit text gives no
  decision to drop module verbosity, and there was no separate merge loss. The Forever reader had no caller.
- `host/ModuleLog.cpp` reads the module config, clamps the level to 0–3 and stores it in an atomic. The
  `TB_LOG_*` macros in `host/ModuleLog.h` gate existing call sites, including run traces and movement details.
  An explicit lower level could not quiet those lines. Both Forever world hooks now call the reader in engine
  builds. Level 2 remains the fallback and the initial level. The existing debug gate has no live callers.
