---
id: server-run-events
title: Dungeon Run Events
category: server
summary: Read the dungeon run event ring and look up every kind, its fields, and any special help the run gave.
tags: [commands, dungeon, run-leader, diagnostics]
relates_to:
  - server-admin-commands
  - server-decision-capture
  - play-dungeon-run-leader
---

# Dungeon run events

- `.tb run events <leader>` prints the run's retained events, oldest first.
- Each `event` has a sequence number `seq`, elapsed whole seconds `t`, and a `kind` listed below.
- Pass `since=<seq>` to get rows with a higher sequence number. Use `last` from `run-end` for the next read.
- The ring holds 1024 events. `oldest` and `last` give its bounds. A gap before `oldest` means earlier rows fell out.
- Text is percent-coded. For example, `%20` is a space, `%3D` is `=`, and `%25` is `%`.
- `why` carries detail and may be empty. Long text is cut at 400 bytes before encoding and marked `trunc=yes`.
- `step` is a zero-based plan row, and `leg` is its plan leg when known. **Current** means the row when the event was recorded.
- **Plan entry** means the pull or boss row's entry, or the first of its entries. A dash means the field is omitted.
- **Normal** records expected behavior. **Look at it** can explain a delay, refusal, or unexpected result. **The run did not pass** marks a shut-door crossing that fails a proof run even if the party kept going.
- **The run helped** marks moves or combat changes a player cannot do through ordinary play. For attempts, check `why` for the result.

## Progress

- A pause while gathering before a direct step names up to three members, their distances from the lead bot, and what is holding them up. It counts any other members still holding up the step.
- If no member can be named, the pause asks the reader to report it and gives the step number.
- `.bot run status` shows the same reason without spawn IDs or coordinates.

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `start` | A run started. | Plan name and, for a player-led run or guide, its mode and commander. | Starting row | Plan entry | Normal |
| `step` | The run advanced, or recorded a row it left uncleared. | Previous row's end note or a `not-cleared` reason. Patrol steps name any unreachable, abandoned or proven respawned enemy that was left behind. | Entered row, or row left uncleared | Plan entry | Normal. Look at it if a row was left uncleared |
| `replan` | The run reloaded its plan and restarted. | Change count and restart step. | Restart row | — | Normal |
| `pause` | The run paused. | Pause code or the run's reason. A boss-door gather timeout lists the missing members, their states, and their distances and height differences when known. | Current | Plan entry | Look at it |
| `resume` | The run returned to running. | Empty. | Current | Plan entry | Normal |
| `roster` | A member left the run's roster. | Member, reason, and that the run no longer orders it. | — | — | Look at it |
| `left` | A member left the world. | Member that logged out or disconnected. | Current | Plan entry | Look at it |
| `off-map` | A living member was seen off the plan's map. | Member, map, commander status, and whether the run bound it, as known. | Current | Plan entry | Look at it |
| `too-far-leg` | The run split a long walk into shorter moves. | The new move and why the original was too far. | Current | Plan entry | Normal |
| `move-retry` | A series of move retries ended. | Retries used, limit, original command, and outcome. | Current | Plan entry | Look at it |
| `hook` | A plan row raised a Lua hook. | Hook name. | Current | Plan entry | Normal |
| `clear` | A wait-for-clear row ended with the spot clear. | Radius within which no hostile was seen. | Finished row | — | Normal |

## Pulls

