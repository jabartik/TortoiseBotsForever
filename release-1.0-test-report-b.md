# Release 1.0 test repairs

## Code fixes

- Move dispatch now applies the launch guard and exit check after selecting the shorter path to a shut door.
  See [MovementActions.cpp:3487](ai/playerbot/strategy/actions/MovementActions.cpp#L3487).
- The owner trail comparison uses a local name that Windows headers leave alone.
  See [OwnerTrailPolicy.h:138](ai/playerbot/policy/move/OwnerTrailPolicy.h#L138).
- The shipped chase-limit description fits the 120-character comment limit. The code and template both use `1`.
  See [tortoisebots.conf.dist:2390](forever/conf/tortoisebots.conf.dist#L2390).

## Findings

| Test | Commit | Decision | Change and reason |
| --- | --- | --- | --- |
| `test_run_revfix1_wiring.py` | `b5bba5ad7f` | (a) | Cancellation needs a mutable run to clear water targets. The test checks that it still forgets pending work before cancelling queued orders. |
| `test_run_review_wiring.py` | `b5bba5ad7f` | (a) | Updated the signature and checked that every party member's run orders are cancelled, with pull cleanup gated by combat. |
| `test_shared_scan_bots.py` | `0bcb1b677b` | (a) | Added stand-ins for the deferred follow and chase cache that the real teleport acknowledgement now resets. The grid, list and teleport assertions still run against extracted production functions. |
| `test_shipped_defaults.py` | `60bdfccdc9` | (b) | Shortened the template comment. Both shipped and fallback values were already `1`. |
| `test_tank_reach_enemy_wiring.py` | `5dd1b1d580`, `60bdfccdc9` | (a) | The player-led substitution excludes bot-led runs, so the bot-led reach rule still runs once for normal picks. The test follows every return and accounts for the existing possession exception from `96efd266b3`. |
| `test_spec_audit.py` | `c81d7c4e80` | (a) | The rogue change shifted source lines. Regenerated the audit tables with `forever/tools/spec_audit.py`. Only the rogue table differed. |
| `test_wait_clear_walker_pull_wiring.py` | `aae742654c` | (a) | The standing body pull added a flag to the timeout handler. The test checks that a walker timeout still skips all three ban writes. |
| `test_avoid_aoe_pack_guard_wiring.py` | `dd7f8fb376`, `e70b6ff741` | (a), (b) | Updated the final land path and resumable generator assertions. Fixed dispatch to judge the final door-shortened route before launching it. |
| `test_click_gate_recovery.py` | `cc21212bcb`, `1413732ea0` | (a) | Used the production click declaration and supplied stand-ins for keyed route lookup and recovery. The existing plain gate scenarios still use the real gate and move functions. |
| `test_wl0_wiring.py` | `aa547c1a25` | (a) | Registry lookups now take the confirmation flag to keep previews read-only. The test checks that and the incomplete-read block before account removal. |
| `test_formation_station_wiring.py` | `dd7f8fb376`, `cf70e6b797` | (a) | Updated for the added detour arguments and the ground-follow exception. A door-only dispatch still leaves the place recovery check available. |
| `test_gen_decision_capture.py` | `cc21212bcb` | (a) | Allowed the new missing-key message after checking that its source is a game item title or lockpicking requirement. The exact privacy check still applies to other fields. |
| `test_windows_macro_names.py` | `cfe5aa13c2` | (b) | Renamed the Windows macro collision without changing the distance test. |

The flight stop reported by `test_kb_wiring.py` already has the on-foot and active ground movement gates in
[TbBotMgr.cpp:4307](forever/src/TbBotMgr.cpp#L4307). The gates reject taxi flight, jumps, charges, falls and forced splines in
[TbGroundFollowWalk.h:21](forever/src/host/TbGroundFollowWalk.h#L21) and
[TbGroundFollowWalk.h:98](forever/src/host/TbGroundFollowWalk.h#L98). The held-boss gate is present in the tank tournament and reach
substitution in [TankTargetValue.cpp:295](ai/playerbot/strategy/values/TankTargetValue.cpp#L295) and
[TankTargetValue.cpp:577](ai/playerbot/strategy/values/TankTargetValue.cpp#L577). Their separate suites remain with the other work.

## Verification

The ten assigned Python-only checks, including the creation cases in `test_wl0_wiring.py`, and the Windows name check failed
before the changes and passed afterward. The new final-route assertion also failed before the dispatch fix. The documentation,
command, generated configuration and diff checks passed. Both standalone C++ harnesses assembled their source in Python.

Build server queue for issue #1319

- `forever/tools/test_shared_scan_bots.py`
- `tools/test_click_gate_recovery.py`

The newest local `wt-final-check` log recorded both failures but omitted the compiler diagnostics. The stand-in repairs come
from comparing the production functions against the harnesses and local history. C++ builds, in-game checks and a separate
review remain open. No runtime evidence was collected. All provenance is from local repository history.
