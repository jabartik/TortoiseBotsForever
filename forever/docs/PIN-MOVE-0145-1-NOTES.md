# ForeverCore 0.1.45.1 pin move

The new pin is `42a1ca9472ad13ae963732c34a3778cbaa164d01` on `forever`. The previous pin was
`d4a7d7836248265d9b32bce71543a295c073b12a` (0.1.45). The release tag includes the core's own bot module.
The two core world updates must be applied with the new core build.

- **Loot.** `LootHandler.cpp:170-175` gives the money to an allowed looter when no group member qualifies,
  and leaves it on the corpse otherwise. The module already declines the money request in that case
  (`forever/src/host/TbLootHelpers.h:434`). `LootAction.cpp:710-711` records zero gold. If an automatic
  window paid out nothing, `LootAction.cpp:1005-1013` abandons it and releases the window at line 1028.
  `LootObjectStack.cpp:983-992` blocks re-adding it for 120 seconds. The same path handles raids.
  The existing guard checks every open corpse and can skip the whole area-loot payout if one fails the check.
- **Object entries.** No module SQL, plan, quest list or code references the old entries in the worktree
  or in the `v1.0.0-pre.1` source. The core moves `48198900` through `48198906` in order to `8380400` through
  `8380406` in `2027_02_02_05_world_forever_object_entries_23_bit_limit_0145.sql`.
- **1.0.0-pre.1.** The core diff is two added world migrations and the body of
  `WorldSession::HandleLootMoneyOpcode`. Its declaration in `WorldSession.h:1400` and its typed packet
  are unchanged. The module's release tag already has the money guard and retry limit. Rebuild the
  worldserver with the tagged module source and apply the core's two world updates. The module source
  needs no changes for the new core interface. A build and live check are still open.
- **Core references.** The cite check moved nine references. The loot walkthrough was checked against
  the handler entry points. Both pin tests passed against the new commit after failing on the old expected pin.

## Dungeon melees

The multipliers come from `2027_01_04_08_world_forever_dungeon_melee_live_rows_back.sql`. About equal means within
10% of the previous melee damage. The migration only writes changes beyond 10%. The shipped world plan
migrations were replayed in order with the module's plan reader. Step numbers are stored as **leg:step**.
Steps after a comma belong to the same leg. The table includes named fight steps, pull members, hold
targets and adds tied to a named fight. The add placements use encounter scripts, core SmartAI and
the module's encounter notes. There are 64 distinct entries in the table because Skeletal Berserker is
in both Stratholme plans.