- A pack clear note counts listed spawns still alive, unread or out of the pool alongside the dead, and names up to three living ones with their flat distances from the row when known. It says “others listed” when it leaves out spawns already named in the note or owned by a later row.
- When three pulls kill nothing, the skip or pause note names up to three open units with their entry, guid, position, and distances from the lead bot and from their spawn point when known.
- When a living listed spawn reads as friendly to the lead bot, the note adds in brackets what the server read about factions, reactions and unit flags.
- Pack clear and skip reasons keep full details in events. Player pause chat omits GUIDs, spawn IDs, and coordinates.

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `pull` | The executor accepted a pull or pullback order. | Empty. | Current | Plan entry | Normal |
| `repull` | A pull row with no direct spawn match was allowed to pull shared spawns. | Spawn count and the earlier owner rows. | Pull row | Plan entry | Normal |
| `pull-cancelled` | The tank cancelled a pull that needed a closer approach. | Row, target, sight and melee checks, and the limit that blocked the approach. A pack blocker includes its entry, spawn, distance and guard range. | Current | Plan entry | Look at it |
| `pull-no-answer` | A pull drew no answer before its wait ran out. | Row, target or pull location, and the wait result. A swing or shot is reported only after the game records it. | Current | Plan entry | Look at it |
| `pull-skipped` | A unit passed over after pull attempts still looked alive at clear time. | Enemy entry, cleared row, and distance. | Current | Plan entry | Look at it |
| `pull-step-cap` | The pull row reached its time limit and paused. | Pull row, seconds since the first pull, kills, and units still open. | Current | Plan entry | Look at it |
| `kill-order` | The run chose a target from the plan's kill order. | Row, focus entry and spawn, and the priority selection. | Current | Plan entry | Normal |
| `fight-end` | A fight's record closed. | Enemies sampled, health, party or pet victims, lowest party health, kills, and any step fight record. | Current | Plan entry | Normal |
| `boss-rose` | A boss stood up again before the run could count it dead. | Boss entry and that the fight continues. | Current | Plan entry | Normal |
| `clawbert-eat` | A boss began the encounter cast that eats another creature. | Boss entry `247207`, creature entry `247996`, and spell `1245095`. | Current | Plan entry | Normal |
| `los-pull-end` | A line-of-sight pull hold ended. | Reason the party left cover or stopped waiting. | Current | Plan entry | Normal. Look at it if the move was refused or the party could not reach cover |
| `respawned-pack-cleared` | A respawn the row already saw die was allowed to stay behind. | Row, spawn ID, entry, handle, respawn time, and when it was seen dead. | Current | Plan entry | Look at it |

## Compare hard fights

`python3 tools/hard_fights.py --plan PLAN EVENTS [EVENTS ...] [--below 55] [--json] [--all]`

- Each row shows its leg, sequence, comment, listed units, and each run's lowest health, fight count, kills, and extra kills.
- Pull and step events place each fight. `row?` shows the possible rows when the fight's start row is unclear.
- Skipped or uncleared packs come first with named kills. The report names a later row if it alone fits all the named kills,
  including at least one entry outside the skipped pack.
- Rows below the health limit follow, in order of mean run minimum. `again` marks two or more runs below the limit.
- The report checks row counts, legs, and recorded plan entries. Include run status for an explicit row count.
  Event files only show part of each row's content. Empty, incomplete, or repeated event files give a reason and exit 2.
- The same recording under different names counts once. The report names the first file and exits 2.
- A complete run with pull events and no fight-end events gives a warning and stays in the report.
- Text shows at most 40 lines. Use `--all` for the rest or `--json` for every row in JSON.

## Stand pulls

