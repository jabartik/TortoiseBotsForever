---
id: server-test-scenarios
title: Server test scenarios
category: server
summary: Run a shared dummy bench or a dungeon leg without a game client and check the results.
tags: [testing, scenarios, console]
relates_to:
  - server-admin-commands
  - server-run-trace
---

# Server test scenarios

```sh
python3 tools/server_scenarios.py --scenarios forever/data/scenarios-example.json \
  --send './send-command --console' --log Server.log --out scenario-results
```

- Run the script on demand or from a nightly job. Add `--only NAME` to select one scenario by its exact name.
- The script starts your command program once per command without a shell, writes one UTF-8 line to stdin, and reads the server reply from stdout. Return the command's reply records with their begin and end lines, and exit zero when the exchange succeeds. Each call has a timeout.
- The input is a JSON array. Each entry needs `name`, `bots`, `setup`, `kind`, `max_seconds`, and `checks`.
- Use distinct names of online bots. For the dummy group, use free, ungrouped bots. For a dungeon run, place the named party together in a fresh instance near the starting step, with the tank leading and at least 12 free bag slots per member.
- `setup` is an ordered list of single `.tb gearup`, `.tb party`, `.tb role`, or `.tb tele` commands. Run and arena commands are sent by the script. If setup starts an asynchronous action, have the command program wait for it to settle before returning the reply.
- For `dummy`, set `seconds` to 10–600. In `checks`, map each bot to a role with `roles` and give each role a total damage threshold with `min_damage`. Every bot needs a `[BENCH] result` and the death count must be zero.
- For dummy results, give `--log` the file receiving the bench records. The script starts at the file's end before sending the bench command. Without `--log`, the command program must return the queue reply and the complete bench records on stdout.
- For `run`, set `leader`, `plan`, `from` (`step N` or `leg NAME`), and `until` (`boss`, `step N`, or `leg NAME`). The run ends before the `until` step. Set the upper limits for `wipes`, `pauses`, and `deaths` in `checks`. The final status must be `done` with no `why` field.
- The script polls run status every 15 seconds and makes a final check at the time limit if the run is still active. It sends stop for the run it confirmed starting, including on Ctrl-C. The server's confirmation that an observed finished run has already ended satisfies cleanup. The script reads events after cleanup on an uninterrupted run.
- After a lost or damaged start reply, the scenario is invalid and reports whether it stopped a recent active run for the same leader and plan,
  and after a lost or damaged status reply, the script retries once after 15 seconds if time remains.
- The arena returns the bots when the bench ends. If the bench exceeds `max_seconds`, the script waits for its end within the allotted bench and staging time and fails the time check. Missing completion evidence makes the scenario invalid.
- The script prints one line per check and `SCENARIO <name> PASS|FAIL|INVALID`. It writes `summary.json` to `--out`, which defaults to the current directory. Exit codes are `0` for all passed, `1` for a failed check, and `3` for an invalid scenario, including refusals, unknown replies, a failed command program, or interruption.

The [example file](../../forever/data/scenarios-example.json) has a shared dummy bench and the first leg of Ragefire Chasm. Replace its invented bot names with the bots prepared for the test. See [Admin commands](admin-commands.md) for the command permissions.
