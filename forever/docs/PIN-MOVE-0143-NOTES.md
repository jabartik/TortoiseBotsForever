# Pin move 23275285f8 -> 982d177914 (0.1.43), 2026-12-18

Branch `live/alcaz-core0143`, off `tbf/live/rolling-plans`. Old pin
`23275285f8e65fe69f33774242d3228e76f9ae0c` (0.1.41.2), new pin
`982d1779149e9e6d83afc728d3f39c70d25bd1c2` (0.1.43; "bots since 0.1.42.1", released with
"core fixes since 0.1.42.1"). The range is 38 commits. The module builds against ForeverCore
only; no core file is changed.

The pin later moved to `f065b0df797349ac82314c88b3902a3be3a6dd1e` (0.1.43, client 1.60.1.71542;
2026-12-22): `src/server/` is unchanged between the two pins, so the core lines cited below
still hold.

## 1. Call sites

| Module call site | Core at old pin | Core at new pin | Verdict |
|---|---|---|---|
| `ai/playerbot/strategy/actions/ImbueAction.cpp:30,163`; `ai/playerbot/strategy/rogue/RogueActions.cpp:34`; `ai/playerbot/strategy/rogue/RogueActions.h:291,307,363,599`; `ai/playerbot/strategy/values/NearestUnitsValue.h:66`; `forever/src/host/run/TbRunFacts.cpp:186` | stealth tested with `HasAuraType(SPELL_AURA_MOD_STEALTH)` (or the wrong `HasAura(SPELL_AURA_MOD_STEALTH)` spell-id overload in ImbueAction/RogueActions.h:599); `Unit::HasStealthAura()` was an alias for the aura-type check | `Unit::HasStealthAura()` reads the stealth flags (`Unit.h:1120`), set only by a **positive** `SPELL_AURA_MOD_STEALTH`; `AuraEffect::HandleModStealth` flags a positive amount only (`SpellAuraEffects.cpp:1812-1845`) | **adapt**: those "is stealthed" tests now call `HasStealthAura()`; a stealth penalty (Touch of Zanzil, Spotted) no longer counts as stealthed. `UseTrinketAction.h:19`, `GenericTriggers.h:1655`, `TbHostThievery.cpp:905,928,1308`, `TbCmdFeeds.cpp:1202` already called it |
| `runtime/policy/class/RogueSapApproachPolicy.h:73` (`SapStealthDetectRange`, used by `RogueActions.cpp:57`) | `WorldObject::CanDetectStealthOf` 30-point formula | creature branch: 1.5 yd always, else `5/6 + 5/6 yd per level`, doubled past 3 levels, clamped 0-30 (`Object.cpp:1029-1067`); player branch keeps the old formula | **same**: the policy mirror already computes the new creature formula (`5/6 + (detectSkill - stealthSkill) * yardsPerLevel / 5`, 0-30); `HasStealthAura` now makes its `ApproachAroundPack` gate accurate |
| `forever/src/host/TbArmory.cpp:65` `WeaponSkill` | `Unit::GetClassicWeaponSkill` only read the worn weapon/unarmed skill | feral forms use `SKILL_FERAL_COMBAT_CLASSIC` when known, else the level maximum (`Unit.cpp:14294-14314`) | **adapt**: feral form returns the Feral Combat skill (or level maximum) for `BASE_ATTACK`, level maximum for ranged; browse hit cap now matches the core miss roll |
| `ai/playerbot/strategy/actions/AcceptQuestAction.cpp:126`; `ai/playerbot/strategy/values/QuestValues.cpp:636` | module mirrored the old trivial test `level > questLevel + Quests.LowLevelHideDiff` (+1 at accept) | new `Player::IsQuestTrivial` (`Player.cpp:16169`): classic quests are trivial at or below `XP::GetGrayLevel(level)` (47 at 60); other quests keep `level > GetQuestLevel + LowLevelHideDiff`; `GetQuestDialogStatus` uses it (`Player.cpp:18111,18134`) | **adapt**: both call `Player::IsQuestTrivial`; the old `QuestLevelForPlayer` helper stays as the `LegacyQuestTrivialForDialog` fallback (`QuestValues.cpp:125,135`) for the old pin; `tools/test_alt_grey_quest_wiring.py:21` asserts the new call |
| `forever/src/host/TbHybrid.cpp:75` `ImbueParts` | `Item::GetEnchantmentDuration` (saved field, stale until the player saves) | `Player::GetEnchantmentTimeLeft` (`Player.cpp:15008`) reads the live pending enchant duration | **adapt**: uses the new accessor |
| `forever/src/host/TbLootValueHelpers.h:142`; `forever/src/host/TbLootHelpers.h:584`; `ai/playerbot/LootObjectStack.cpp:292` (skinning gates) | `Spell::CheckCast` skinning required `loot->isLooted()` | non-bot player skinning uses `Loot::IsLootedExceptBotShares` (`Spell.cpp:6760`, new `Loot.cpp:965`); **bot** skinning still uses `loot->isLooted()` | **same**: module mirrors the bot branch, unchanged |
| `forever/src/TbBotMgr.cpp:291`; `forever/src/host/TbUnported.h:493`; `ai/playerbot/PlayerbotAI.cpp:1674` (admission mirror) | already adapted to `GetPlayerCapacity` / `IsEncounterInProgress` | unchanged (new `Instance.KeepDungeonProgress` defaults off, `World.cpp:679`, `Map.cpp:3295`, and only adds a kept-instance lookup in `MapManager.cpp:317-319`) | **same**: no module edit; cites refreshed by hand |
| `forever/src/host/TbPetHelpers.h:163-260` / `runtime/policy/pet/PetResummonGuardPolicy.h` | `Player::RemovePet` asserted on a loading pet; `Pet::LoadPetFromDB` could leave a prior load | `Player::RemovePet` now finds and removes a loading pet (`GetPetForCleanup`, `Player.cpp:24129,24149`) with no assert; `Pet::LoadPetFromDB` cancels a prior load (`Pet.cpp:401`); `Pet::ReviveFromSpell`/`SetPendingRevive` (`Pet.cpp:579`, `SpellEffects.cpp:4467`) wait for an async revive | **same**: the module guard still only delays the login resummon and remains harmless; no signature change. `Pet::GetNativeObjectScale` (no family scaling, `Pet.cpp:2584`), `PetFollowPosition::FollowAngle` (left flank), `Pet::IsHappinessOn` and the new default `Rate.PetHappiness.Decay=0` (`World.cpp:1136`) are not mirrored by module code |
| `forever/src/host/TbArmory.cpp:121`; `ai/playerbot/strategy/values/StatsValues.cpp:61,106`; `ai/playerbot/strategy/values/QuestValues.cpp:126` etc. | core stats/quest/skill values read through core methods | new core methods/fields (`IsQuestTrivial`, `GetEnchantmentTimeLeft`, `Player::IsInFeralForm` already existed) | see rows above; no other mirror changed |

