---
id: server-run-trace
title: Run Trace (opt-in recorder and scorer)
category: server
summary: Record what a party of bots did during one run as a bt-trace v1 JSONL file plus a per-run summary, and score it offline.
tags: [guide, trace, recorder, oracles, testing, schema]
relates_to:
  - server-configuration
  - play-dungeons-and-raids
  - server-dashboard
  - developers-architecture
---

# Run Trace

The run trace answers "what did the bots actually do in that run" with data instead of a watched replay. A GameMaster starts a **run** with a name (the **run id**); the server writes one JSONL **trace** of the party's bots until the run is stopped, plus a small **summary** file. `tools/trace_score.py` scores a trace offline and writes its verdicts into the summary, so one build can be compared with the next on the same scenario.

It is **off by default** (`AiPlayerbot.RunTrace.Enabled = 0`) and costs almost nothing while no run is active: one atomic check per world tick and one walk over an empty listener list per engine action. The schema is `bt-trace` version 1.

## Start, stop, status

```text
.tb trace start <run_id> [party [<leader>] | bot <Name>] [driver=<model>:<effort>:<run>]
.tb trace stop [<run_id>]
.tb trace status
```

`.tb trace` is a GameMaster command and also works from the server console. Up to four runs trace at once, each bot in at most one trace.

- `party` (the default) follows the group of the sender, or of the party leader you name after `party`. The group must hold at least one bot with an AI. From the console you must name the leader (`party <leader>`).
- `bot <Name>` follows one bot.
- A bot belongs to at most one trace. Starting a trace for a bot or party that is already being recorded is refused; the refusal names the running trace to its starter or a GameMaster, and says "another trace" to anyone else.
- A run also ends by itself: size cap reached (`size_cap`), no bots for 10 s (`scope_lost`), config switch or bot AI off (`disabled`; a `start` with either off is refused), server shutdown (`shutdown`).
- If the starter logs out, the run ends once the group has no bots for 10 s (`scope_lost`).
- `.tb trace stop <run_id>` stops that trace only; an unknown run id is refused and the running trace ids the caller may see are listed. A plain `.tb trace stop` stops the caller's own trace, or the only running trace when the caller may stop it; with several running and none matching the caller it refuses and lists the traces the caller may see. Only a GameMaster or the player who started a trace may stop it.
- `.tb trace status` lists every running trace the caller may see (and one still ending); a trace's run id and scope are named only to its starter or a GameMaster. A trace that ended with a write failure stays listed (name and reason) until its starter or a GameMaster asks once, also while other traces run. Server shutdown ends all of them.

`driver=<model>:<effort>:<run>` names what drove the run. It may stand anywhere after the run id, once, and takes 1-96 letters, digits and `. _ - : +`. It is written to the summary as `driver` and shown by the dashboard as self-reported: the server cannot verify it.

A run id is 1-64 characters of letters, digits, `.`, `_` and `-`, and may not start with `.` (it becomes the file name). A run id that already has a trace file is refused.

## Files

Under `AiPlayerbot.RunTrace.Dir` (default `traces`, relative to `LogsDir`):

| File | Content |
| :--- | :--- |
| `<run_id>.jsonl` | The trace: one JSON object per line. |
| `<run_id>.summary.json` | One JSON object per run, written when the run starts (`status: running`) and when it ends; `tools/trace_score.py` adds the verdicts. |

| Key | Default | Meaning |
| :--- | :---: | :--- |
| `AiPlayerbot.RunTrace.Enabled` | 0 | Record traces. |
| `AiPlayerbot.RunTrace.IntervalMs` | unset | Milliseconds between frames (250-10000). The engine uses 500 when unset. |
| `AiPlayerbot.RunTrace.Dir` | `traces` | Output folder. An absolute path stands as written; a relative one sits under `LogsDir`. |
| `AiPlayerbot.RunTrace.MaxFileMb` | unset | Size cap of one trace file in MB. The engine uses 64 when unset. |

The keys are read when the engine configuration loads, not by `.reload config`.

## Trace records