| Dungeon | Creature | Entry | Melee change | Leg and step |
|---|---|---:|---|---|
| Blackrock Depths | Bael'Gar | 9016 | **Stronger** ×2.16 | 2:41 |
| Blackrock Depths | Anger'rel | 9035 | **Stronger** ×1.26 | 8:23 (Tomb of the Seven hold) |
| Blackrock Depths | Ok'thor the Breaker | 9030 | **Stronger** ×1.12 | 1:29 (random Ring of Law boss) |
| Blackrock Depths | Dope'rel | 9040 | Weaker ×0.87 | 8:23 (Tomb of the Seven hold) |
| Blackrock Depths | Houndmaster Grebmar | 9319 | Weaker ×0.79 | 1:394 |
| Blackrock Depths | Anvilrage Footman | 8892 | Weaker ×0.76 | 1:13, 15, 16, 20, 21, 120, 121, 123, 125, 129, 144, 145, 146, 149, 150, 160, 186, 227, 242, 276, 346, 347; 2:28, 36, 39; 3:17, 18, 23, 33, 34, 73, 74, 76; 5:6 |
| Blackrock Depths | Ambassador Flamelash | 9156 | Weaker ×0.66 | 7:58 |
| Blackrock Depths | Gorosh the Dervish | 9027 | Weaker ×0.52 | 1:29 (random Ring of Law boss) |
| Blackrock Depths | Pyromancer Loregrain | 9024 | Weaker ×0.37 | 1:58 |
| The Deadmines | Mr. Smite | 646 | Weaker ×0.56 | 10:13 |
| The Deadmines | Sneed | 643 | Weaker ×0.55 | 3:9 (ejected by the Shredder at 3:8) |
| Dire Maul East | Hydroling | 14350 | **Stronger** ×1.44 | 1:78 (Hydrospawn add) |
| Dire Maul East | Wildspawn Hellcaller | 11457 | Weaker ×0.53 | 0:144, 176, 180, 198; 1:16, 20 |
| Dire Maul East | Zevrim Thornhoof | 11490 | Weaker ×0.52 | 0:199 |
| Dire Maul East | Alzzin the Wildshaper | 11492 | Weaker ×0.52 | 3:73 |
| Dire Maul East | Lethtendris | 14327 | Weaker ×0.52 | 2:27 |
| Dire Maul East | Pimgib | 14349 | Weaker ×0.52 | 2:27 |
| Dire Maul North | King Gordok | 11501 | Weaker ×0.76 | 4:9 |
| Dire Maul West | Arcane Feedback | 14400 | Weaker ×0.71 | 3:25; 4:33, 65, 71, 85 |
| Dire Maul West | Rotting Highborne | 11477 | Weaker ×0.61 | 0:148, 174, 175; 2:37, 67, 70, 80; 3:3, 4 |
| Dire Maul West | Ironbark Protector | 11459 | Weaker ×0.52 | 0:1, 4, 7, 10, 13, 16, 19, 22 |
| Dire Maul West | Eldreth Seether | 11469 | Weaker ×0.52 | 0:86, 89, 112, 145, 148; 2:29, 37, 43, 67, 70, 78, 80; 3:3, 4 |
| Dire Maul West | Eldreth Apparition | 11471 | Weaker ×0.52 | 0:74, 77, 79, 119, 121; 2:6, 9; 3:40, 41, 49, 54 |
| Dire Maul West | Eldreth Spirit | 11472 | Weaker ×0.52 | 0:74, 77, 79, 119, 121; 3:40, 41, 49, 54 |
| Dire Maul West | Eldreth Spectre | 11473 | Weaker ×0.52 | 0:101, 125, 127, 130, 132, 135, 137, 140, 142; 2:2; 3:49 |
| Dire Maul West | Eldreth Phantasm | 11475 | Weaker ×0.52 | 0:74, 77, 79, 119, 121; 2:6, 9; 3:40, 41, 54 |
| Dire Maul West | Arcane Aberration | 11480 | Weaker ×0.52 | 0:31, 41, 44, 49, 155, 161, 170, 172; 2:50, 56, 59, 64; 4:36, 39, 42, 47, 54, 57, 62 |
| Dire Maul West | Mana Remnant | 11483 | Weaker ×0.52 | 0:31, 35, 38, 47, 49, 155, 158, 164, 167, 170, 172; 2:53, 56, 59, 62; 4:36, 39, 42, 45, 47, 54, 57, 60, 62 |
| Dire Maul West | Prince Tortheldrin | 11486 | Weaker ×0.52 | 5:32 |
| Dire Maul West | Magister Kalendris | 11487 | Weaker ×0.52 | 3:56 |
| Dire Maul West | Immol'thar | 11496 | Weaker ×0.52 | 4:94 |
| Dire Maul West | Ferra | 14308 | Weaker ×0.52 | 2:33, 40 |
| Gnomeregan | Walking Bomb | 7915 | Weaker ×0.78 | 4:7 (Thermaplugg add) |
| Gnomeregan | Mekgineer Thermaplugg | 7800 | Weaker ×0.59 | 4:7 |
| Gnomeregan | Electrocutioner 6000 | 6235 | Weaker ×0.58 | 1:46 |
| Gnomeregan | Crowd Pummeler 9-60 | 6229 | Weaker ×0.56 | 2:37 |
| Lower Blackrock Spire | War Master Voone | 9237 | Weaker ×0.56 | 2:102 |
| Lower Blackrock Spire | Shadow Hunter Vosh'gajin | 9236 | Weaker ×0.49 | 1:152 |
| Razorfen Kraul | Raging Agam'ar | 4514 | Weaker ×0.53 | 0:13, 14, 18, 22; 4:35, 36; 7:39, 51, 54, 58, 60, 62, 70, 74 |
| Razorfen Kraul | Roogug | 6168 | Weaker ×0.46 | 0:46 |
| Razorfen Kraul | Aggem Thorncurse | 4424 | Weaker ×0.43 | 1:46 |
| Razorfen Kraul | Death Speaker Jargba | 4428 | Weaker ×0.38 | 2:19 |
| Razorfen Kraul | Overlord Ramtusk | 4420 | Weaker ×0.36 | 3:44 |
| Razorfen Kraul | Boar Spirit | 6021 | Weaker ×0.29 | 1:46 (Aggem add) |
| Razorfen Kraul | Agathelos the Raging | 4422 | Weaker ×0.20 | 5:25 |
| Scholomance | Doctor Theolen Krastinov | 11261 | Weaker ×0.55 | 8:39 |
| Scholomance | Scholomance Occultist | 10472 | Weaker ×0.52 | 4:15, 17, 19 |
| Scholomance | Risen Construct | 10488 | Weaker ×0.49 | 1:28, 32, 35, 39, 43, 47 |
| Shadowfang Keep | Commander Springvale | 4278 | Weaker ×0.59 | 3:15 |
| Stratholme Live | Skeletal Berserker | 10391 | Weaker ×0.80 | 0:1, 5, 19, 23, 32, 35, 44, 49, 53, 64, 68, 72, 76, 95, 99, 112, 120, 132, 140, 148, 152, 156; 2:25 |
| Stratholme Live | Stratholme Courier | 11082 | Weaker ×0.53 | 0:68 |
| Stratholme Live | Cannon Master Willey | 10997 | Weaker ×0.52 | 2:41 |
| Stratholme Live | Crimson Monk | 11043 | Weaker ×0.52 | 0:200, 210 |
| Stratholme Undead | Skeletal Berserker | 10391 | Weaker ×0.80 | 0:1, 7, 8, 12, 21, 30, 38, 42, 46, 60, 87, 91, 95, 99; 1:22, 37, 45, 53, 60 |
| Sunken Temple | Hukku's Succubus | 8657 | **Stronger** ×1.11 | 1:270 (Hukku add) |
| Sunken Temple | Spawn of Hakkar | 5708 | Weaker ×0.58 | 0:44 |
| Sunken Temple | Loro | 5714 | Weaker ×0.58 | 2:419 |
| Sunken Temple | Hakkari Frostwing | 5291 | Weaker ×0.53 | 1:518, 519, 520, 522, 523; 2:236, 313 |
| Sunken Temple | Unliving Atalai | 5267 | Weaker ×0.52 | 1:124, 127, 386, 462; 2:97, 161; 3:1248; 4:70 |
| Uldaman | Earthen Custodian | 7309 | **Stronger** ×2.45 | 13:4 (Archaedas hold) |
| Zul'Farrak | Shadowpriest Sezz'ziz | 7275 | Weaker ×0.74 | 14:1 |
| Zul'Farrak | Sandfury Slave | 7787 | Weaker ×0.62 | 12:17; 13:0; 14:0; 15:1 |
| Zul'Farrak | Antu'sul | 8127 | Weaker ×0.52 | 5:7 |
| Zul'Farrak | Ruuzlu | 7797 | Weaker ×0.50 | 17:11 |
| Zul'Farrak | Nekrum Gutchewer | 7796 | Weaker ×0.49 | 14:1 |

