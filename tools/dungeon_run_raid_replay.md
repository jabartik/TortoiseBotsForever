# Long raid replay

## Changes

- Share the one-second replay model and shipped settings with the short raid test.
- Generate 120 steps across six legs, with gathers, moves, both kinds of pull, rests, bosses with adds, a door and one item.
- Run the same five cases with 20 and 40 members, including the walk back from the entrance after the wipe at step 60.
- Check step order, one pull order per enemy, a living raid at each pull, and completion without pauses.
- Check record sizes against the runner's caps and bounds from the fixture.
- Print elapsed and waiting turns for every leg and enforce a 20-second wall-clock limit for the executable.

The standalone runner already discovers both files through `tools/test_*.cpp` in [verify_all.sh](verify_all.sh#L105).
Set a case's wait limit to `kMeasure` to print a proposed bound. The first bounds are provisional until measured on the
build server. The last leg must wait no more than 120 percent of the first leg's waiting turns.

## Retained records

The replay reports peaks for [completed boss steps](../runtime/DungeonRunPolicy.h#L4812),
[boss corpses](../runtime/DungeonRunPolicy.h#L5548), and [held items](../runtime/DungeonRunPolicy.h#L5553).
These have no independent cap. The replay's bounds come from its six bosses and one item.
[Uncleared steps](../runtime/DungeonRunPolicy.h#L4302), [unreachable enemies](../runtime/DungeonRunPolicy.h#L5337),
and [missing items](../runtime/DungeonRunPolicy.h#L5539) also have no independent cap. The replay expects them to stay
empty. Event queues are drained each tick as in the host.

## Validation pending on the build server

- Both raid replays and the runtime limit at `-O0`. A pause is reported with the case, step and policy reason.
- Related standalone tests — `test_auto_cc_policy`, `test_door_key_gate_policy`, `test_dungeon_defaults`,
  `test_dungeon_run_policy`, `test_follow_shut_door_wait_tick`, `test_karrz_stall_guards`, `test_player_led_policy`,
  `test_raid_layout_policy`, `test_return_gate_policy`, `test_revive_water_policy`, `test_run_c6`, `test_run_facts`,
  `test_run_facts_s9`, `test_run_leader_controls`, `test_run_liquid`, `test_run_raid_check`,
  `test_run_resume_live_gate_policy`, `test_run_time_sinks_policy`, `test_run_wc`, `test_stay_arrival_policy`, and
  `test_walk_back_raise`.
- Compiler-backed Python checks in `test_breath_surfacing_action.py`, `test_plan_rows_forever.py`, and the pure raid
  check in `test_run_raid_wiring.py`.

The source check failed first because the shared model and long replay were missing. The docs, registry and generated
file checks passed. Source-only tests found existing failures in `test_run_knobs.py`, `test_shipped_defaults.py`,
and `test_boss_movement_owner_wiring.py`.