Every line is a flat JSON object with the same five leading fields: `"v":1` (schema version), `"k"` (the kind), `"run"` (the run id), `"src":"server"` (the producer), and `"t"` (milliseconds since the run started). GUIDs are strings, `"0x"` plus lower-case hex. Readers ignore unknown kinds and fields, so fields can be added without a version bump.

| `k` | When | Fields (besides the common five) |
| :--- | :--- | :--- |
| `header` | once, first | `schema` (`bt-trace`), `scope` (`party`/`bot`), `scope_name`, `requester`, `tb_version`, `start_unix`, `interval_ms`, `max_bytes`, `map`, `instance`, `caps` (what this producer records: `facing`, `moving`, `interrupts`, `in_fire`; a scorer answers `na` for an oracle whose capability is missing). |
| `party` | per scoped bot, when first seen (also a bot that joins later) | `g`, `name`, `class`, `role` (`tank`/`heal`/`dps`), `level`. |
| `mobs` | per hostile, the first time a bot sees it (registry, at most 1024 per run) | `g`, `entry`, `name`, `level`, `rank` (0 normal, 1 elite, 2 rare elite, 3 world boss, 4 rare), `boss`. |
| `frame` | every interval | `bots`: array of bot samples; `mobs`: array of hostile samples. |
| `event` | on change | `ev`, and when set `a`, `b`, `n`, `s`, `s2`, `aoe`. |
| `action` | an action the engine took out of its queue | `g`, `name`, `res`, `rel`, and when set `src_trigger`, `n`, `tl`. |
| `end` | once, last | `reason`, `counters`. |

**Bot sample** (in `frame.bots`): always `g`, `al` (alive), `cb` (in combat), `st` (engine state: `c` combat, `n` non-combat, `d` dead, `r` reaction), `hp`, `mhp`, `pw`, `mpw`, `pt` (power type: 0 mana, 1 rage, 2 focus, 3 energy), `x`, `y`, `z`, `mv` (movement generator active). When set: `tg` (target), `fa` (facing in degrees), `cs` (spell being cast), `fr` (harmful ground aura spell id), `act` (last executed action), `strat` (strategies, only when they changed).
Released ghosts also have `ghost: true` and `ghost_speed` (run speed in yards per second).
Living bots have `speed_boost: true` when mounted or when their run speed exceeds its normal rate. The trace records `run_speed` in yards per second when it differs from 7.

**Hostile sample** (in `frame.mobs`): `g`, `hp` (% of max), `x`, `y`, `z`, `cb`, and when set `tg`, `cs`, `ev` (evading), `cc` (controlled), `thr` (top three threat entries). Hostiles are what the bots fight, target or are attacked by. Each frame keeps the first 24 hostiles by default.
With `TortoiseBots.Run.RaidTrace = 1`, a raid group on a raid map records up to 64 hostiles per frame, bosses first.

**Events** (`ev`): `death`, `boss_kill`, `combat_on`, `combat_off`, `loot`, `cast_interrupted`, `action_loop` (the same action failed more than 8 times in 10 s), `hunter_step_out` (a hunter's dead-zone step attempt: `s` the target distance, `s2` the same fields as its bot_events row, including `moved`, `attempt` and the per-check refusal counters `idlePack`, `sight`, `path`, `tether`, `floor`, `tooNear`, `door`, `move`, `tooFar`, and `melee`, with `ring=1` if it searched around the target), `hunter_step_out_blocked` (`s` the target distance, `s2` the movement blocker in `reason`), `follow_place` (`a` the bot, `s` why the place was chosen: `station`, `station-other-floor` (the one followed is on another floor), `station-back-spot`, `station-refused`, `walk-to-player` (the slot failed from another floor), `follow`, `follow-trail`, `follow-rescue`, `follow-hold`; `s2` `to x y z player x y z`; at most once a second per bot and reason), `reaction_step` (an action of the reaction engine, such as `avoid aoe`, started a walk of bot `a`, or could not: `s` the action, `s2` `to x y z` or why the bot stays, `b` the bot's victim). Reaction actions have no `action` records.
Water entry and swim leg refusals share a two-second limit per bot in `follow_place`.
`rogue_strike_refused` records one sustained strike refusal per rogue per fight. `s` holds the spell ID and `s2` holds the core's numeric refusal code.
`pull_refused` gives one reason in `s` when the pull action is refused, such as `SPELL_FAILED_MOVING` or `party-in-combat`.
Each `follow-footing-rescue` records where a follower was moved from and to, and why.
`follow-unsupported-walk: gap at x y z` gives the failed sample and reason.
`mesh gap` or `mesh step height` marks a later failed sample after the complete-path check confirmed more of the walk. `follow-supported-prefix` gives the end of the checked part when it launches.
All reasons for this refusal share the same one-second limit per bot.
For player-led dungeon swims, leg refusals distinguish sight, liquid and hazards from door and pack checks.

