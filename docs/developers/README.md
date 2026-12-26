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