### Entries without an assigned fight step

The other 14 melee rows are weaker. They have no assigned fight in the shipped plan data.
A rare spawn, an optional event or an extra pull can still bring one into combat.

- **Blackfathom Deeps** — Baron Aquanis (12876, ×0.52).
- **Blackrock Depths** — Marshal Windsor (9023, ×0.52), Grim Patron (9545, ×0.81).
- **Blackrock Spire** — Blackhand Assassin (10318, ×0.54), Blackhand Thug (10762, ×0.52).
- **Dire Maul** — Pusillin (14354, ×0.64), Empyrean (16098, ×0.52).
- **Gnomeregan** — Chomper (6215, ×0.31), Grubbis (7361, ×0.61).
- **Razorfen Kraul** — Tamed Battleboar (4535, ×0.53). Check for this add at 0:2, 8 and 1:4, 5, 27.
  Those pulls include creatures that cast the summon spell 8274, whose spawned entry was not verified from the core SQL.
- **Scholomance** — Aspect of Corruption (14519, ×0.51).
- **Stratholme** — Undead Postman (11142, ×0.52), Postmaster Malown (11143, ×0.52).
- **Zul'Farrak** — Zerillis (10082, ×0.52).

### Live checks

For Blackrock Depths, try the Ring of Law until Ok'thor is selected, Bael'Gar, and the Tomb of the Seven.
Try the Archaedas hold in Uldaman, Hydrospawn in Dire Maul East and Hukku in Sunken Temple.
The step replay identifies planned fights and known adds. Live runs are needed to measure the effect on the party
and to catch any extra pulls.
