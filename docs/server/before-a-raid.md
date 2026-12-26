---
id: server-before-a-raid
title: Before a Raid
category: server
summary: A test-server checklist for forming, preparing, recording and stopping a raid run with bots.
tags: [raids, checklist, testing]
relates_to:
  - play-dungeons-and-raids
  - play-dungeon-reference
  - server-admin-commands
  - server-run-trace
---

# Before a Raid

No raid is proven by a live run. Raid work comes after 1.0. Use this checklist as an administrator on a test server.

## 1. Server

- [ ] Use a build with the bot engine (`TORTOISEBOTS_SLICE1=ON`). Set `TortoiseBots.Enable = 1` in
  `worldserver.conf.d/tortoisebots.conf` and `AiPlayerbot.Enabled = 1` in `aiplayerbot.conf`. Restart if changing the engine
  setting. Check `engine=yes` in `.tb party <leader>`.
- [ ] Set `TortoiseBots.Raid.Enable = 1` in `tortoisebots.conf` and `AiPlayerbot.DungeonRunRaid = 1` in `aiplayerbot.conf`.
  Both default to `0`. Use `.reload config` for both raid keys and `TortoiseBots.Enable`. Check the server log for
  `config reload: run leader keys read again`. The roster should show `raid=yes` and a new run should show `group=raid`.
- [ ] `TortoiseBots.Player.MaxBots` caps `.bot add` and defaults to `4`. If adding owned bots around one player, set it to
  `19` for 20 total or `39` for 40, then use `.reload config` and count the seats with `.tb party <leader>`.
  A bot-only test formed with `.tb party` uses the raid cap of 40 including the leader.
- [ ] Set `AiPlayerbot.RunTrace.Enabled = 1` in `aiplayerbot.conf` and restart before forming the raid. Verify it in step 6.

## 2. Group

- [ ] Form the raid outside the instance with `.tb party <leader> <members...>` before binding it. Choose a raid that admits
  the planned 20 or 40 members and use bots of one faction. Check `.tb party <leader>` for the exact count, `raid=yes`,
  `online=yes` and `engine=yes` for each bot. Use `.tb engine <bot> on` for a bot without an engine.
- [ ] Bind with `.tb master party <leader> <commander>` and check `commanded=yes` for the members. Use `.tb run status all`
  to check for existing runs. In `.tb state party <leader>`, check for `lootmethod=group` or `lootmethod=nbg`.
- [ ] Pick a warrior tank, bear druid or protection paladin as the bot leader and main tank. Set roles with
  `.tb role <bot> tank` or `.tb role <bot> healer` and read them back in `.tb party <leader>`. Assign off-tanks explicitly
  so the start keeps their tank roles.
- [ ] Run `.tb layout <leader>` after binding and setting roles. Check `misplaced=0`, `focus=yes` for assigned tank healers,
  and `heals=raid` for raid healers. Confirm the leader has `mark=maintank` and each `sub` has at most five members.

## 3. Members

- [ ] Check each bot's `level` in `.tb party <leader>` against the raid's entry requirements. Use `.tb gear <bot> show`
  to check that each bot wears gear for its role. `.tb state <bot>` shows `dur` for durability.
- [ ] Use `.tb spells <bot>` to check that the bot knows the spells and ranks it needs for its role. Use `.tb snapshot <bot>`
  to check the spec and spent talents.
- [ ] Use `.tb bags <bot>` to check food, drink, potions and ammunition. For hunters, check the selected ammo and count in
  `ammo=<item>:<count>` in `.tb state <bot>` and make sure it matches the weapon. Leave at least 12 free slots per bot in the
  backpack and general-purpose bags. Count ordinary slots separately because `free` and `bagfree` include specialty slots.
  If a start reports `requirement`, use `.tb bags <bot>` to check for the named item.