## 2. Behaviour changes that need no module edit

- **Stealth detection and stealth flags.** Creatures see stealthed units by the new formula; `HasStealthAura()` is positive-only. The module's Sap approach mirror already matched the new formula; the stealth-state checks are adapted in section 1.
- **Quest triviality.** Classic quests are grey at `XP::GetGrayLevel(level)` instead of `quest level + LowLevelHideDiff`; module accepts/dialog status now call `Player::IsQuestTrivial`. `TravelMgr.cpp:219` already used `GetGrayLevel` for classic quests.
- **Combat.** `Classic.ForeverRage` defaults on (`World.cpp:773`; new `ClassicRage::ForeverSwingRage`, rage from weapon speed) and `Classic.ForeverCreatureHealth` defaults true (`World.cpp:760`) with `RaiseAt60Pct=0` (`World.cpp:986`). Hunter ranged attack power, dodge/hit UI fields, feral Combat skill and Poisons skill are core-side; the module reads the resulting core values. `Unit::SendAttackStateUpdate` gained a defaulted landed-log flag and `SendAttackSwingLandedLog`; module calls through core combat.
- **Pet.** `Pet::LoadPetFromDB` cancels a previous load and `Player::RemovePet` handles a loading pet without the old assert; `Spell::EffectResurrectPet` waits for an async pet load (`ReviveFromSpell`). The module's revive backoff remains valid; no core signature it calls changed. Pet family size scaling is gone (`GetNativeObjectScale`), pet follow angle for hunter/summon pets is the left flank, and pet happiness decay defaults off.
- **Loot.** `Loot::FillLooterAccessWithoutItems` lets a money-only corpse be opened; `Spell::CheckCast` skinning for players ignores bot-only shares. The module's bot loot and skinning paths stay on the bot-visible `isLooted()` branch. `Player::CanStoreItem` prefers dedicated bags for new items; the module's bag-room probe calls the core `CanStoreNewItem`.
- **Instances.** `Instance.KeepDungeonProgress` defaults off; `InstanceMap::KeepsDungeonProgress`/`SaveDungeonProgress`/`IsDungeonProgressRestored` are additive. `Map::RemovePlayerFromMap` no longer asserts when a player is not in a grid; module admission checks already use `GetPlayerCapacity`/`IsEncounterInProgress`.
- **Other core fixes.** `ChatTextBuilder` fills creature-line tokens per listener, `WorldSession::TryHandleMisnumberedAccountData` parses misnumbered account-data packets, `WorldSocket` acks encryption once, barber packets merge per model, mail delete saves immediately, auction bucket/range and auction expiry iteration fixes, pool chance selection, campfire rest moved into the spell script, `ConditionMgr` visibility has a minimum-entry fast path, `SpellInfo` Prayer of Mending/Deep Wounds corrections, NPC transport/companion boarding, spell-focus LOS, shapeshift indoors config, and the Classic dungeon script fixes (including Ca'zass' spawn) are core-side. No module call sites changed.
- **Config defaults.** `Classic.ForeverCreatureHealth=true`, `Classic.CreatureHealth.RaiseAt60Pct=0`, `Classic.ForeverRage=true`, `Rate.PetHappiness.Decay=0`; all are read symbolically or through `sConfigMgr` by the module.