A stand is the point where the party gathers to pull a pack and fight it.

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `stand-pull-order` | The run sent the pullback order from the stand. | Tank and stand positions and their separation. With the sight-ahead check on, includes the walker and samples. | Current | Plan entry | Normal |
| `stand-pull-open` | Combat confirmed that the pull from the stand opened. | Tank position and distance from the stand, plus how the pull opened. | Current | Plan entry | Normal |
| `stand-pull-adopt` | The run took over a fight that reached the stand before the pullback. | Enemy entry and handle, and its distance from the lead bot. | Current | Plan entry | Normal |
| `stand-pull-adopt-far` | Every engaged enemy of the row is beyond the configured adoption distance. Logged once per fight. | Entry and distance from the stand for the nearest engaged enemy of the row. | Current | Plan entry | Normal |
| `stand-pull-fight-back` | The run set the fight point behind the stand, or kept it at the stand. | Fight point, or why the stand itself was used. | Current | Plan entry | Normal |
| `stand-pull-intercept` | The run chose where the tank would meet a pack with a keep-out rule. | Intercept point and its relation to the stand and pack. | Current | Plan entry | Normal |
| `stand-pull-away-regroup` | The party headed back to the stand to wait for the patrol. | Formation handle when known, and distance from the stand. | Current | Plan entry | Look at it |
| `stand-pull-tank-hold` | The run ordered the tank to hold at or walk back to the stand or fight point. | Order reason, point, and distance. | Current | Plan entry | Normal |
| `stand-pull-tank-wait` | The tank waited before moving to the fight point. | Member still behind and the wait reason. | Current | Plan entry | Normal |
| `stand-pull-tank-wait-end` | The tank moved to the fight point after waiting for a member. | Wait time and the member still on the stand's side. | Current | Plan entry | Normal |
| `stand-pull-tank-hold-lifted` | The run stopped holding the tank at the stand. | Attackers, a refused walk, or the limit that ended the hold. | Current | Plan entry | Look at it |
| `stand-pull-hold-released` | The run stopped enforcing the stand pull's hold after a period without damage. | Time without damage and the nearest enemy entry. | Current | Plan entry | Look at it |
| `stand-pull-member-recall` | The run ordered a member back from the pull lane. | Member, recall reason, and where it was sent. | Current | Plan entry | Normal |
| `stand-pull-ahead-blocked` | A shot was held because the patrol's predicted path would break line of sight. | Row, target, shot distance, blocked point and time, and patrol position. | Current | Plan entry | Look at it |
| `stand-pull-no-los` | The run found no clear shot from a usable place at the stand. | Target and findings from the sight and position checks. | Current | Plan entry | Look at it |
| `stand-pull-shot-los-failed` | The shot failed its line-of-sight check. | Row, target, and the cast failure. | Current | Plan entry | Look at it |
| `stand-pull-shot-abort` | The run cancelled a shot approach before combat opened. | Distance walked and the reason for cancelling. | Current | Plan entry | Look at it |
| `stand-pull-shot-recall` | The run recalled the tank before combat opened. | Distance off the stand, allowed bound, and recall reason. | Current | Plan entry | Look at it |
| `leave-later` | The run left living spawns for a later pull row. | Spawn IDs and entries, with the later row's leg and sequence. | Current | Plan entry | Normal |
| `body-pull-walk` | The tank walked out to draw enemies by proximity. | Target, point, and distance from the stand, or path length for a corner approach. | Current | Plan entry | Normal |
| `body-pull-aggro` | The walk drew an enemy into combat. | Enemy entry, handle, and distance from the lead bot. | Current | Plan entry | Normal |
| `body-pull-outsider` | An enemy from outside the row joined the pull. | Enemy entry, handle, and spawn ID. | Current | Plan entry | Look at it |
| `body-pull-join` | An unexpected outside enemy joined the body pull. | Enemy entry and handle, and distance from the fight point. | Current | Plan entry | Look at it |
| `body-pull-refused` | The tank's outbound or return walk was refused. | Direction and the executor's answer. | Current | Plan entry | Look at it |
| `body-pull-recall` | The tank was called back after the walk drew no fight. | Target, time limit, and return decision. | Current | Plan entry | Look at it |
| `body-lap-cache` | The run saved the step-off point for a patrol lap. | Patrol and the point saved for its next pass. | Current | Plan entry | Normal |
| `body-lap-arm` | The run renewed the patrol-lap watch after the previous lap ran out. | Patrol and the reason for arming again. | Current | Plan entry | Look at it |
| `body-lap-handoff` | The run transferred the patrol-lap watch to another target. | Previous and new targets, and why the watch moved. | Current | Plan entry | Normal |
| `body-lap-retire` | The run dropped the lap watch for a dead patrol target. | Which target died. | Current | Plan entry | Normal |

