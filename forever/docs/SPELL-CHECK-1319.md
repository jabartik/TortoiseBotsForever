# The 26 December spell check (#1319)

The measured values are from `spellcheck.log`. A periodic value is damage per application. The logged `ticks` is the
expected count, and `crits` counts direct casts. The log gives neither individual ticks nor the stats at those ticks.
The factor in each sum is inferred from the logged expectation and can include caster bonuses, target level, armour or
resistance. Example inputs show how much of a difference a part could explain.

| Spell | Expected from the spell data | Measured | Cause and single live reading where needed | Repaired where |
| --- | --- | --- | --- | --- |
| Rend (11574) | `7 × 21 × 0.9898 = 145.5`. The core adds `0.02 × melee AP` to each tick at application. At 278 AP the modeled total is 184.0 before any tick is classified as a crit. | 184.0 over two applications, **+38.5**. | **Test.** It omitted the AP share. The old crit rule may also have divided large ticks. Read the melee AP when Rend is applied. | [Scripted AP](../src/host/cmd/TbSpellCheckPure.h#L133) |
| Thunder Clap (11581) | `103 × 0.5903 = 60.8`. With the core's `0.07 × melee AP` share, `(103 + 0.07 × 702) × 0.5903 = 89.8`. | 89.8 over five noncritical hits, **+29.0**. | **Test.** It omitted the AP share. The implied physical mitigation is consistent with the logged Shield Bash, `45 × 0.5903 ≈ 26.6`. Read melee AP at the Thunder Clap hit to confirm the example. | [Scripted AP](../src/host/cmd/TbSpellCheckPure.h#L133) |
| Serpent Sting (25295) | `5 × (135 + 0.050 × 1208) × 1.25466 = 1225.8`. At 1067 mean tick AP the same sum is 1181.6. | 1181.7 over two applications, **−44.1**. | **Test.** It held AP fixed while the core reads it each tick. A full missing tick would cost about 245.2 at the logged AP. Read mean ranged AP across the ticks. | [Tick AP](../src/host/cmd/TbSpellCheck.cpp#L741) |
| Summon Hawk (1293527) | The old check used `81 × 0.6259 = 50.7`, with zero logged scaling. | 80.2 over five noncritical hits, **+29.5**. | **Server core.** A known fault of the server core. The damage difference has no established link to it. | [Names the core fault and skips](../src/host/cmd/TbSpellCheck.cpp#L530) |
| Rupture (11275) | Base 41 per tick. The old prediction was `6 × 89.57 = 537.4` after unlogged value and modifier terms. Carrying that tick value to eight ticks would give 716.5. The full-combo formula adds `0.0118 × min(combo points, 3) × melee AP` per tick before modifiers, so another 10.9 damage per tick would close the remaining 87.5 in that example. | 804.0 over two applications, **+266.6**. | **Test.** It omitted the scripted AP share and used the nominal duration without controlling combo points. Read the number of damage ticks in one full application. | [Combo points](../src/host/cmd/TbSpellCheck.cpp#L517), [aura duration](../src/host/cmd/TbSpellCheck.cpp#L619), [scripted AP](../src/host/cmd/TbSpellCheckPure.h#L133) |
| Curse of Agony (11713) | Middle tick `46 + 0.133 × 316 ≈ 88.03`. Four ticks each at half, full and 1.5 times that amount give 1056.3 before rounding. | 902.0 over two applications, **−154.3**. | **Test.** The flat crit threshold can turn four normal late ticks of 132 into 88, dropping 176. A synthetic application with one early 66 crit left in adds 22 and reproduces 902. Read the raw damage of a noncritical ninth tick. | [Stage-aware crit check](../src/host/cmd/TbSpellCheckPure.h#L195) |
| Heal (6064) | `(673.5 + 0.857 × 677) × 1.10 = 1379.1`. Applying the rank's 0.55 share to the power term gives 1091.9, with a roll range of about 1046.9–1136.9. | 1111.2 over five hits, **−267.9** against the old mean, **+19.3** against the corrected mean. | **Test.** The rank adjustment removes 287.2 from the mean. The sample fits the corrected roll range. | [Priest rank adjustment](../src/host/cmd/TbSpellCheck.cpp#L255) |
| Lesser Heal (2053) | `(169 + 0.446 × 677) × 1.10 = 518.0`. The 0.446 already includes the low spell-level penalty. Applying the rank's separate 0.10 share gives 219.1, with a roll range of about 205.1–233.1. | 230.0 over five hits, **−288.0** against the old mean, **+10.9** against the corrected mean. | **Test.** The rank adjustment removes 298.9 from the mean. The sample fits the corrected roll range. | [Priest rank adjustment](../src/host/cmd/TbSpellCheck.cpp#L255) |
| Arcane Wrath (1326082) | `(451 + 1.000 × 300) × 1.2501 = 938.8`. The core adds the truncated `max mana × calculated effect percent × coefficient` before modifiers. A bonus of 240, for example 3% of 8000, gives 1238.8. | 1238.2 over five noncritical hits, **+299.4**. | **Test.** It omitted the mana share. The implied raw bonus is about 239.5 after undoing the old factor. Read the actual mana bonus added by the script. | [Calculated mana share](../src/host/cmd/TbSpellCheck.cpp#L206) |
| Flamestrike (10216) | Direct mean `(423.8 + 0.157 × 300) × 1.24995 = 588.6`. The separate ground damage starts at `85 + 0.0305 × 300 = 94.15` per tick before modifiers. | 312.8 across 69 damage samples from 41 casts with eight crits, **−275.8** against the direct mean. | **Test.** It counted ground ticks as hits. There could be at most 33 noncritical direct hits. For example, 33 at 588.6 and 36 at 60.0 produce the logged mean. Read the mean of the noncritical direct hits alone. | [Direct hit selection](../src/host/cmd/TbSpellCheck.cpp#L722) |

The captured base and coefficient rows are in [the spell reference](../data/spell-reference.tsv). The spell IDs match
the ranks cast. Some rank labels in the snapshot are `1` even when the [client rank data](../data/spell-audit/chain-spells.csv)
shows a higher rank. The checker uses the spell ID and effect index, so the labels did not select different values.
The recorded failures are hit or application differences. There were no spell-data difference lines for these spells.
The check already measures raw healing before the missing-health cap in [TbArena.cpp](../src/host/cmd/TbArena.cpp#L1707).
It already passes the spell into the core's armour eligibility test in [TbSpellCheck.cpp](../src/host/cmd/TbSpellCheck.cpp#L297).
The pinned core excludes bleeds from armour reduction in `src/server/game/Spells/SpellMgr.cpp:3146`.

## Evidence and validation

The spell IDs and effect shapes come from the shipped spell-chain snapshot. The script formulas and core line citations
come from the local #1319 history, including `14085a3f60`, `f40b322803`, `b3191e767e` and `34fbab2086`, which records
the pin `a7675fb9b7`. Those citations are preserved here for verification against the pinned source on the build server.
The damage totals come from the supplied log.

Eight focused Python wiring tests failed before the repairs and passed afterward. The numeric fixtures use the logged
values and explicitly modeled inputs. The C++ tests, module builds and live checks are pending on the build server.