For an `avoid aoe` reaction with a detected hazard, `aoe` gives `kind spell x y z radius` in one string. The kind is `ground`
for a ground object or ring, `creature` for a creature's periodic effect, `trap` for a trap or mine, or `list` for a listed
creature aura. The spell is a numeric ID (`0` if unknown, or the arming spell for a mine). The position is the hazard's centre
and the radius is in yards.

`area_refused` records one refusal at most every two seconds for each bot. The event gives the bot in `a`, the area spell in `s`, and one reason in `s2`, such as `control`, `idle`, `loose`, `mana`, or `threat`.

`target_reselect_failed` records a failed target choice during a fight in a player-led five-player dungeon.
It gives the bot in `a` and the reason in `s`, at most once per second for each bot.

`follow-rescue-lead` marks a walk to the lead after magma blocked the original catch-up walk in a bot-led dungeon.
`follow-from-off-mesh` records a landing back on the walking map. In five-player dungeons led by a player, it must lead to that player.
`follow-ground-trail` records the end of a checked trail section of up to seven yards when no complete route reaches
the player, when a walk has been refused for missing floor support, or when a follower continues along the trail.
`follow-ground-trail-end` gives a single reason when the trail ends or a section is refused, at most once a second per bot.
`segment: join floor`, `join sight`, `door`, `cloud`, `liquid` and `hazard` report the failed sample or leg in `to`.
`follow-island-step` records a stalled follower's launched step or hop from isolated floor in a dungeon led by a player.
`follow-island-no-floor` records a probe that found no safe, connected landing. The `to` fields give the bot's position.
`station-floor-refused` records a formation walk refused because its landing had no complete route back to the leader.
`follow-unstick` records a short recovery attempt, including a point-generator retry. `follow-stall` gives the reason a
stationary follower could not try, once per stall after eight seconds and at most three times per bot per run.
Both give movement flags, stand state, spline finalization, control states and speeds. `points` and `length` describe the
route handed to the core before it adjusts the vertices. `launchMs` is the launch duration, with `0` for a failed launch
and `-1` when no launch was recorded. `priorFollow` gives the previous follow launch on a recovery row.
`follow-run-track` marks a launched walk on the bot lead's recorded path.
`follow-floor-points` marks a launched player-follow walk that added floor points. The `to` fields give the first added point.
`follow-map-link` marks a short connection used by a launched player-follow walk. The `to` fields give the far end.
`follow-map-link-refused` marks such a connection that was found but has no floor at an end or no clear sight.
`follow-no-land-query` marks a checked follow walk that failed before its path query returned flags.
`follow-retry-refused` marks a failed rescue attempt before follow tries other routes.
`follow-return-pack` marks a return held by idle enemies on the available route.
`follow-raise-stalled` marks a stalled resurrection attempt that yields to follow.
`run-track-refused` reports the first refusal of a fresh track in `s2` as `check <reason>`.
`link` reports a break in the trail with both recorded heights (`from-z`, `to-z`)
and the gap in yards and milliseconds (`gap-yd`, `gap-ms`).
`too-long` means the walk exceeded 80 yards including the join.
`no-floor` means the trail ran out before a supported point, a dry point near the lead, an eligible stop or a shallow end.
`join-wall` means static geometry blocked both sight lines, one and three yards above each end of the step onto the track.
`drop-blocked` means a wall, object or shut door obstructed the step down.
`drop-far` means no fresh linked point was within drop range.
Each bot can write one refusal every five seconds.
`follow-run-swim-track` marks a stalled swimmer taking its lead's recorded route or rising to the surface to join it.