## Waiting and holds

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `hold` | A step hold started or ended. | `start` or `end`, rule (`fight-units`, `pack-spawns`, `wait-clear-spawns`), and units or spawns. | Held row | Plan entry | Normal |
| `gather-wait` | A regroup got more time, or a member with a pending revive teleport stopped counting against it. | Extension reason or the pending teleport note. | Current | Plan entry | Normal |
| `gather-stop` | A regroup pause stayed in place. | Why the run could not give the gather more time. | Current | Plan entry | Look at it |
| `patrol-gate-narrow` | A patrol still blocked a pull, so the run started a second wait with a smaller clearance. | Patrol entry and handle, and the new distance. | Current | Plan entry | Normal |
| `patrol-gate-second-over` | A patrol still blocked the pull after both waits. | Patrol, pack size and limit, or why an enemy cannot join. | Current | Plan entry | Look at it |
| `patrol-gate-counted` | The run included a blocking patrol in the planned pull. | Patrol, combined count, limit, and units. | Current | Plan entry | Normal |
| `post-clear-tether` | The run set a travel limit around a point after a clear. | Anchor, radius, cleared row, and what the tether covers. | Current | Plan entry | Normal |
| `post-clear-tether-end` | The travel limit after a clear ended. | Why the tether ended. | Current | Plan entry | Normal |
| `event-partner-wait` | The run waited for a second enemy to join a scripted fight. | First enemy and its held health, partner entry, and wait limit. | Current | Plan entry | Look at it |
| `event-hp` | The run sampled a living escort's health. | Escort entry and health percent. | Current | Plan entry | Normal |
| `hazard-wait` | A hostile ground effect delayed a pull. | Hazard wait and its time limit. | Current | Plan entry | Normal |
| `guard-chase-skipped` | The run skipped chasing a fleeing wait guard after the pack check gave up. | Guard entry and why the check stopped. | Current | Plan entry | Look at it |
| `runner` | The run finished tracking an enemy first seen fleeing below 30% health. | Starting health, sampled distance, time, and outcome. See the runner event notes below. | Current | Runner entry | Look at it if enemies joined |

- Outcomes are `dead`, `back` after 3 seconds of fighting without a new enemy, `fetched` when enemies join within 5 seconds and 30 yards, or `lost` after 10 seconds without a sighting. A fetch counts arrivals until 1 second passes without another qualifying enemy, up to 3 seconds from the first arrival. A runner that dies during this wait is reported as `fetched`.
- After a fetched event, a living runner must return to fighting for 3 seconds without a new enemy before another flight can be reported, unless it is lost in the meantime.
- Events include the starting guard setting, slow casts during flight or still in effect when first seen fleeing, and the number of distinct members held back. Casts during flight can count even if the enemy is immune.
- Refused slow orders before and during flight count toward the runner's total. Events also summarize rejected finish picks and the most frequent refusal reason. Spell failures without a named reason include the cast result number when available.
- Only enemies observed fleeing are reported.

## Rest

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `rest` | The party entered its rest phase. | Empty. | Current | Plan entry | Normal |
| `rest-walk-skipped` | The party left out the walk to a rest point and rested where it stood. | Rest point, row, and why it did not walk there. | Current | Plan entry | Look at it |
| `rest-walk-stop-refused` | The party began resting after five attempts to stop the tank without seeing it stop. | `tries` is the number of stop orders. | Current | Plan entry | Informational |
| `hazard-rest` | A hazard held up the rest while the run tried to move a member out. | Affected member, spell, and distance or movement detail. | Current | Plan entry | Look at it |
| `hazard-rest-end` | The hazard hold cleared or reached its limit. | Time clear or the effect and member still stuck. | Current | Plan entry | Normal or look at it if still stuck |
| `bag-clear` | Run setup destroyed an item to free bag space. | Member, item, quality, and reason. | — | — | Look at it |

## Crowd control

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `cc` | The executor accepted a crowd-control order. | The `cc` order, including the assignment. | Current | Plan entry | Normal |
| `cc-clear` | An assignment still needed cleanup after the run tried to clear it. | Assigned member and why the cleanup was deferred. | — | — | Look at it |
| `interrupt` | The run recorded an interrupt. | Interrupted target's entry, spell ID, and rotation rank when present. | Current | Plan entry | Normal |

