# README audit

The audit used the module code, shipped templates and documentation in this worktree.
The dungeon count records existing run evidence from the reference.

## Changes

| Where | Old | New | Proof |
| :--- | :--- | :--- | :--- |
| `README.md:31` | All gear and gold are earned. | Bots can equip loot upgrades, and new pool bots can start with a gear kit. | `docs/play/features.md:180`, `docs/play/features.md:187` |
| `README.md:32` | Every order overrides all automation. | Players give direct party orders through chat or the addon. | `docs/play/features.md:87`, `docs/play/features.md:98` |
| `README.md:39` | Highlights omitted hiring. | Temporary hires are available from recruiters. Hiring elsewhere is off by default. | `docs/play/features.md:71–72`, `forever/conf/aiplayerbot.conf.dist:1421`, `forever/conf/aiplayerbot.conf.dist:1436` |
| `README.md:43` | Combat summary bundled specs, role and talent builds. | All nine classes have rotations. Talents determine the role. | `docs/play/features.md:106` |
| `README.md:45` | Dungeons and raids shared an unqualified run and recovery claim. | Party combat and the stored dungeon route command are described separately from raid limits. | `docs/play/features.md:121–126`, `docs/play/known-limitations.md:69` |
| `README.md:49` | Guild bots farm or craft for the guild. | Players can order eligible guild bots to farm or craft for the bank. Buy orders are off by default. | `docs/play/features.md:196`, `docs/play/guild-orders.md:18–30` |
| `README.md:51` | Free bots sell their loot. | Free bots list their own loot. | `docs/play/features.md:207`, `forever/conf/aiplayerbot.conf.dist:1224`, `forever/conf/tortoisebots.conf.dist:535` |
| `README.md:52` | Listings are filled after a timer and searches show bot-led groups. | Five-player fill can take open roles after the 15-second default wait. Search and direct fill remain listed. | `docs/play/features.md:217–220`, `docs/world/queues.md:23–38`, `docs/world/queues.md:64–66`, `forever/conf/aiplayerbot.conf.dist:1406–1418` |
| `README.md:55` | Warsong Gulch and Arathi Basin fill was combined with dungeon listings. | Both battlegrounds get fill for player queues by default. | `docs/play/features.md:221–225`, `forever/conf/tortoisebots.conf.dist:2736`, `forever/conf/tortoisebots.conf.dist:2752` |
| `README.md:57` | Live map, roster and sheets listed without the dashboard dependency. | The feed is on by default. The dashboard program shows the map, roster and profiles. | `docs/play/features.md:234`, `docs/server/dashboard.md:79–86`, `docs/server/dashboard.md:172–175`, `docs/server/dashboard.md:235–237` |
| `README.md:60` | No dungeon count or raid proof status. | 32 `Proven` five-player rows, counting wings separately. Raid runs are off by default and have no proven clear. | `docs/play/dungeon-reference.md:21`, `docs/play/dungeon-reference.md:31–64`, `docs/play/dungeon-reference.md:71`, `forever/conf/aiplayerbot.conf.dist:17` |
| `README.md:61` | Arenas, some raid rules and custom content grouped as missing. | Arena bot fill is unavailable, some raids lack boss rules, and the client lacks the custom content. | `docs/play/known-limitations.md:27–33` |
| `README.md:72` | Described the docs index as a switchboard. | Guides by task and audience. | `docs/README.md:29`, `docs/README.md:87`, `docs/README.md:154` |
| `README.md:85` | Any module-capable checkout, with a separate branch explanation for PlayerbotV2. | Use the tested release pin and keep PlayerbotV2 off. The clone directory and conflict were already correct. | `forever/PINNED_CORE:1`, `docs/adr/0003-release-pin-and-no-playerbotv2.md:19–20`, `CMakeLists.txt:3`, `CMakeLists.txt:21–26` |
| `README.md:98` | Without the engine bots log in and lack AI. | Both build options default to off. The engine adds bot AI and player commands. | `CMakeLists.txt:16–19`, `CMakeLists.txt:40–49`, `forever/src/host/pool/TbPoolScheduler.cpp:1347–1365`, `docs/play/features.md:26` |
| `README.md:100` | Install copies the module template. Copy the engine template from source. | Install copies both templates for an engine build. Create the two live files in the directories where their readers look. | `CMakeLists.txt:323–334`, `forever/src/host/TbEngineBrain.cpp:478–488`, `docs/server/configuration.md:30–34` |
| `README.md:102` | Bots arrive without configuration. | The runtime defaults apply with the engine configured. The pool's base target remains 20. | `forever/src/host/TbEngineBrain.cpp:484–492`, `forever/src/host/pool/TbPoolScheduler.cpp:935`, `forever/conf/tortoisebots.conf.dist:10`, `forever/conf/tortoisebots.conf.dist:882`, `forever/conf/tortoisebots.conf.dist:1023`, `forever/conf/tortoisebots.conf.dist:2736` |
| `README.md:104` | Quick Build omitted dashboard install files. | Install copies the available dashboard program and generated art when present. | `CMakeLists.txt:216–218`, `CMakeLists.txt:226–232` |
| `README.md:105` | Quick Build named world SQL only. | It directs operators to steps for all three databases. | `docs/server/install.md:115–124`, `tools/module_update_preflight.py:155–176` |
| `docs/README.md:36` | Crowd-control protection linked to general toggles. | It links to marks and crowd-control protection. | `docs/play/commands/party-actions.md:159–172` |
| `docs/README.md:39`, `docs/README.md:103` | Dungeon reference described as Turtle layouts and IDs. | The index points to shipped plans, Forever IDs, boss order and run status. | `docs/play/dungeon-reference.md:17–31` |
| `docs/README.md:40`, `docs/README.md:102`, `docs/README.md:137` | No task for starting a run. Summaries emphasized admin commands. | Players can find their run command. The run leader page also covers admin commands and tables. | `docs/play/dungeons-and-raids.md:115–132`, `docs/play/dungeon-run-leader.md:20–25`, `docs/play/dungeon-run-leader.md:76` |
| `docs/README.md:75` | Fill linked first to roster and hiring. | The link goes straight to Group Finder and dungeon fill. | `docs/world/queues.md:18–32`, `docs/world/queues.md:52–66` |
| `docs/README.md:76`, `docs/README.md:101` | Farm, buy and craft listed with no default. | Farm and craft link to the order steps. Buy is off by default. | `docs/play/guild-orders.md:18–31`, `docs/play/guild-orders.md:62` |
| `docs/README.md:77` | Whisper invites read as generally available. | The invite request is off by default. | `docs/world/social.md:100`, `forever/conf/tortoisebots.conf.dist:807` |
| `docs/README.md:83` | Run trace task omitted its default. | Run tracing is off by default. | `docs/server/run-trace.md:18`, `forever/conf/aiplayerbot.conf.dist:1640` |
| `docs/README.md:84–85` | Build and contribution links opened page tops. | They land on the steps or tools. | `docs/server/install.md:32`, `docs/developers/README.md:27–33` |
| `docs/README.md:138–139` | Dense tactics summary and no resist gear default. | The rows describe positioning, raid limits and the off-by-default swap. | `docs/play/features.md:128–131`, `docs/play/resist-gear.md:66–82`, `forever/conf/tortoisebots.conf.dist:251` |
| `docs/README.md:151` | Queue summary stopped at Warsong Gulch and Arathi Basin. | It includes the off-by-default fill options. | `docs/play/features.md:221–227` |
| `forever/sql/README.md:3–20` | Three databases were described in separate places and delivery was called one row. | Copy all three folders and add one entry to each database. | `docs/server/install.md:115–124`, `tools/module_update_preflight.py:148–176` |
| `forever/sql/README.md:22–30` | All changed files were said to rerun and manual application had no database name exception here. | The updater processes in name order using its settings. Manual application uses the matching database and accounts for explicit prefixes. | `tools/module_update_preflight.py:69–75`, `tools/module_update_preflight.py:113–144`, `docs/server/install.md:129–145`, `forever/sql/world/2026_11_23_00_tortoisebots_travelnodes.sql:3`, `forever/sql/world/2026_11_24_00_tortoisebots_zonelevels.sql:7`, `forever/sql/world/2026_12_03_00_tortoisebots_new_zone_levels.sql:16` |
| `forever/sql/README.md:33–34` | Every route-replacement file was said to guard edited rows. | New guarded updates compare the rows. Older files may replace edits. | `docs/server/install.md:368–373` |

