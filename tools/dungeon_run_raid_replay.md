# Long raid replay

The replay runs 120 steps across six legs with raids of 20 and 40 members.
It covers a normal run, stragglers, individual deaths, a wipe and return from the entrance, and low healer mana.
It checks step order, pull orders, completion, retained records, and waiting time without starting a server.

From the repository root, build and run the standalone test.

```bash
g++ -std=c++17 -Wall -Wextra -I. -Iforever/src tools/test_dungeon_run_raid_long.cpp -o ./raid-replay
./raid-replay
```

Each case's `waitLimit` in [the test source](test_dungeon_run_raid_long.cpp) caps the waiting ticks per leg.
Set it to `kMeasure` and rerun to print proposed limits for both raid sizes. Measurement mode exits with a failure.
Use the larger proposal for the case and rerun to verify it.