## Doors and objects

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `open` | Open task ended or gate confirmed open. | Outcome or reason. A keyed gate opened during a walk names the door and opener. | Current | Object entry | Check failures |
| `object` | A row finished after an object state check. | Entry and observed state. | Finished row | Object or door entry | Normal |
| `item` | A wait-for-item row found the item in a member's bags. | Item ID and holder. | Finished row | Plan row's entry | Normal |
| `gossip` | An NPC conversation task ended or was cancelled. | `done`, `failed`, or `cancelled`, with task detail. | Current | Target entry | Look at it if failed or cancelled |
| `use` | A use task ended or was cancelled. | `done`, `failed`, or `cancelled`, with task detail. | Current | Target entry | Look at it if failed or cancelled |
| `buy` | A buy task ended or was cancelled. | `done`, `failed`, or `cancelled`, with task detail. | Current | Vendor entry | Look at it if failed or cancelled |
| `quest` | A quest task ended or was cancelled. | `done`, `failed`, or `cancelled`, with task detail. | Current | Target entry | Look at it if failed or cancelled |
| `loot` | A loot task ended or was cancelled. | `done`, `failed`, or `cancelled`, with task detail. | Current | Loot source entry | Look at it if failed or cancelled |
| `loot-ahead` | The run reported an attempt to collect an item needed later. | Item or corpse and the action, outcome, or reason it was left. | Current | Plan entry | Normal. Look at it if the run could not get the item |
| `ritual` | The run accepted a ritual, sent its use, or recorded the result. | Gathering or instance-event status, member, or success or failure. | Current | Object entry | Look at it if failed |
| `guide-act` | The player-tank guide tried to have a bot open an object. | Open order, refusal, or task failure. | Guide's object row | — | Look at it if refused or failed |
| `deferred-open-return` | The run turned back for a postponed open task. | Object, its row, needed item, return count, target row, and row to resume. | Current | Plan entry | Normal |
| `deferred-open-done` | A postponed open task was settled. | Object, its row, needed item, return count, and how it finished. | Current | Plan entry | Normal |
| `deferred-open-given-up` | An attempt at a postponed open ended without opening the object. | Object, its row, needed item, return count, and why it stopped. | Current | Plan entry | Look at it |
| `door-open-given-up` | The bots stopped trying to open a shut door. | Door entry, step, and reason. | Current | — | Informational |
| `door-veto` | A shut door blocked a movement action, at most once every 5 s per member. | Door entry, member, row, refused action and distance. | Current | Plan entry | Look at it |
| `door-walked-through` | The party was seen past a door that had been read as shut. | Door entry and row, plus either the crossing member and distance or the reason the run tried to pass. | Current | — or plan entry | The run did not pass |
| `gate-wait` | A wait behind a shut door was reported. The dungeon lead bot records blocked movement as `door-veto` and emits no wait expiry. | Member, door, wait time, and outcome. | Current | Plan entry | Look at it |
| `return-gate` | A door affected the choice of where to return after a wipe. | Door entry, return points, and whether the gate blocked the way. | Current | Plan entry | Look at it |

## Death and wipe

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `death` | A party member died. | Member, killer with entry and handle if known, environment or unknown cause, and death position if known. | Current | Killer's creature entry if known | Look at it |
| `wipe` | All members in the world were dead at once, with at least one present. | Empty. | Current | Plan entry | Look at it |
| `lead-dead` | The lead bot stayed dead while the party kept fighting. | How long it was dead and how many were still standing. | Current | Plan entry | Look at it |
| `lead-corpse` | The party was told to regroup at the lead bot's body. | Time since the death and the regroup detail. | Current | Plan entry | Normal |
| `lead-revive` | The party waited for a resurrection spell on the lead bot. | Resurrector if known and that the cast comes before drinks. | Current | Plan entry | Normal |
| `raise-walk` | The party walked back after a resurrection without a full wipe. | Distance and return point. | Current | Plan entry | Normal |
| `self-recover` | The run retried a failed regroup using ordinary recovery. | Retry reason and progress or limit details. | Current | Plan entry | Normal |
| `self-recover-stop` | The run left the failed regroup paused. | Self-recovery was off, the retry limit was reached, or a member was too far away. | Current | Plan entry | Look at it |
| `wipe-return-refused` | The run could not use a wipe return. | Reason, with candidate points and nearby hostiles when no clear point was found. | Current | Plan entry | Look at it |

## Help by the run

