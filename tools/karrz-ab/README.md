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
existing `--out` file, 3 poll failure limit reached.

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
- Boss index order is not verified against the instance scripts here.

Tests (standard library only):

    python3 -m unittest tools/karrz-ab/test_karrz_ab.py
