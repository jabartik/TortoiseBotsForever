# Pin move a7675fb9b7 (0.1.44) -> d4a7d78362 (0.1.45), 2026-12-29

Old pin `a7675fb9b7c9a8e81bc8bae207fa5f3594aa244b`, new pin `d4a7d7836248265d9b32bce71543a295c073b12a`
("0.1.45: core fixes since 0.1.44", on the core's `forever` branch). The range changes 282 files under `src/server`
and `src/common` and adds core SQL, so a server takes the core SQL with the binary. No core file is changed by the module.

## 1. Call sites

| Module call site | Core change in 0.1.45 | Verdict |
|---|---|---|
| `RogueTriggers.cpp`, `RogueTriggers.h`, `ShamanWeaponUpkeepAction.cpp`, `SpellCastUsefulValue.cpp`, `ItemForSpellValue.cpp`, `BuffAction.cpp` | Rogue poisons and shaman imbues (`SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY_2`) sit in `IMBUE_ENCHANTMENT_SLOT` (8) instead of `TEMP_ENCHANTMENT_SLOT` (1) | **adapt**: on the old slot a poison or imbue is never seen and is applied again and again. The checks read the imbue slot; checks that start from a spell ask `TbWeaponBuffSlot.h` |
| `TbHybrid.cpp` (`imbue=`), `TbSnapshot.cpp` (`temp=`) | same | **adapt**: the imbue is shown, else the stone or oil |
| `ImbueAction.cpp`, `MimicConsumableAction.cpp`, `TbRaidConsumables.cpp`, `TbHostFishing.cpp` | stones, oils and lures stay in `TEMP_ENCHANTMENT_SLOT` | unchanged; a poisoned weapon can now also take a stone |
| `TbSpellCheck.cpp` `DataCoefficient` | `ClassicSpellValue::BonusCoefficientWithLevelPenalty` is gone; `BonusCoefficientOr` takes its place, without the low-level penalty | **adapt**: the spell check calls the new function, as the core does |
| `TbRunTasks.cpp` `SetLootMethodForParty` | `HandleSetLootMethodOpcode` takes only free for all, master loot and group loot with shared boss loot on | unchanged: the method is read back and a refused one is answered as failed |
| `GetSellPrice()` / `GetBuyPrice()` users | prices are worked out per item level at load, as the vendor pays and asks | unchanged: the same calls now give the vendor's price |
| `TbDeathHelpers.h` (release in a dungeon) | players run back as ghosts; bots still revive at the graveyard | unchanged |
| `CombatStop`, `EndAll*Combat`, threat filters | the filter is a `std::function` | unchanged |

`TbWeaponBuffSlot.h` uses `IMBUE_ENCHANTMENT_SLOT`, so the module no longer builds against cores older than 0.1.45.

## 2. Not covered: dungeon plans

The core SQL moves, adds and removes dungeon creatures. The `forever/data/plans/spawns-map*.tsv` lists were not
refreshed and no dungeon was run on 0.1.45. Listed spawns whose guid a creature `UPDATE` or `DELETE` in the new SQL names:

| Map | Listed | Updated | Deleted |
|---|---|---|---|
| 43 Wailing Caverns | 455 | 187 | 1 |
| 90 Gnomeregan | 555 | 157 | 0 |
| 48 Blackfathom Deeps | 308 | 153 | 0 |
| 36 The Deadmines | 284 | 114 | 3 |
| 34 The Stockade | 111 | 91 | 0 |
| 3039 Krol'dok Stronghold | 147 | 81 | 62 |
| 389 Ragefire Chasm | 148 | 29 | 1 |
| 2999 Ruins of Lordaeron | 303 | 0 | 7 |
| 533 Naxxramas | 1538 | 0 | 6 |
| 509 Ruins of Ahn'Qiraj | 332 | 0 | 4 |

The counts come from a text search of the SQL, not from a database: an update may change something other than the
position, and statements that select creatures by entry are not counted. The proofs in `docs/play/dungeons` are from 0.1.44.

## 3. Cites

`forever/tools/check_core_cites.py --old a7675fb9b7 --new d4a7d78362 --apply` moved the cite lines into changed core
files. The edited ranges and the `Main.cpp` cites were set by hand; cites marked `Turtle` were left alone.

`data/boss/boss_abilities.csv`: the Shaper's Terrace cites moved by five lines, the timers are the same. The core also
gave the Krol'dok Stronghold bosses new timers from live pulls (Knockdown, Strike, Rending Whirl, Shadow Bolt Volley,
Convert, Demoralizing Shout, Thunderclap) and Overlord Mugg a new fight order; those rows still hold the older values.