`mesh-hole` gives the bot in `a`, the decision in `s`, and the gap number in `s2`. Repeated decisions can each appear.

**Action outcomes** (`res`): `OK`, `FAILED`, `IMPOSSIBLE`, `USELESS`, `PREREQ`, `VETOED`, `BACKOFF`. `rel` is the relevance after multipliers. A bot repeating the same action with the same outcome and trigger within one second is one record: `t` is the first, `tl` the last, `n` how many.

**End counters**: `frames`, `events`, `actions`, `party`, `mobs`, `deaths`, `loops`, `records`, `bytes`, `dropped`, `truncated`.

## Summary file

`<run_id>.summary.json`, one object:

```json
{"v":1,"schema":"bt-trace","run":"r1","src":"server","status":"complete","end_reason":"stop",
 "scope":"party","scope_name":"<leader>","requester":"<requester>","tb_version":"0.4.1+0123456789",
 "trace_file":"r1.jsonl","start_unix":1760000000,"end_unix":1760000600,"duration_ms":600000,
 "interval_ms":500,"map":70,"instance":12,
 "counters":{"frames":1200,"events":14,"actions":3100,"party":5,"mobs":22,"deaths":0,"loops":1,
             "records":4341,"bytes":2104332,"dropped":0,"truncated":false},
 "oracles":[{"id":"action_loop","name":"action failure loop","verdict":"fail","count":1,
             "first_ms":41200,"detail":"1 loop(s); live detector flagged 1"}],
 "verdict":"pass","scored_unix":1760000700,"scorer":"trace_score.py v1","trace_complete":true,"bad_lines":0}
```

`status` values: `running`, `complete`, `aborted`, `failed`, `incomplete`. A clean shutdown ends the trace as `complete`
when the writer finishes. A trace left running is marked `incomplete` at the next server start. The scorer fills
`oracles`, `verdict`, `scored_unix`, `scorer`, `trace_complete` and `bad_lines`.

### Fields the dashboard reads

The server also writes the fields the Dungeon runs tab reads. They come from events the recorder already sees; nothing reads the database or scans the world.

| Field | Content |
| :--- | :--- |
| `mode` | `run_leader` when the run leader walks a plan for the requester, `commander` when the requester has a standing `.tb master` binding, else `observe`. |
| `build` | `{"image", "module", "core"}`. |
| `driver` | The `driver=` argument; `human` for an observe run without one, `unknown` otherwise. |
| `started`, `ended` | ISO 8601 UTC. |
| `plan`, `dungeon`, `furthest` | The plan, the instance map and the highest step reached. |
| `bosses` | `[{"entry", "name", "killed_at_s"}]`. |
| `outcome`, `stop_reason` | `cleared`, `wiped_out`, `stopped`, `partial`, `abandoned`; the end reason. |
| `clear_s` | Seconds to the last boss kill, when cleared. |
| `wipes`, `deaths` | Position, bot, role and the run leader's step, at most 200 each. |
| `party` | Class, role and level of the traced bots. |

A boss counts as killed when a unit the bots saw alive is found dead. A boss killed before the trace started cannot be counted, so start the trace before the first pull.

## Dungeon live checks

The offline judges in `tools/live-checks/` need complete party traces and matching event transcripts. Give each try a fresh
trace ID. If the event transcript has no matching ID, start its batch with `capture run=TRACE_ID map=MAP_ID plan=PLAN`.
Keep each event through the final run event, and keep the trace recording until then. Stockade entrance observations use map
34 and plan `stormwind_stockade` and end with a recorded `done` observation.

If a shared ID is unavailable, use `capture map=MAP_ID plan=PLAN instance=INSTANCE start_unix=SECONDS party=GUID1,GUID2`.
The instance, trace start time and full bot roster must match the trace. For a trace without a run ID, its note uses
`INSTANCE:SECONDS:GUID1,GUID2` with the GUIDs sorted.

