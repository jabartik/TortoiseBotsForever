---
id: developers
title: Developer Documentation
category: developers
summary: Architecture, strategy engine internals, host API boundary, donor lineage, and development guides.
tags: [developer, architecture, host-api, internals]
---

# Developer Documentation

Technical documentation, architecture invariants, strategy engine details, host integration seams, and contributor resources for the TortoiseBots module.

## Core Documentation

| Document | Topic |
| :--- | :--- |
| [Architecture & Invariants](architecture.md) | Module boundaries, core isolation invariants, bot sessions, and world-thread rules. |
| [Guild Supply Chain](guild-supply.md) | Supply ladder, guild bank withdrawals, needitems recovery, and sub-orders between guild bots. |
| [Strategy Engine](strategy-engine.md) | Autonomous decision loop, triggers, actions, multipliers, and tick scheduling. |
| [Bot Mechanics & Internals](bot-mechanics.md) | Deep bot mechanics, targeting rules, threat handling, and internal technical edge cases. |
| [Donor Hierarchy & Lineage](donor-hierarchy.md) | Codebase lineage, porting priorities, and behavior harvesting principles. |
| [Host API & Integration Boundary](host-api.md) | Script hooks, bot-session lifecycle, the addon/chat entry points, and host services. |
| [Licensing Audit & Provenance](licensing-audit.md) | Donor licensing verification, compatibility with the core's licence, and release gates. |
| [Merging CHANGELOG & Generated Files](merge-generated-files.md) | The merge=union and merge=tbf-regen attributes, the one-time setup, and the regenerate-after-merge step. |
| [Reference data](data/README.md) | Capability and donor tables used for auditing the build. |

## Contribution Guidelines & Tools

- [Contributing Guidelines](../../CONTRIBUTING.md): Workflow, branching conventions, and submission requirements.
- [Agentic Guidelines](../../AGENTIC_GUIDELINES.md): Workflow for contributions made with an agent.
- [Project Invariants](../../AGENTS.md): Coding rules, validation expectations, and donor lookup rules.
- [Building and Installing](../server/install.md): Linux and Windows builds at the pinned core commit.
- [Hire Gear Generator](../../tools/hire_gear/README.md): Offline Turtle gear selection, the source for mapped Forever tiers.
- [Gear Enchants Generator](../../tools/hire_gear/enchants/README.md): Tier-scaled enchantment generator tools.
- [Observability Daemon](../../tools/observability/README.md): Telemetry pipeline, Prometheus metrics, and live monitoring.

## Dungeon policy test

- Step 5 of [verify_all.sh](../../tools/verify_all.sh) generates temporary C++ parts and keeps the original test source intact.
- Tests that refer to each other share a part. Keep case rows unconditional so each can be checked against the linked case list.
- Compiler diagnostics and failed assertions use the original source lines. Generated parts suppress unused-function warnings for shared helpers.
- The parts compile with one shared GCC precompiled header and one job per 3 GiB available, up to two jobs and 6 GiB by default.
- Set `TB_DUNGEON_RUN_MAX_COMPILE_JOBS` from 1 to 8 to adjust the budget. Available memory, cores and `--jobs` still limit the count.
- Set `TB_DUNGEON_RUN_LOCK_WAIT_SECONDS` to a positive integer to override the 45-minute build lock wait limit.
- Dungeon policy builds under the same user wait for each other before checking available memory.
- The linked test still accepts --list, --times and --shard i/n. The Python runner checks four shards and prints the total case count.
- Split errors and compiler failures, including exit 137, fail step 5. Set `TB_DUNGEON_RUN_ONE_PIECE=1` for the original build, which also runs below 6 GiB available memory.

On the build server, run the focused Python checks (including the small C++ fixture) and build and run the full dungeon test in both modes.
Use the repository root and a fresh writable build folder for each build.

~~~sh
python3 -m unittest tools.test_build_dungeon_run_policy tools.test_dungeon_run_policy_shards
python3 tools/build_dungeon_run_policy.py "$build_dir/test_dungeon_run_policy"
python3 tools/run_dungeon_run_policy.py "$build_dir/test_dungeon_run_policy" \
    --expected-cases "$build_dir/test_dungeon_run_policy.cases.json"
~~~

For the comparison, run only the builder on the same revision in two fresh, otherwise idle cgroup v2 scopes with the same limits.
Use the normal environment for the split build and set TB_DUNGEON_RUN_ONE_PIECE=1 for the single-file build.
Check the printed part count to confirm which build ran.
Prefix each builder command with /usr/bin/time -f '%e seconds' and read memory.peak from its cgroup before the scope exits.
Record elapsed seconds and peak bytes for each build, then check that both binaries list and run all 2,731 cases on the reviewed revision.
The cgroup peak includes all concurrent compiler processes. Use a separate split build with `memory.max` set to 6 GiB to test a hard ceiling.

## Offline plan checks

- The tools runner lists successful zero-check files with a skip reason at the end and fails zero-check files without one.
- The tools runner executes the full plan test as a script and compares the replay helpers against the originals in a separate test.
- The clearance test runs the command line on a plan with errors and checks that it exits with status 1.
- Run `python3 forever/tools/plan_raid_report.py --out DIR` for one Markdown report per shipped raid.
- Use `--plan NAME [NAME ...]` or repeat `--plan` to select shipped plans, including dungeons.
- Each report lists which checks ran and up to 15 places to review, starting with hits immediately before boss steps.
- Each leg lists separate counts for hits and infos, plus the number of known hits. Warnings are outside these counts.
- It summarizes rest points, pull reach and boss proximity, and counts new hits against `scout-known.tsv`.
- The report cannot verify line of sight, terrain height or scripted behavior.
- The [plan guide](../play/dungeon-run-leader.md#plans-on-the-server) lists the individual scout, rest and pull checks.

## Publishing a release

Run `python3 tools/check_player_defaults.py --release` before publishing to check for undecided player defaults.
Run the matching manual release job on `main` (`release-patch`, `release-minor`, or `release-major`).
The shared GitLab workflow handles the tag and release. Use that workflow to publish the downloads for a version
such as `v1.0.0`. Pushing a tag by itself only marks the source revision.

The release job in [GitLab CI](../../.gitlab-ci.yml) checks the dashboard source, builds both programs and writes
their SHA-256 checksums. After the job finishes, verify these three downloads open under
`/-/releases/<tag>/downloads/` and under `/-/releases/permalink/latest/downloads/` when this is the latest release.

- `tortoise-observability-linux-amd64`
- `tortoise-observability-windows-amd64.exe`
- `tortoise-observability-sha256.txt`

From the folder with the three files, run `sha256sum -c tortoise-observability-sha256.txt`. The release also carries
`core-commit.txt` with the ForeverCore commit used for the release.

Until publishing finishes, CMake's default latest-release URL can serve the previous release or return a missing file.
CMake continues if the download fails and prints the URL that failed. Run configure again once the files are available.
To test a specific release, use a fresh build folder and set `TORTOISEBOTS_DASHBOARD_RELEASE_URL` to that release's
downloads URL. See [Dashboard installation](../server/install.md#dashboard-program-and-map-art).