- [ ] Check any needed resistance gear with `.tb gear <bot> show` (`res`) and `.tb state <bot>` (`resist`). Equip it before
  a bot-only raid. The optional swap (`TortoiseBots.RaidResistGear.Enable = 1`, `.reload config`) requires a real player in
  the raid group. See [resistance gear](../play/resist-gear.md).

## 4. Route

- [ ] Draft routes exist for Molten Core, Blackwing Lair, Onyxia's Lair, Naxxramas, Ruins of Ahn'Qiraj, Temple of Ahn'Qiraj
  and Zul'Gurub. The routes have only been checked offline. Use `.tb plan list` to find the loaded plan and its map.
- [ ] From the repository root, run `python3 forever/tools/plan_scout_all.py --raids`. Check the summary and `scout-all.tsv`
  for new or worse findings, and review known findings for the chosen route before testing.

## 5. Place

- [ ] Check entry with `.tb enter <bot> <map id>`. Look for `allowed` and `raid yes` for each bot. At a portal with an area
  trigger, use `.tb enter party <leader> map <map id>` and wait for the transfer. In `.tb state party <leader>`, match `map`
  to the plan and `inst` to the leader for every roster member. Check `outside=no`.
- [ ] Gather everyone by the main tank at a safe spot near the route start. Compare `.tb state party <leader>` with the
  roster. Require `whole=yes`, the full alive count, `dead=0`, `ghost=0` and `incombat=no`. Check `dl` for anyone still at
  the entrance. Wait for `manapct=100` on all mana users before starting.

## 6. Recording

- [ ] Take an idle timing sample with `.tb perf`. Just before the run, use `.tb trace start <run_id> party <leader>` and
  verify the recorder with `.tb trace status`.
- [ ] After the checks pass, use `.tb run start <leader> <plan>` and confirm `group=raid` and the expected `members` count.
  Save the roster and starting state, server and module revisions, settings used, and the server log for the attempt.
  Save `.tb run events <leader>` during the run and again at the end, plus the final `.tb run status <leader>`.
- [ ] At the end, use `.tb trace stop <run_id>`. Save `<run_id>.jsonl` and `<run_id>.summary.json` from
  `AiPlayerbot.RunTrace.Dir` (default `traces` under the server log directory). Check the end reason and any dropped records.

### Review boss attempts

- [ ] Run `python3 tools/raid_attempts.py TRACE [--events FILE] [--json]` with the saved party trace (plain JSONL or gzip).
  See the [trace format](run-trace.md). Use `--events` for saved run events whose time zero matches the trace. A death within one second can supply the cause and place.
  The report checks whether one time shift puts the pulls within three seconds of the matching enemy appearances in order, warns when fewer than two pulls can be compared, and stops if the pulls mismatch or the times need shifting with `--events-offset N`.
- An attempt starts when a recorded boss enters combat. Bosses fighting at the same time share an attempt, which continues through phases with adds.
- The result is KILL when all involved bosses die, WIPE when no bot lives, or RESET after ten seconds out of combat for all living bots.
- Review the duration, lowest health of each boss, roster, and mean mana percentages at the first, nearest midpoint, and last samples.
- Review the first five deaths for position, ground effect, distance to the nearest living tank, and each boss's target.
- Review each boss's time targeting a non-tank and each role's total bot-seconds in harmful ground effects between samples.
- Compare repeat attempts by lowest health and most frequent first death. The report uses numbered roles for individual bots.
- Missing evidence, including the result if recording stopped mid-fight, shows as `not recorded`. Death clues can show the last recorded attacker or a ground effect present.
- Empty, cut, or doubled traces exit with code 2 and a reason. A capped trace reports the end record's time in seconds.

## 7. Stop rules

- [ ] Stop after a second wipe at the same `step` in `.tb run events <leader>`, if `.tb state party <leader>` shows members
  left behind, or if the server slows down. Compare `.tb perf` world update timings with the idle sample and save both.
- [ ] Use `.tb run stop <leader>` and verify `state=stopped` with `.tb run status <leader>`. With `pending=yes`, release
  waits for the active fight. Record why the attempt ended before stopping the trace.
