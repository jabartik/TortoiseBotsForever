# Patrol trials for issue 1319

- [The Deadmines](wanderers-deadmines.sql) gives the three patrol pulls waits of 41, 89, and 94 seconds.
- [Shadowfang Keep](wanderers-shadowfang_keep.sql) removes the walker from the courtyard pack and gives its own pull 175 seconds.
- [Wailing Caverns](wanderers-wailing_caverns.sql) moves one walker out of the pack into a 91-second pull.
- [Maraudon Purple](wanderers-maraudon_purple.sql) gives the five walkers their own 81-second pull after the standing pack.
- [Maraudon Orange](wanderers-maraudon_orange.sql) gives the same five walkers' existing pull 81 seconds.

Each SQL header gives the route indices and the party's approach point. Enter a fresh instance with the bot party
and bind it with `.tb master party <lead> <commander>` before using `prekill`. Start and prekill count from zero.
The `until step` number counts from one and stops before that step. Check that the patrol is alive after setup.
Watch from outside aggro range and time the start for the phase you need. Record the patrol's position when its
row starts, its death in that row, and any pauses or skips with `.tb run events <lead>`. For the away attempt,
record the wait too. Restore the rows with the matching undo file after the runs stop, then reload the plan.
These are manual trials under `forever/data/plans/tries`.

The four imported guards fit the current route replay. Every patrol wait rounds up one circuit plus 10%, and
every patrol spawn matches a unit row only in its own pull. Each wait uses a plain pull with exactly the patrol's
spawn bindings. Nearby creatures of the same entry in The Deadmines and Wailing Caverns belong to other pulls.
The absent-patrol wait checks the exact bound spawns. [Wait rule](../../../../runtime/DungeonRunPolicy.h#L42967),
[spawn binding](../../../src/host/run/TbRunFacts.cpp#L3460).

## Build server checks

Run each of these once from the repository root. Each checks the current route replay, guard refusal, second
apply, exact undo, and unit rows. Then run the near and away attempts in the SQL headers and record the results.
The Python suites, C++ build, and in-game attempts are pending.

```sh
python3 forever/tools/test_wanderers_deadmines.py
python3 forever/tools/test_wanderers_shadowfang_keep.py
python3 forever/tools/test_wanderers_wailing_caverns.py
python3 forever/tools/test_wanderers_maraudon_purple.py
python3 forever/tools/test_wanderers_maraudon_orange.py
```

## Shadowfang Keep step 61

The 26 December message refers to the one-based step 61, index 60, leg 3 sequence 1. Its only unit is
spawn **20013354**, entry **2110**, at (-212.200, 2295.340, 96.013). It is a one-health Black Rat critter.
It cannot fight back or count as an enemy in the run's fight. Remove the rat-only pull and its unit row,
keeping the existing approach move at 3/2. This correction is for a separate change.
[Step unit](../../../sql/world/2026_12_25_12_tortoisebots_plan_shadowfang_keep_route_1225.sql#L466),
[spawn](../spawns-map33.tsv#L14), [critter handling](../../../src/host/run/TbRunFacts.cpp#L364),
[critter identity](../../../tools/test_run_facts.cpp#L282).

## Provenance

The local trial commits are `be71558519` (The Deadmines), `ca282c7a99` (Shadowfang Keep), `325879d20b`
(Wailing Caverns), and `6e27f887e6` (Maraudon Purple). Orange uses Purple's patrol movement data and the
[existing Orange route](../../../sql/world/2026_12_23_53_tortoisebots_plan_maraudon_orange_step504_508.sql#L1325).
