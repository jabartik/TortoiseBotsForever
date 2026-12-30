# Pin move f065b0df79 (0.1.43) -> a7675fb9b7 (0.1.44), 2026-12-23

Old pin `f065b0df797349ac82314c88b3902a3be3a6dd1e`, new pin
`a7675fb9b7c9a8e81bc8bae207fa5f3594aa244b` ("0.1.44: core fixes since 0.1.43", on the core's `forever`
branch). The module builds against ForeverCore only; no core file is changed. The tag v0.1.44 is the same
code plus the core's own bots (PlayerbotV2, on `forever-bots`), which the module never builds with.

The range changes 59 files under `src/server` and `src/common`, and adds core SQL
(131 world files, 14 hotfix files, 1 characters file). The core binary reads the new column
`creature_classic_stats.health_multiplier_forever`, so a server takes the core SQL with the binary.
New optional core keys: `Database.ConnectTimeout` (5) and `Database.OutageTime` (300).

## 1. Call sites

| Module call site | Core change in 0.1.44 | Verdict |
|---|---|---|
| `ai/playerbot/LootObjectStack.cpp` (loot queue, "herb-like quest objects"); `ai/playerbot/strategy/actions/LootAction.cpp` (`OpenLootAction::DoLoot`, herbalism) | `GameObject::ActivateToQuest` answers true to every player for a herb or ore node (`GameObject.cpp` `IsGatheringChest`); `HasConditionalInteraction` ignores quest loot on them | **adapt**: Peacebloom and Silverleaf hold the quest item Root Sample, so every bot took them for quest objects: the queue refused them with `no-quest-items` and herbalists stopped gathering them. Both sites now ask `LootObject::NeedsQuestFromNode` (objective on the node, the node's quest, or quest loot in it), which answers the same on the older core |
| `ai/playerbot/LootObjectStack.cpp` `IsCommonWorldProp`, the non-gathering "not-for-quest" refusal | `ActivateToQuest` unchanged for objects that are not gathering nodes | unchanged |
| `forever/src/host/TbBossPlanPure.h` `kMultiFights`, `kMoreBosses`, `kRenumbered`; `TbBossPlanStore.cpp` (boss plans) | Raid stand-ins took live ids (world `2026_12_16_83`, `2026_12_17_81`, `_84`, `_86`, `2026_12_19_80`): Ravus 259905, Darlissa 259906, Del'lynar 259911, Sonya 259912, Umbrinoth 259913, Stormwraith 250071, the Wild King 250079; the Council of Thorns is four elite creatures 250082-250085; the Time-Lost Battalion is three (250081, 250080, 261790); Sylvestris and Stormwraith are one fight with alternating protection | **adapt**: the new ids are listed beside the old ones; a multi-boss fight keeps its first (old) id as the key; Sylvestris and Stormwraith are one fight. A stored plan moves at load to the key the fight looks it up by: a renumbered single boss to its new id (only on a core that has the new creature and not the old one, as for the ids in a saved custom order), a row of Stormwraith alone into the pair's; a plan already stored under the key wins. Elder Sendariel is listed in `kMoreBosses` (the new council members carry no boss mark) |
| `forever/src/host/hire/TbHireProvision.cpp`, `TbHireRaid.cpp`, `TbHireAccessPure.h` (hired companions) | World `2026_12_19_31` fills `access_requirement` for Onyxia's Lair (Drakefire Amulet), Blackwing Lair and Naxxramas (quest); `Instance.IgnoreAttunement` is 0 by default, so `Player::Satisfy` now refuses a character without them | **adapt**: a companion gets the key item and its team's quest of every entry row the hirer meets (read from the core's table); the hirer is given nothing. A raid preset for a raid the hirer cannot enter, or a hire from inside such an instance, is refused before anything is created or charged. Not covered: a composition hire from outside names no raid; a companion hired before the hirer earned an attunement must be hired again |
| `forever/src/host/TbHostAhBotPurchase.h` (guard statement, one transaction), `CMakeLists.txt` (`_LostOpenTransaction` probe) | `MySQLConnection`: a lost connection is retried for `Database.OutageTime` (300 s, was about 45 s) instead of 15 attempts; `ER_SERVER_SHUTDOWN` (1053) counts as a lost connection | unchanged: a transaction lost before `COMMIT` is still run again whole, a connection lost during `COMMIT` is still reported as a failure (the buyer stops), the guard's error 1242 still rolls back, and the guard is judged again when a rerun comes late. Prepared statements are re-prepared by the core; the module keeps none of its own |
| Module reads and writes through `CharacterDatabase` / `LoginDatabase` / `WorldDatabase` (`TbCharStore.h`, `TbBotMgr.cpp`, `TbBossPlanStore.cpp`) | same | unchanged; a synchronous call on the world thread may now wait for the whole outage (see section 2) |
| `forever/src/host/TbHostTown.cpp`, `TbAutoTrain.cpp` (training) | `HandleTrainerListOpcode` refuses a trainer list whose gossip "Train me" option would not show; `PrepareGossipMenu` adds no trainer or vendor option to a menu that has one hidden by conditions | unchanged: bots teach through `Trainer::TeachSpell`, whose skill requirements cover the known case (tailoring 125) |
| `ai/playerbot/strategy/actions/GossipHelloAction.cpp`, `triggers/RpgTriggers.cpp` | same `PrepareGossipMenu` change | unchanged |
| `ai/playerbot/PlayerbotAI.cpp`, `strategy/actions/TaxiAction.cpp`, `RpgSubActions.cpp` (`ActivateTaxiPathTo`) | a form that cancels at a flight master is removed by the core | unchanged |
| `forever/src/host/TbHostRitualFill.cpp`, `TbHostSummonFlow.cpp` | `SPELL_FAILED_NOT_HERE` for summoning in areas flagged `NoPlayerSummoning` | unchanged: a failed cast is handled as any other |
| `ai/playerbot/PlayerbotAIChat.cpp` `SayToNamedChannel` | no LocalDefense channel in areas flagged `NoLocalDefenseChannel` | unchanged |
| `CanStoreItem` / `CanStoreNewItem` probes (41 sites) | stacks already in the bags fill first, then a dedicated bag | unchanged: the module asks the core |
| Average item level (`Player::UpdateAverageItemLevel*`) | 17 slots, shirt and tabard count 0, a two-hander once | unchanged: no module caller; gear scores are the module's own |
| Durability reads (`ItemUsageValue.cpp`, `BudgetValues.cpp`, `RepairAllAction.cpp`) | cosmetic armour and no-durability items have 0 maximum durability | unchanged: "broken" already needs a maximum above 0 |
| `forever/src/host/TbHostGuildOrderFarm.cpp`, `TbHostTravelPurposes.cpp`, `run/TbRunFacts.cpp` (`IsPartOfAPool`) | pool ids are `uint32` in `GetPoolTemplate`; game-event pools also spawn on maps created later | unchanged |
| `forever/src/host/bg/TbBgQueue.cpp` | the core collects a leaving player's group bots before they leave (crash fix) | unchanged: the module walks its own lists; one comment cite updated |
| `GuidPosition`, `SmartAI` users, `Map::Respawn`, `SendPeriodicAuraLog`, `TARGET_DEST_DEST_GROUND`, `SpellMgr` corrections (Revelation) | core-side fixes | unchanged: no module call site or mirror |
| Quest objective type GAMEOBJECT (`QuestValues.cpp`, `TbQuestHelpers.h`, `TbTravelHelpers.*`) | opening a chest now gives the credit, not only a goober | unchanged: such objectives now complete |

No new core member is called, so there is no new compat header: one source tree still builds against
the older pins through `host/TbCore0143Compat.h`.

## 2. Behaviour changes that need no module edit

- **Creature melee** (`2026_12_19_70`..`_72`, `_86`, `_91`). Elite trash in dungeons hits about half
  as hard as on 0.1.43 (median x0.53), but some creatures hit harder, several bosses among them
  (Magmus x2.5, Barthilas x2.5, Omokk x2.2, Bael'Gar x2.2, Phalanx x2.1, Herod x1.9). Bots read the
  swing damage from the unit (`IncomingDamageValue`), so heal pacing follows by itself.
- **Spell damage** (`2026_12_19_20`). 209 class spell values are the live ones now, mostly lower
  (Fireball, Pyroblast, Scorch, Shadow Bolt, Immolate, Lightning Bolt, Wrath, Starfire, Moonfire,
  Smite, Aimed Shot, Shred and more). Fights with casters take longer. Seal of the Crusader no longer
  adds damage with its faster swings.
- **Rage.** A bear gets a flat 11.25 a hit (`Unit.cpp`); Windfury Totem strikes give rage.
- **Hunter pets** regenerate health faster out of combat.
- **Database outage.** The world freezes and resumes for up to `Database.OutageTime`. Afterwards one
  long world tick passes; module timers that count wall time (dungeon entry, run caps) can expire.
- **Raid health** follows the live modifier where the core knows it (`health_multiplier_forever`).
- **Fights that changed** (no module code mirrors them; plans may be affected): Blackmaw Hold's
  Unbound Spirit ritual now breaks three Profane Totems; Withermaw drops maggots all the time; Ruins
  of Lordaeron's kindling and statue waves advance when a wave dies; Onyxia has Lair Guards (267197)
  in phase 2 and longer timers; City of Dalaran's Grindle Firespark opens the barrier; Noxxion's
  spawns can be attacked; Upper Blackrock Spire bosses, Magmus, The Ravenian and Krol'dok's Toof cast
  other spells. None of these was played.
- **Hunter: Summon Hawk stays off** (`AiPlayerbot.HunterSummonHawk = 0`): 0.1.44 does not hold the
  fix, `classic_npc_hunter_hawk::Fightable` still has no in-world check.

## 3. Module estimates that do not read the core

None of them is a table of spell damage, and none was changed:

- `EstimatedGroupDpsValue::GetBasicDps` / `GetBasicGs`
  (`ai/playerbot/strategy/values/EstimatedLifetimeValue.cpp`): a damage-per-second figure by level
  (550 at 60), taken over from another code base. `CastTimeMultiplier` puts off a cast the target
  will not live to see, and `DpsTargetValue` ranks targets by it. With weaker caster damage it may
  overstate more than before; not measured.
- `kBigDotTickDamage = 150` (`ai/playerbot/policy/heal/DispelTargetPolicy.h`): the tick that counts
  as a big damage-over-time effect for dispel priority.
- Gear scores and weights come from item levels and stats, healing sizes from the core's own spell
  values (`GenericSpellActions.cpp`), threat from the core's threat lists, and
  `forever/data/combat/school-nukes.csv` names spells without damage values.

## 4. Cites and PORT-PLAN rule 3

`forever/tools/check_core_cites.py --old f065b0df79 --new a7675fb9b7 --docs --apply` moved the cite lines
into changed core files. By hand: `TbBgQueue.cpp` now cites `BattleGroundHandler.cpp:594-601`; the
four ambiguous `Main.cpp` cites in `PORT-PLAN.md` belong to older re-check blocks and stay. PORT-PLAN
rule 3 has a a7675fb9b7 block. `event-boss-stands.md` and `low-plan-events.md` name the new pin (the
core files they cite did not change).

## 5. Core patches

None: `tools/live-build` carries no ForeverCore patch.

## 6. Data

- `forever/data/forever-instances.csv` and `FOREVER-INSTANCES.md` (`forever_instances.py`): Hyjal
  Summit has 22 encounter creatures (was 16) and Barrow Deeps 11 (was 10), with the live ids and core
  scripts instead of SmartAI stand-ins; Ruins of Lordaeron's note column reads `INFERRED`.
- `forever/data/plans/spawns-map*.tsv` have no generator (they are database reads); the differences
  come from the core's new SQL, matched against every list:
  - map 2970: the seven Drowned Spirit spawns (263229) are gone, 266 -> 259 creatures;
  - map 230: six creatures (guids 48186005-48186010, four of them Anvilrage Patrols 222525) and the
    door 441893 (48186011) are new;
  - map 2994: Ca'zass (48186004) stands at z 17.36, was 18.7.
  No listed patrol path, pool or other spawn changed.
- `forever/tools/plan_clearance.py` `MAP_OPTIONS[230]` keeps the new high-guid patrols and leaves the two travellers out, for
  every caller. The Blackrock Depths round 3 and 4 ceilings are counted without the patrols (historic snapshots). Two checks of
  the final plans are expected to fail until the 0.1.44 rows are in: `test_blackrock_depths_final_plan_clears_the_new_patrols`
  and `test_drowned_city_final_plan_pulls_no_summoned_spirit` (`test_plan_clearance.py`), each marked on its own;
  the change with the rows removes the marks.
- The plan rows that name the removed spawns, and Blackrock Depths' new patrols, are a separate change.
- `data/boss/boss_abilities.csv` and the clearance pins are not generated from ForeverCore; unchanged.
