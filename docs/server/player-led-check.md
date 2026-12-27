---
id: server-player-led-check
title: Player-led dungeon check
category: server
summary: Judge a player-led dungeon offline from a run trace, client samples, and combat events.
tags: [guide, trace, testing, dungeon]
relates_to:
  - server-run-trace
  - play-dungeons-and-raids
---

# Player-led dungeon check

Run the checker from the repository root after the dungeon. It reads recordings and prints a report.

```bash
python3 tools/playerled_verdict.py --trace first.jsonl second.jsonl.gz \
  --client client.jsonl --events combat.jsonl --plan scarlet_graveyard
```

- Start the [party trace](run-trace.md) and client recording before the first pull. Keep the client samples and combat events through the end of the run and through any wait for a raise.
- Pass successive plain or gzip traces together. The judge uses the trace from the first frame inside the dungeon and keeps later
  records through the end of the trace, including ghost run-backs. It takes the entry map from trace frames or map events
  when present, then from player samples, then from the trace header. The report gives the start time for each trace or
  the observed map if the trace never enters.
- Use `--from HH:MM:SS --to HH:MM:SS` to select a time range using the first combat timestamp's UTC offset. An end time earlier than the start is on the next day.
  An earlier `--from` still exposes missing coverage when the trace starts late inside the dungeon.
  Wipes before `--from` still count after dungeon entry, including when party members die in different samples.
  Once a player sample passes the end time, unreadable client lines do not affect the verdict.
- Pass `--openers openers.jsonl` to use the driver's enemy positions. A server sighting must be within 10 yards and 2 seconds of the recorded position to link a server boss kill to a client enemy.
- Use `--json` for a JSON report with the same verdict line in its `summary` field.
- Use `--max-gap SECONDS` to set the client gap limit from 1.5 to 10 seconds. The default is 1.5 seconds.
  The report and summary show a custom limit, and JSON records the limit in `max_gap`. The server trace uses its own gap limit.
- The report counts and skips client rows without a player sample, including chat. With no player samples, the client rules say `NOT SEEN`.

## Rules

1. **No wipe.** A wipe counts when a complete sample shows the whole party dead, even if someone died in an earlier fight.
   It also counts when every party member dies in the same fight and no living member is still fighting.
   A release or return to the entrance before the last death still counts toward that fight's single wipe.
   Zero health counts as dead even when the death flag is false.
   A member with neither health nor a death flag has unknown life status.
   A missing party member during a possible wipe leaves the wipe unconfirmed.
   A confirmed wipe fails even when other samples are missing. With gaps and no confirmed wipe, the rule says `NOT SEEN`.
   Each example gives the first recorded attacker and target, who joined, and the healer's mana when recorded.
   The report uses party roles and enemy numbers.
2. **All bosses.** The trace records a kill for every boss in the shipped plan. An unrecorded kill is `NOT SEEN` if there is a trace gap.
3. **Tank.** The tool matches the trace's tank by name. A player hit starts a measurement after four seconds with no party damage to that enemy. Passing requires at least ten measured openers, a median of at most four seconds, and a tank hit on every measured enemy. Enemies that die within five seconds are counted separately.
   An opener while the tank is dead or on a player's stay order is not counted; the report prints `tank dead: n` and `tank on stay: n`.
   A stay order starts at `stay <bot>: ok`; `free <bot>: ok`, `guard <bot>: ok`, and group follow or free lines end it, and an unclear end counts as ended.
   The measurement stops at the first of: the tank damages the enemy, the trace shows the enemy targeting the tank, or the combat log shows the enemy striking the tank.
   An enemy already on the tank at the opener counts as 0 seconds only when the target sample is at most one second old and the enemy stays on him for four seconds or the tank damages it in that time; else the clock waits for it to turn back or a hit.
   Hits of the same spell by the player count as one opener when they share a recorded cast: a hit belongs to
   the newest player cast row (`spell_start`, `spell_go` or `spell_cast_success`) of that spell at or before it.
   Without cast rows, hits join the group of that spell's first hit for one second; the window is not renewed,
   and a second hit on the same enemy by that spell starts a new group. Periodic damage never opens a new group.
   Each opener is measured by the median of its enemies' times.
   Openers on helpers rather than the party stay counted, and the report prints `on helpers, not on the party: n` beside the result.
   If combat coverage ends less than five seconds after an opener and no quick death is recorded, the check for
   that opener is `NOT SEEN`. With five seconds of coverage, an opener with no tank hit, no enemy death, and no
   later enemy event after those five seconds is counted separately as `unresolved`, outside the median and `never`.
   An unresolved opener makes the rule `NOT SEEN`. The report calls out when more than 10% are unresolved.
   The rule also returns `NOT SEEN` when the last combat record comes before the end of the selected time range.
   Skipped combat record numbers mark a gap when more than 1.5 seconds pass between records during a fight.
   The report gives one total for skipped numbers at intervals of 1.5 seconds or less.
