# Karrz A/B dungeon sampler and scorer

Two scripts that score the same dungeon run the same way on both sides of the
Karrz-vs-ours comparison.

- `sampler.py` polls a worldserver every `--interval` seconds over SOAP and
  writes one CSV row per sample: time, each party member's position,
  alive/dead and in-combat state, and every boss's alive state. The same
  script drives both sides; only the position/combat command differs
  (`.tb where` on side A, `.playerbot inspect` on side B). Boss state uses the
  core `.instance getbossstate` command on both sides.
- `score.py` reads one or more sampler CSVs and reports clear time, bosses per
  minute, deaths, wipes, pauses and the stop flag (10 min without progress).

Run the sampler first so the start time is captured, then the dungeon run:

    python3 tools/karrz-ab/sampler.py --side a --dungeon rfc --out run-a-rfc-1.csv \
        --members Atank,Ahealer,Amage,Arogue,Ahunter --tank Atank --config /path/to/soap.json
    python3 tools/karrz-ab/score.py --csv run-a-rfc-1.csv --dungeon rfc [--json out.json]

Stop the sampler when the run ends (Ctrl-C), then score the CSV. Each run needs
its own `--out` file: the sampler refuses an existing file. Only `https://`
endpoints, or `http://` on loopback, are accepted. Exit codes for the sampler: 0 finished, 2 bad arguments, config or an
existing `--out` file, 3 required-poll failure limit reached.

Credentials are never printed, written or taken from the command line. They come only from:

- `--config` (a JSON file with `soap_url`, `soap_user`, `soap_password`),
  or the `TORTUGE_AB_SOAP_CONFIG` environment variable pointing to such a file;
- the environment variables `SOAP_URL`, `SOAP_USER`, `SOAP_PASSWORD`;
- `--soap-user-file` and `--soap-pass-file`, which hold the user and password
  as plain text.

Keep credential files out of the repository and out of logs.

Comparability caveats:

- "Alive" means hp > 0. A released ghost may still report health, so death and
  wipe semantics can differ between the two systems.
- WC's last boss only appears after the Naralex event.
- The 10-minute stop flag is only a flag. Any in-combat sample or one failed tank
  poll cancels it, so both sides must be stopped by the same rule.
- The extended catalogue uses explicit GetBossState indices verified against the pinned Classic
  core. These are not legacy GetData event slots or DungeonEncounter DBC identifiers.
  Side B must expose the same Classic encounter-index contract; its live compatibility
  has not been exercised by these offline fixtures.

`tools/verify_all.sh` runs these offline tests with the other Python checks. To run just this suite:

    python3 forever/tools/run_tools_tests.py --dir tools/karrz-ab

## Extended dungeon catalogue

`dungeon_catalog.py` adds 13 keys. The sampler polls required bosses in plan order,
then the optional observations. Both sides send the **explicit** encounter index to
`.instance getbossstate`; using the position in a reordered list would poll the wrong
boss. Optional observations get normal `<label>_alive` CSV fields. An unavailable or failed
optional poll records `-1` and emits an optional-observation warning; it does not
increment the consecutive-failed-sample counter. Member and required-boss failures
still count toward `--max-errors`. A sample with only optional failures resets that
counter, so unscored observations cannot terminate an otherwise healthy capture.

| Key | Map | Final label (metadata) |
|---|---:|---|
| uldaman | 70 | Archaedas |
| zf | 209 | Ukorz |
| mara_orange | 349 | Theradras |
| mara_purple | 349 | Theradras |
| st | 109 | Eranikus |
| brd | 230 | Thaurissan |
| lbrs | 229 | Wyrmthalak |
| strat_live | 329 | Willey |
| strat_ud | 329 | Rivendare |
| scholo | 289 | Gandling |
| dm_east | 429 | Alzzin |
| dm_west | 429 | Tortheldrin |
| dm_north | 429 | Gordok |

The catalogue's `(label, encounter_index)` pairs record route order in `bosses` and
unscored observations in `optional`. The original RFC/WC/SFK creature/DBC tuples remain
unchanged; `sampler.DUNGEONS[*].encounter_ids` is the common authoritative polling map.

`final` and `optional` are data, not new scoring rules or sampler stop conditions.
**score.py is unchanged:** it requires transitions for every required `bosses` entry,
uses the last required death for clear time, and ignores optional columns. A final-label
death alone is not a clear. RFC/WC/SFK commands, column order and scoring are retained.
The sampler still ends at its duration/error limit or interruption, not a boss flag.