For Cathedral key and rest walk trials, put a note named `TRACE_STEM.arm.json` beside `TRACE_STEM.jsonl` when the header
does not carry the proof. Write `run`, `arm`, and `conf` in the note. Cathedral uses `key-yes` or `key-no` and the
observed `item 7146 count = N`. Rest walks use `off` or `on` and the readback of `TortoiseBots.Run.RestWalksToPoint`.

Patrol setup must leave the tested patrols alive. First run the offline config check with the same `--row` values
you will judge. Add `--trial REF:PATH` when checking configs for a local trial SQL overlay. The check reports patrols
that setup could kill, row limits, plan or map errors, and starts more than 25 yards from the preceding row.

```bash
python3 tools/live-checks/patrol_rows.py --check-config CONFIG [CONFIG ...] --row ROW:SPAWN
```

## Scoring

```bash
python3 tools/trace_score.py traces/r1.jsonl            # report, and update r1.summary.json
python3 tools/trace_score.py traces/ --no-write          # every trace in a directory, read-only
python3 tools/trace_score.py r1.jsonl --json --set loop_failures=12
```

Ten oracles, all pure functions of the trace (no server needed):

| Id | Fails when |
| :--- | :--- |
| `action_loop` | the same action fails more than `loop_failures` (8) times within `loop_window_ms` (10 s). |
| `threat_off_tank` | a hostile in combat stays on a non-tank for `threat_hold_ms` (3 s) while a tank is alive and in combat. |
| `idle_caster` | a dps mage, warlock or priest in combat with a hostile in view, with at least `idle_min_power_pct` (15) % mana, neither casts nor executes an `OK` action for `idle_hold_ms` (4 s). |
| `deaths` | any party bot died. |
| `oom_healer` | a healer below `oom_pct` (5) % mana while the party fights for `oom_hold_ms` (3 s). |
| `facing` | a standing bot in melee or casting is more than `facing_deg` (90) degrees off its target for `facing_hold_ms` (2 s). |
| `self_interrupt` | one bot has `self_interrupt_count` (3) casts cancelled while moving within `self_interrupt_window_ms` (30 s). |
| `stuck` | movement is active but the bot moves less than `stuck_min_move_yd` (1 yd) for `stuck_hold_ms` (5 s), or paces back and forth in a small area. |
| `in_fire` | a bot stands in a harmful ground or area effect for `fire_hold_ms` (1.5 s). |
| `rest_failure` | eat/drink/rest fails `rest_fail_count` (5) times within `rest_fail_window_ms` (30 s), or a bot below `rest_low_mana_pct` (30) % mana stops recovering for `rest_stall_ms` (20 s). |

Thresholds can be overridden with `--set key=value`.

## Dungeon run verdict

```bash
python3 tools/run_verdict.py events.txt --status status.txt --trace run.jsonl.gz
```

Save the event reads for one run in a single file with the final `.tb run status` line there or in `--status`.
The reader accepts both event print forms, decodes reasons, and joins overlapping reads by sequence number.
An unreadable event leaves a gap unless another read supplies its sequence. Status needs a final state, `ev=`, and elapsed time matching the end event.
Use `--plan NAME` to supply the shipped plan name when it is missing from the status and start event.
Repeat `--trace` for plain or gzip JSONL from the same party trace. Align trace time zero with the run start.
Rule 5 is `NOT SEEN` without a valid map in the trace header or if the map differs from the plan's map.
It is also `NOT SEEN` if the trace extends beyond the run by more than the larger of five seconds or ten percent.

1. The file must describe one run that starts at step 0 and finishes with `done`. Stopping before an `until` step fails.
2. A wipe, a pause, or two tank deaths at the same step fails. The line shows total tank deaths and the number of `lead-dead` notices.
3. Bring, wipe return, shut door crossing, move skip, rescue teleport, unstuck placement, ride placement,
   catch-up, floor rescue, self-recovery, and help all fail. A portal bring needs a crossing on that plan step.
   A revive teleport fails when it moves the bot, including when the run teleports a dead bot before raising it.
   A combat drop is a note listing the entries when every entry is marked `cannot be attacked` or `held at low health`.
   A drop with other entries or without a named entry fails.
   Dropping combat with far enemies for a wipe return fails.
   Status skips fail. An unclassified event makes this rule `NOT SEEN` and is named.