## Already correct

- Player commands and owned bots use the paths shown in `README.md:18–23` and `README.md:37–38`. See `docs/play/features.md:35–43`.
- Travel, orders, class rotation coverage and the free pool were supported as written. See `docs/play/features.md:87–98`, `docs/play/features.md:106`, `docs/play/features.md:138–141`, `docs/play/features.md:166` and `docs/world/living-world.md:124`.
- Both default battleground maps, the 15-second listing wait, the direct fill command and the dashboard's live map were already supported. The changes clarify their scope and setup.
- The build commands and population target were already correct. See `CMakeLists.txt:3–4`, `CMakeLists.txt:16`, `CMakeLists.txt:40` and `forever/conf/tortoisebots.conf.dist:1023`.
- All index paths and existing section anchors resolved on the starting tree. The task finder corrections concern where the reader finds the answer.

## Pages absent from the index

- `docs/adr/README.md`
- `docs/adr/0001-forevercore-only-module.md`
- `docs/adr/0002-core-is-read-only.md`
- `docs/adr/0003-release-pin-and-no-playerbotv2.md`
- `docs/adr/0004-tb-behaviour-forevercore-data.md`
- `docs/adr/0005-no-shaman-tanks.md`
- `docs/adr/0006-pool-login-pace.md`
- `docs/adr/0007-travel-teleports.md`
- `docs/adr/0008-living-auction-house-defaults.md`
- `docs/adr/0009-fresh-install-population.md`
- `docs/developers/merge-generated-files.md`
- `docs/play/commands/commander.md`
- `docs/play/party-chat.md`
- `docs/play/refusal-rows.md`
- `docs/reference/forever-instances.md`
- `docs/server/config-keys.md`

## Open items

- `docs/server/install.md:18–19` lists the pool as always built. The scheduler in the engine-off build does no work and refuses to start. See `forever/src/host/pool/TbPoolScheduler.cpp:1347–1365`.
- `docs/server/install.md:78` should qualify first-start population on completing setup, including the live engine config. The engine refuses a missing file and pool spawning can defer. See `forever/src/host/TbEngineBrain.cpp:484–492` and `forever/src/host/pool/TbPoolSpawn.cpp:154`.
- `docs/server/install.md:124` says every changed hash reapplies. The preflight also checks update settings and stored state. See `tools/module_update_preflight.py:113–144`.
- `docs/play/features.md:219` lists chat crews as off but shows the enabling value. The shipped value is `0`. See `forever/conf/aiplayerbot.conf.dist:341`.
- The Blackrock Depths index blurb comes from `docs/play/dungeons/blackrock-depths.md:19`. It could name the failed proof described at lines 25–27. The generated row and its source are for the player-docs pass.
- The old manual example after the migration list still says every file lacks a database prefix. The setup summary now links to the correct instructions. See `docs/server/install.md:129–145`.
- Issue ID and independent review are pending.