Provenance: the Timmy, Celebras and Gizrul requirements come from the plan work
on `fix/dungeon-plan-events`. The v2 dungeon entry list was reconciled with the
reviewed high `9f3b8a8f5` and low `a985e5e` changes. Compared with the original v2 list:

- Orange Mara adds Celebras after Razorlash; Vyletongue remains optional.
- LBRS adds Gizrul after Halycon.
- Live Stratholme adds Timmy before Galford. Balnazzar stays before Willey;
  Willey remains the final route label.
- Undead Stratholme adds Ramstein before Rivendare.
- Scholomance adds Gandling after Alexei and makes Gandling the final label.
- BRD adds Plugger then Phalanx after Fineous, and Seven after Flamelash.
  Ring of Law remains optional.

IDs match `*ENC_*` enum values in the Classic instance scripts at core
`909a69a07dc19bec30bbe5729f566aee2a34fe3f`, the module's pinned core. The plan fixes
are catalogue provenance, not silently applied migrations: ensure both test sides
use the agreed required list before comparing runs. Mara/Stratholme share maps
across wings; a map ID does not identify which route was run. Choose the matching
key explicitly.

### Optional-poll timing limitation

There is **no total optional-poll time cap per sample**. Optional commands run
sequentially after required commands, using the existing transport's default
20-second timeout for each request. That timeout is not a strict aggregate
wall-clock deadline (a response body can involve multiple socket reads).
`--interval` is a target cadence: the sampler sleeps only when polling finishes
within it. `--max-minutes` is checked between samples, so an in-flight sample can
finish after that duration. Optional failures are nonfatal, but they can still
delay the CSV row and the next required sample.

For example, DM North has two optional observations. If each takes 20 seconds,
they alone add 40 seconds to a sample, even with `--interval 1`. The dev BRD
baseline has 11 optional observations, so repeated per-request delays can be
much longer. The fake-clock regression exercises the real main loop with the
DM North example: one row is retained at 40 seconds despite a 6.6-second run
duration. This documents existing behavior; it does not introduce a timeout cap
or establish a 40-second maximum. Account for this when selecting cadence and
comparing capture timing on both sides.

The tests use fake transports only, including non-contiguous/reordered IDs, unknown
replies, optional CSV fields and unchanged clear-time semantics. They do not start
any server, access credentials, or prove live encounter-state persistence.

## Opt-in dev-plan baseline

The existing dungeon keys still use the reviewed-fix requirements above. For the
first baseline against **dev `d06c5c5cfa45706e318497aeafccaac86536b860`**, choose one
of these explicit aliases with `--dungeon` in **both** sampler and scorer:

| Baseline key | Required count | Remain recorded, now optional | Final label |
|---|---:|---|---|
| `mara_orange_dev` | 6 | Celebras | Theradras |
| `brd_dev` | 10 | Plugger, Phalanx, Seven | Thaurissan |
| `lbrs_dev` | 7 | Gizrul | Wyrmthalak |
| `strat_live_dev` | 3 | Timmy | Willey |
| `strat_ud_dev` | 5 | Ramstein | Rivendare |
| `scholo_dev` | 10 | Gandling | Alexei |

These are frozen baseline lists, not an automatic promise to track future dev
changes. Every omitted requirement remains an optional CSV observation with the
same core encounter index. The original optional observations remain too. The
baseline choice changes the required set only; scoring formulas, final-label
semantics and optional-error handling remain unchanged. No routes or migrations
are installed by selecting an alias. Ramstein being optional in the old explicit
plan list does not remove his actual core prerequisite for Baron access.

Example (only run when the game test itself is authorized):

```
python3 tools/karrz-ab/sampler.py --side a --dungeon scholo_dev \
    --out run-a-scholo-dev-1.csv --members Atank,Ahealer,Amage,Arogue,Ahunter \
    --tank Atank --tag dev-d06c5c5cf --config /path/to/soap.json
python3 tools/karrz-ab/score.py --csv run-a-scholo-dev-1.csv --dungeon scholo_dev
```

Use the same alias and core encounter contract on side B. Keep the key/revision
in the capture filename/tag and review record: CSV map/column sets do not select
a baseline automatically. Scoring a baseline capture under `scholo` instead of
`scholo_dev` deliberately retains the Gandling requirement and may report no clear.
The result's `dungeon` key records the alias selected for scoring. Other routes
retain their existing keys; no baseline aliases are needed for them.