## 3. Cites and PORT-PLAN rule 3

`forever/tools/check_core_cites.py --old 23275285f8 --new v0.1.43 --apply` rewrote 359 cite
lines in 62 files. The remaining GONE/GONE?/AMBIGUOUS cites were fixed by hand:
`TbPoolHelpers.h:220` `MiscHandler.cpp:518-551`; `TbLootValueHelpers.h:12-13` `Unit.cpp:12377-12436`,
`12363-12378`; `TbUnitHelpers.h:559` `PathGenerator.cpp:1966`; `TbBotMgr.cpp:1696`, `TbBotMgr.h:251`,
`TbEnterPure.h:444`, `forever/tools/test_enter_pure.cpp:380` `MapManager.cpp:287-326`;
`TbOrders.cpp:2639,2684` `MiscHandler.cpp:553-584`, `558-562`. `forever/docs/event-boss-stands.md:16`
now cites `classic_instance_stratholme.cpp:1065`; `low-plan-events.md` keeps the unchanged
Sunken Temple lines with the new pin. `forever/docs/PORT-PLAN.md` rule 3 current lines were
updated and a 982d177914 block added (Main.cpp:374/377, World.cpp:1554-1585 spell passes,
:1694 item loaders, ObjectMgr.cpp:3677; cs_reload.cpp unchanged).

## 4. Core patches

`tools/live-build/core-patches/0001-gordok-null-victim-541.patch` is already in v0.1.43:
the core now reads `Unit* victim = me->GetVictim();` and guards `victim &&` in both
`classic_npc_gordok_brute` (`classic_instance_dire_maul.cpp:1268`) and
`classic_boss_guards` (`:1434`). `git apply --check` on a scratch v0.1.43 worktree fails
(the file has changed), so the patch was dropped from both live-build patch directories.
No other ForeverCore patch exists. The three inputs under
`tools/tb-build-vm/inputs/local-core-patches/` target vmangos paths (`src/game/`, `src/realmd/`) and
do not apply to this core.

## 5. Ca'zass and the Alcaz Prison plan

v0.1.43 contains Tidemistress Ca'zass: creature **255997**, script
`classic_boss_alcaz_cazass` (`classic_instance_alcaz_prison.cpp:233`), spawn **guid 48186004**
at **-8797.0, 2965.6, 18.7** on map 2994 (orientation 4.712, respawn 86400) from
`sql/custom/world/2026_12_13_34_world_forever_alcaz_cazass_spawn.sql` (the 27 Nov live-layout
file had removed her; the 13 Dec file restores her from live kills of encounter 3410).
The branch's `forever/sql/world/2026_12_13_62_tortoisebots_plan_alcaz_prison.sql` has no
boss step or `ai_dungeon_boss` row for 255997 (four bosses: 256236, 255391, 257016, 255702).
A boss row is needed for `DungeonPlanTable::IsBossEntry`; it is written as the live-edit
`~/TortoiseBots-audit/briefs-deepseek/alcaz-cazass-1218.sql` (`INSERT INTO ai_dungeon_boss
(2994, 255997, '')`, idempotent), not committed to the plan SQL.

## 6. Checks

- `vm-policy-test ~/wt-alcaz-core0143` (run after the last code edit):
  `vm-policy-test: PASS test_dungeon_run_policy (wt-alcaz-core0143, 281s)`, exit 0.
- Generated headers checks (`gen_decision_capture.py --check`, `gen_run_policy_api.py --check`):
  both exit 0 (`DungeonRunApi.gen.h is up to date (196 declarations)`).