4. **Nobody left.** A living bot more than 40 yards from the living player and moving less than one yard per second fails after more than 20 seconds, including in combat.
   A living bot is counted as `idle` after more than 20 seconds without activity or a reset.
   A client gap within the configured limit counts toward either timer when the samples at both ends support it.
   When the server trace has no record of any party member for more than six seconds, both timers start again after the
   silence and this rule says `NOT SEEN` unless there is a failure. The report lists each long silence with its start time
   and duration. For silences from 2.5 through six seconds, it prints the count and total duration.
   A bot without a position is `NOT SEEN` for that sample. Its timers restart and other bots are still checked.
   Dead bots, including bots recorded with zero health, are excluded from both checks.
   After a combat log death, movement checks resume if a later client sample and the server trace both show the bot alive.
   The healer's idle timer is held when two consecutive samples show the healer within 40 yards of the player and
   the whole party alive with each member at 90% health or higher. A dead party member, a health percentage below 90%,
   or a missing health value leaves the usual idle rules in place. Samples can label health percentages with
   `hp_pct` from 0 to 100. If a possible healer idle failure depends on `hp` values with an unknown unit,
   the rule is `NOT SEEN`.
   The timer resets for bots within 15 yards when the player is out of combat and has walked at most 15 yards since
   their last break. Small steps within three yards of where the player stopped count as a break after three seconds
   without moving farther from that spot. Once the player leaves that area, walking distance counts from that spot.
   When walking resumes, timers held by the break start at the last sample before the player moved steadily beyond three yards.
   Strolling in a circle counts as walking once the player has walked more than 15 yards without a break.
   Each idle or left-behind example says whether the player stood, how far they walked, and whether they fought
   during the reported period.
5. **Raise.** A player who stays unreleased must receive a raise offer from a bot and return to life within six minutes
   of dying. A recorded release followed by a return to life is counted separately as a `runback` when no bot raise
   followed the release. With no death that needs a raise, the rule is `NOT NEEDED`.
   A raise offer needs a sample showing the caster alive.
   Six minutes of samples showing the player dead and unreleased prove a failure even with missing combat events.
   A gap in those samples interrupts the check.
   The rule also says `NOT NEEDED` when the trace identifies every bot's class and none is a priest, paladin, shaman, or druid.

Each rule gives up to three examples with a time, role or boss entry, and reason. The final verdict is `PASS` (exit 0), `FAIL` (exit 1), or `INCOMPLETE` (exit 3). A proved failure takes precedence over missing evidence.

The check uses one-second client samples for life and movement. Bot activity includes casting a spell, landing a hit or
heal, using an item (including food and drink), or walking more than three yards from the last activity position.
A bot counts as active if its mana or health rose in the last five seconds and it is sitting or the player is on a break.
Checks and waits leave the idle timer running.
Periodic damage (`spell_periodic_damage`) counts toward the tank check as a damage event: it refreshes the
four-second wait on that enemy and can start a measurement only when it is the first damage or more than four
seconds after the last damage. It never opens a new opener group. The idle check uses direct hits and heals.
Keep recording through releases and raises. Record a release as a combat event or a client `ghost` or `released` flag.
The check accepts a raise request (`resurrect_request`) for the player or a completed Resurrection, Redemption,
Ancestral Spirit, or Rebirth cast (`spell_go`) targeting the player. Both forms require a living party bot.
A request with no recorded target is for the player. Both records for one raise count once.
A death with no verified outcome and missing release information is `NOT SEEN`.
Quick enemy deaths come from combat death events or matched server boss kills. The server trace follows visible living enemies between boss kills.