4. Each required boss row needs a death in the final status. A waived boss fails unless its plan row allows the waiver.
   When boss 10435 walks away by design, the later boss row still needs a kill.
   Allowed exceptions are listed by entry. A plan without boss rows gives `NOT SEEN`.
5. Bot positions over 12 yd apart flat or over 6 yd up within 1.5 seconds count as jumps, including for dead bots.
   For living bots, a window with at least two steps counts as walking if every step fits 7 yd/s in three dimensions.
   A `speed_boost` sample at either end of a step raises its limit to 11.2 yd/s. Each step allows 0.2 yd for rounding.
   A move between released-ghost samples is exempt when movement is active and the distance fits the recorded speed.
   Plan rides, lifts, marked hops and portal crossings explain jumps.
   The rule judges a jump against its matched row even if the events have gaps elsewhere.
   If the plan is unavailable, no step is known at the jump, or the step is outside the shipped plan, the rule names that reason.
6. Steps with enemies left fail on `pack skipped, not cleared`, with the event's step, elapsed time and any named entries.
   A deferred pack fails if its retry cannot reach it, its leg ends with it alive, or the end note lists it as left alive.
   A shared pack that the party passed without fighting fails and shows the reason from the step.
   The run excludes units owned by later rows and relisted respawns from the skipped pack's list of living entries.
   After three pulls that killed nothing, one enemy out of reach gives `LOOK` and two or more fail.
   A pack clear that lists enemies out of reach within its distance band gives `LOOK` with their entries.
   A plan-allowed skip because the target is out of reach gives `LOOK`.
   Living units listed in the fight record give `LOOK` with their entries and the recorded reasons.
   A step without a matching spawn, a patroller left alive, or boss 10435 walking away after the wait also gives `LOOK`.
   `nearest of its units left` adds a `LOOK` line with step, entry, yards and reason without changing the verdict.
   The nearest unit can share an entry with a pack that died in an earlier fight.
   The tool omits nearest-unit notes when they name another formation or say the row's own pack is dead.
   Repeated notices of the same kind at a step are grouped with a count.
   Other `not-cleared:` markers are ignored here, as they are for jump attribution.
   An unrecognized step reason containing `not cleared`, `left alive`, or `skipped` gives `LOOK unknown text` with the original reason.
   If more than three steps fail this rule, the report counts the additional steps.

Each rule shows up to three places with elapsed time, the zero-based step and a reason, plus any `LOOK` lines.
Missing evidence shows as `NOT SEEN` on the affected rule, and known failures still count. The last line always shows total party deaths.
The last line is `RUN-VERDICT PASS|FAIL|INCOMPLETE plan= steps= deaths= secs=` with unknown values shown as `-`.
It adds `not_seen=` when evidence is missing and lists each `NOT SEEN` rule with the files or trace setting it needs.
The exits are 0 for six passing rules, 1 for a failure and 3 for incomplete evidence.
Use `--json` for the same result as a JSON object, with `LOOK` in the reason for each advisory place.
The tool reads files and writes its report to standard output.

### Climb report

Run `python3 tools/trace_climbs.py TRACE... [--events FILE] [--json]` on saved JSONL traces to list steep climbs and drops.
It joins consecutive steep rises or falls by living bots, including level travel between them if the stretch stays steep.
It marks gaps longer than 1.5 seconds as `not judged` and gives their times. It skips released ghosts and moves faster
than 14 yards per second horizontally. A climb rises at least 2.5 yards and a drop falls at least 4 yards, with a
height-to-horizontal-distance ratio over 1.5 in either case. Supply saved run events aligned to trace time zero
to label known steps and skip rides, lifts, portals and move skips. The report lists excluded steps or warns when events
are omitted. Each line for a place shows the start, end, height and slope of the first hit in the group, plus the count,
roles and known steps for the place.
Groups are kept separate by map and direction. A hit joins a group when both endpoints are within 5 yards of the
corresponding endpoints of its first hit. `--json` gives the same fields and uses `null` for a vertical slope.
Exit 0 means the traces were read, even if there are no hits. Exit 2 identifies an empty, cut, frameless or duplicate trace.
With `--events`, the climb report checks for at least five matching pulls and 90% agreement in order within three
seconds per pull, warns when it can compare fewer than five, stops on damaged or conflicting events or a mismatch,
and suggests `--events-offset N` if one shift fits.

