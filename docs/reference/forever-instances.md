---
id: reference-forever-instances
title: WoW Forever Instances (Generated)
category: reference
summary: Generated table of the Forever instances the bots can enter, with their bosses, spawns, entrance kind and verdict.
tags: [instances, dungeons, generated, bosses]
---

# WoW Forever instances (generated)

The systems the bots' dungeon run needs before they can be sent into one of the WoW Forever instances: the map, the
instance script, how many bosses the core's encounter table has, where each boss spawns, how players get in, whether
the map's path data is on the test server, and whether a dungeon plan exists.

The table itself is generated and lives with the data it describes:
[`forever/docs/FOREVER-INSTANCES.md`](../../forever/docs/FOREVER-INSTANCES.md). Its machine-readable twin is
`forever/data/forever-instances.csv`.

## How it is made

`forever/tools/forever_instances.py` reads the core checkout pinned in `forever/PINNED_CORE`: the instance scripts
under `src/server/scripts/Custom/Classic/instances`, and the SQL under `sql/custom/world`. It combines these with the
module's plans, boss data, map list and live results. Run this from the module root and set `--core` to the path to
your pinned ForeverCore checkout:

```sh
python3 forever/tools/forever_instances.py --core "../ForeverCore" \
    --bosses forever/data/aotc/new-forever-bosses.csv \
    --mmaps-list forever/data/forever-instances/mmaps-7509ecbf.txt \
    --out forever/data/forever-instances.csv --md forever/docs/FOREVER-INSTANCES.md
```

`--check` exits 1 when a committed output is stale. The run refuses a checkout whose `HEAD` is not the pin and one
whose commit does not carry the instance scripts, core SQL or base schema (`sql/base/dev/world_database.sql`, the column
order a statement without a column list is read through); `--core` may be any path inside the checkout. Those three
inputs are read from the pinned commit, not from the working directory, so an uncommitted, untracked or ignored file
cannot change the table. The tool reports tracked changes and untracked files under those paths. It reads an imported
world dump (`--tdb`) first as a baseline, so a spawn or an entrance a core migration deletes stays deleted. The
entrance tables are replayed in file
order by primary key, so a teleport, trigger or safe location a later migration deletes, replaces or updates is read the
way the core ends up with it. A WHERE clause on an entrance table that the replay cannot evaluate (a subquery, a
function call, a column it does not keep) stops the run with the migration's file name instead of leaving a row in
place on a guess.

## How to read a verdict

- `no`: the bots cannot run the instance yet. A dungeon plan is missing, the bots' enter command cannot use the
  entrance, or the map has no path data.
- `untested`: every listed prerequisite is there, but the latest recorded live result is missing or did not pass.
- `yes`: every listed prerequisite is there and the latest live result in
  `forever/data/forever-instances/live.csv` (`map,date,result,report`) is a clear.

The vanilla 1.12 dungeons belong to the dungeon-plan work tracked as #159 and are not in the table. A Legacy raid
the pinned core does not carry yet (no map, script or `instance_template` row) is listed with `present` `no`.