These events cover direct moves or combat changes a player cannot perform through ordinary play.
For the rows that say **Movement details**, `why` gives the bot, start and end coordinates, distance, height change, and rule or reason.

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `move-skip` | The run teleported a bot over a walk it could not make. | Movement details. The rule is `partial-stall`, `hop-cap`, or `pull-skip`. | Current | — | The run helped |
| `wipe-return` | The run teleported a bot to a return point after a wipe, or while backing off a skipped boss. | Movement details. | Current | — | The run helped |
| `rescue-teleport` | The run teleported a stranded lead bot. | Movement details. The rule is `off-floor`, `other-part`, `replay`, or `stranded`. | Current | — | The run helped |
| `portal-bring` | The run teleported a bot across a plan crossing the game has no walk for. | Movement details. | Current | — | The run helped |
| `place-unstick` | A bot cut off from the navigation paths was teleported back beside its leader. | Movement details. | Current | — | The run helped |
| `ride-place` | A bot leaving a transport was teleported to its leader. | Movement details. | Current | — | The run helped |
| `catch-up` | A bot making no headway was teleported to the player it follows. | Movement details. | Current | — | The run helped |
| `bring` | The run's bring order was accepted. | Member, distance from the lead bot when known, and any recovery reason. | Current | Plan entry | The run helped |
| `member-floor-rescue` | The run tried to teleport a member from a floor with no way back. | Member, height difference, and whether the move started or was refused. | Current | Plan entry | The run helped if moved. Look at it if refused |
| `revive-teleport` | The run considered or tried a teleport for a revived member that could not walk back. | Member, lack of progress or path refusal, and whether the teleport started or what held it back. | Current | Plan entry | The run helped if moved. Look at it if held back or refused |
| `revive` | A revive order was accepted, or the run reported a special recovery for a body or ghost. | Order, teleport or resurrection progress, or the reason the body or ghost stayed put. | Current | Plan entry | Normal for an order. The run helped for a direct move or raise. Look at it if recovery failed |
| `combat-drop` | The run forcibly cleared combat with held or unattackable enemies. | Units and why the party could not finish the fight. | Current | Plan entry | The run helped |
| `far-combat-dropped` | The run cleared a bot's combat with faraway enemies so it could return after a wipe. | Bot and the wipe-return reason. | Current | Plan entry | The run helped |

## End of the run

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `report` | The run recorded its hazard summary when reaction metrics were enabled. | Role and time longest in a harmful effect, or `none`. | Current | Plan entry | Normal |
| `done` | The run reached its end condition. | Plan result or the requested stop point. | Current, if a row remains | Plan entry | Normal |
| `stop` | The run ended early. | Stop command, time limit, or other stop reason. | Current, if a row remains | Plan entry | Look at it |
| `release` | A deferred party release finally ran. | Release reason and number of bots given end movement orders (`stay=`). | Current | — | Normal |

## Only for finding faults

| Kind | What happened | `why` | `step` | `unit` | How to read it |
| --- | --- | --- | --- | --- | --- |
| `zero-match` | Start checks found pull rows with no spawn of their own on this map. | Row indices and leg and sequence numbers, with rows owning shared spawns when known. | — | — | Look at it |
| `skip-refused` | The run refused to skip an approach walk. | Guard or limit that refused the skip. | Current | Plan entry | Look at it |
| `late-answer-dropped` | A late answer arrived for an order the run had already left behind. | Which answer was dropped and why. | Current | Plan entry | Look at it |
| `direct-across-refused` | A direct crossing was refused because a member was too far from the lead. | Member, position, landing, and path length if read. | Current | — | Look at it |
| `ledge-hold` | A movement safety check refused a move past a ledge. | Member, movement source, target entry, and refused endpoint. | Current | Target entry | Look at it |
| `chase-floor` | A chase move was refused because the destination was on the wrong floor. | Member, target entry, and the two heights. | Current | Target entry | Look at it |
| `side-room` | The run recorded its side-room handling for a cut-off member. | Member and the side-room decision. | Current | Plan entry | Look at it |
| `cloud-step` | The run recorded a move used to avoid a harmful cloud. | Member, movement choice, cloud center and radius, start and end, and margins around the nearest idle enemy. | Current | Plan entry | Look at it |
| `hazard-stuck` | A member trying to leave a hazard made too little progress. | Member, effect, what blocked the escape, and health percent. | Current | Plan entry | Look at it |
| `event-probe` | The run inspected units in a stalled scripted encounter. | Probe results for the watched units. | Current | Plan entry | Look at it |
| `target-change` | A bot changed its own target with `TortoiseBots.Run.TargetEvents = 1`. | Bot, old and new targets, selection rule, skull, tank, and explicit-order status. | Current | New target entry | Look at it |
| `order` | The run queued a bot order with `TortoiseBots.Run.TargetEvents = 1`. | Verb, bot, and target handle if present. | Current | Target entry if resolved | Look at it |