To check `TortoiseBots.Run.WalkFloorCheck` live, record Lower Blackrock Spire with mode `1` and match
the `walk-floor ledge would refuse` lines to the climb report and run events. Check steps 4 and 459
and review every logged walk for false refusals. Repeat those steps with mode `2` and confirm that a
held companion can try again after six seconds.

## Combat idle report

```bash
python3 tools/fight_idle.py TRACE [TRACE ...] [--min-seconds 15] [--top 20] [--json]
```

- Read plain or gzip traces and number them in command-line order. Each stretch covers consecutive samples of a living member in combat. A cast, landed hit, successful non-movement action, or displacement of more than 3 yd from the start ends it. Movement orders marked `OK` count only through recorded displacement. Death, a missing member, leaving combat, changing maps, or a frame gap longer than twice the interval also ends it.
- Each line shows the step when known, role and class, start time and length, map and coordinates, target distance and entry at the start, and lowest observed party health during the stretch. It lists up to three failed actions with their result and count. Counts for merged action records use evenly spaced times between the first and last attempt.
- A healer goes under `nothing to heal` when every traced party member stays at or above 90% throughout. A member goes under `cannot act` when recorded stun, fear, sleep, or absence of an enemy within 60 yd on the same map covers the whole stretch. This takes priority over `nothing to heal`. Missing evidence is marked `not recorded`.
- The current recorder samples casts in progress and a limited set of hostiles. It does not record landed hits, control effects on bots, or step changes in the trace. The report uses explicit evidence when present. It reads `hit` events with the attacker in `a`, bot fields `stunned`, `feared`, `asleep`, and `enemy_within_60`, and `step` on a header, frame, or step event. The `hits` and `crowd_control` capabilities indicate coverage even when there are no hits or control effects to record. The `nearby_enemies` capability indicates complete enemy coverage for the 60 yd check. The ordinary hostile samples can show an enemy nearby but cannot prove there is none.
- The report selects the longest `--top` stretches across the input and lists them longest first within each text section. Role totals count all qualifying stretches and seconds by category. JSON gives the selected stretches in length order and the same totals.
- Exit 2 identifies the input number and reason for an empty, cut, doubled, duplicate, or foreign file, including a trace with no member samples.
- A complete trace needs an integer `counters.frames` in its end record that matches the number of frames read.
- The final line and JSON show total combat time, time judged overall and by role, and the count and total length of combat gaps. Time between frames counts as combat when a living member is fighting in the first frame. It is judged when at least one of those members is sampled again within twice the recording interval. Seconds are counted once overall and once per sampled role. Below 50% judged, the line starts with `NOT JUDGED ENOUGH` and the tool exits 3. Otherwise it exits 0, including when there is no recorded combat or the stretch list is empty.

## Cost and limits

- **Off, or no run active:** one atomic check per world tick, nothing else.
- **During a run:** each interval, per scoped bot: member reads, its auras, its attackers, and a by-guid lookup of each hostile on its own map. No world scan, no database access.
- Lines are built on the world thread; disk writes run on another thread through a queue of at most 8192 lines / 4 MiB. A line that does not fit is dropped and counted.
- Size: roughly 200 bytes per bot and 150 per hostile per frame, plus action records; five bots in a fight at 500 ms is about 0.3-1 MiB a minute (estimate).
- At the default 500 ms interval, full raid frames can reach the default 64 MB cap in about half an hour.
  Set `AiPlayerbot.RunTrace.MaxFileMb = 256` for longer raid recordings. Action volume and frame size affect how long the file lasts.
- The scope is one party per trace; up to four traces run at once, each bot in at most one trace. Each trace keeps its own queue of at most 8192 lines / 4 MiB, so the total queue memory is at most 16 MiB.
