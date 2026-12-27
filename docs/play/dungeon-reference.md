---
id: play-dungeon-reference
title: ForeverCore 5-Man Dungeon Reference
category: play
summary: The dungeon plans the run leader uses on ForeverCore, with each plan's map and boss order, and the dungeons that have no plan yet.
tags: [dungeon, reference, bosses, instances, plans]
relates_to:
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
---

# ForeverCore 5-Man Dungeon Reference

Companion bots follow you through a dungeon; they do not explore or clear it on their own. The exception is the [dungeon run leader](dungeon-run-leader.md) (a player starts it with `.bot run start`, GameMasters also with `.tb run`; on by default): it walks a stored dungeon route by itself ([settings](../server/settings/dungeons-raids.md)).

- Every route is a plan in the world database; the table below lists the plans the Forever install ships.
- Creature entries are Forever world-database entries, not Turtle WoW entries.
- Boss order is the order of the plan's boss steps. An optional or event boss the plan does not mark as a step is not listed.
- The plan rows’ `comment` column records notes from when the plan was exported or edited. See the run status column for live proof.
- The run status column also carries the proof state. `Proven` means a full self-driven run finished every step and killed every listed boss the run does not waive (a waived boss is named in the row), without passing through a shut door, at the level and date shown; such a plan can still carry a `draft` comment until it is exported again.
- At load the module refuses a plan this world cannot run — a map, creature, object or item the world database does not have, or a unit row standing away from its creature's spawn — with one server-log line (`ai_dungeon_plan: plan '<name>' refused: ...`). The rest of the plans load normally.

For general pulling, crowd control, and wipe recovery tactics, see the [Dungeon & Raid Tactics Guide](dungeons-and-raids.md).

## Shipped plans

<!-- BEGIN generated: shipped-plans -->
| Dungeon | Map | Plan | Bosses in plan order | Run status |
| :--- | :---: | :--- | :--- | :--- |
| Ragefire Chasm | 389 | `ragefire_chasm` | Oggleflint (11517), Taragaman the Hungerer (11520), Jergosh the Invoker (11518), Bazzalan (11519) | Proven: full run, level 16, 2026-12-23 (passed once on core 0.1.44: 78 of 78 steps, 50 of 50 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Wailing Caverns | 43 | `wailing_caverns` | Kresh (3653), Lord Cobrahn (3669), Lord Pythas (3670), Skum (3674), Lord Serpentis (3673), Verdan the Everliving (5775), Mutanus the Devourer (3654) | Proven: full run, level 20, 2026-12-23 (passed once on core 0.1.44: 302 of 302 steps, 87 of 87 pulls, all seven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| The Deadmines | 36 | `deadmines` | Rhahk'Zor (644), Sneed's Shredder (642), Gilnid (1763), Mr. Smite (646), Captain Greenskin (647), Edwin VanCleef (639) | Proven: full run, level 22, 2026-12-24 (passed once on core 0.1.44: 184 of 184 steps, 122 of 122 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Blackfathom Deeps | 48 | `blackfathom_deeps` | Ghamoo-ra (4887), Lady Sarevess (4831), Gelihast (6243), Twilight Lord Kelris (4832), Aku'mai (4829) | Proven: full run, level 26, 2026-12-25 (passed once on core 0.1.44: 394 of 394 steps, 142 of 142 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps; Old Serra'kis left alone) |
| Blackrock Depths | 230 | `blackrock_depths` | High Interrogator Gerstahn (9018), Houndmaster Grebmar (9319), Bael'Gar (9016), Lord Incendius (9017), Fineous Darkvire (9056), General Angerforge (9033), Golem Lord Argelmach (8983), Phalanx (9502), Ambassador Flamelash (9156), Magmus (9938), Emperor Dagran Thaurissan (9019) | Proven: full run, level 60, 2026-12-26 (passed once on core 0.1.44: 965 of 965 steps in 4 hours 3 minutes, 247 planned pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, no shut-door crossings; one pack at step 27 skipped as out of reach) |
| Blackmaw Hold | 2974 | `blackmaw_hold` | Impaan (247206), Tunnelweb Matriarch (250034), Withermaw (247195), Bonesnout (247198), Unbound Spirit (247231), Elder Shaman Bloodmane (247209), Blackmaw Behemoth with Clawbert (247207, 247996), Varrox (247234) | Proven: full run, level 60, 2026-12-23 (passed once on core 0.1.44: 378 of 378 steps, 55 of 55 pulls, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| City of Dalaran | 2959 | `city_of_dalaran` | Atrexis (247126), Lyn the Ignored (247032), Unstable Sentinel (246017), Arcanic Enigma (246016), Arcane Anomaly (245999), Mana Devourer (246008), Fel Ancient (246003), Shade of the Archmage (246020) | Proven: full run, level 33, 2026-12-23 (passed once on core 0.1.44: 175 of 175 steps, 34 of 34 pulls, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Dire Maul (East) | 429 | `dire_maul_east` | Zevrim Thornhoof (11490), Hydrospawn (13280), Lethtendris (14327), Alzzin the Wildshaper (11492) | Proven: full run, level 60, 2026-12-23 (passed once on core 0.1.44: 380 of 380 steps, 94 of 94 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps; Pusillin left alone) |
| Dire Maul (North) | 429 | `dire_maul_north` | Guard Mol'dar (14326), Guard Fengus (14321), Captain Kromcrush (14325), King Gordok (11501, with Cho'Rush the Observer 14324) | Proven: full run, level 60, 2026-12-25 (passed once on core 0.1.44: 195 of 195 steps in 1 hour 38 minutes, bots only, four boss steps including Cho'Rush with King Gordok, 0 deaths, 0 wipes, 0 pauses, 0 outside help. Guard Slip'kik left alone. One pull corrected live) |
| Gnomeregan | 90 | `gnomeregan` | Viscous Fallout (7079), Electrocutioner 6000 (6235), Crowd Pummeler 9-60 (6229), Mekgineer Thermaplugg (7800) | Proven: full run, level 34, 2026-12-23 (earlier route on core 0.1.44: 180 of 180 steps, 79 of 79 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Krol'dok Stronghold | 3039 | `kroldok_stronghold` | Slavecrusher Grox (258966), Twilight Commander Zarmok (258972), Nar'gurk (258964), War Handler Ashka (259281, with Snarlfang 259283 and Terrorhowl 259285 as first adds), Bossman Toof (264773), Overlord Mugg (258968) | Proven: full run, level 45, 2026-12-23 (passed once on core 0.1.44: 134 of 134 steps, 63 of 63 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| The Hall of Thanes | 3065 | `hall_of_thanes` | Faldrim Anvilmar (261306), Magmatus (261316), Plunder (261311), Durgen Dirgehammer (261319) | Route changed on 2026-12-26 so that nobody walks through a shut door, level 16 |
| Lower Blackrock Spire | 229 | `lower_blackrock_spire` | Highlord Omokk (9196), Shadow Hunter Vosh'gajin (9236), War Master Voone (9237), Mother Smolderweb (10596), Quartermaster Zigris (9736), Halycon (10220), Gizrul the Slavener (10268), Overlord Wyrmthalak (9568) | Proven: full run, level 60, 2026-12-25 (passed once on core 0.1.44: 535 of 535 steps, 123 of 123 pulls, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, in 9464 seconds; lowest party health 37 % at step 534) |
| The Shaper's Terrace | 3001 | `the_shapers_terrace` | Tor'Rel (261811), Venomridge (261813), Thunderhoof (261812), King Op (261993), Direhorn Matriarch (262127), Nanaya (261809) | Proven: full run, level 60, 2026-12-23 (passed once on core 0.1.44: 197 of 197 steps, 172 of 172 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Maraudon (orange side) | 349 | `maraudon_orange` | Noxxion (13282), Razorlash (12258), Celebras the Cursed (12225), Landslide (12203), Tinkerer Gizlock (13601), Princess Theradras (12201) | Proven: full run, level 52, 2026-12-23 (passed once on core 0.1.44: 869 of 869 steps, 139 of 139 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps; Rotgrip and the lake-floor hydras left alone) |
| Maraudon (purple side) | 349 | `maraudon_purple` | Lord Vyletongue (12236), Celebras the Cursed (12225), Landslide (12203), Tinkerer Gizlock (13601), Princess Theradras (12201) | Proven: full run, level 50, 2026-12-23 (passed once on core 0.1.44: 1514 of 1514 steps, 135 of 135 pulls, all five bosses, 1 death, 0 wipes, 0 pauses, 0 helps; Rotgrip left alone) |
| Razorfen Downs | 129 | `razorfen_downs` | Mordresh Fire Eye (7357), Glutton (8567), Amnennar the Coldbringer (7358) | Proven: full run, level 40, 2026-12-23 (passed once on core 0.1.44: 489 of 489 steps, 59 of 59 pulls, all three bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Razorfen Kraul | 47 | `razorfen_kraul` | Roogug (6168), Aggem Thorncurse (4424), Death Speaker Jargba (4428), Overlord Ramtusk (4420), Agathelos the Raging (4422), Charlga Razorflank (4421) | Proven: full run, level 30, 2026-12-23 (passed once on core 0.1.44: 486 of 486 steps, 108 of 108 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Scarlet Monastery: Armory | 189 | `scarlet_armory` | Herod (3975) | Proven: full run, level 40, 2026-12-25 (passed once on core 0.1.44: 75 of 75 steps, 35 of 35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses, 0 helps, the locked Herod's Door open at each crossing) |
| Scarlet Monastery: Graveyard | 189 | `scarlet_graveyard` | Interrogator Vishas (3983), Bloodmage Thalnos (4543) | Proven: full run, level 34, 2026-12-23 (passed once on core 0.1.44: 80 of 80 steps, 37 of 37 pulls, both bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Scarlet Monastery: Library | 189 | `scarlet_library` | Houndmaster Loksey (3974), Arcanist Doan (6487) | Proven: full run, level 35, 2026-12-23 (passed once on core 0.1.44: 91 of 91 steps, 39 of 39 pulls, both bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, at level 35 with LedgeHold on) |
| Scholomance | 289 | `scholomance` | Jandice Barov (10503), Rattlegore (11622), Vectus (10432), Ras Frostwhisper (10508), Instructor Malicia (10505), The Ravenian (10507), Lorekeeper Polkelt (10901), Lady Illucia Barov (10502), Doctor Theolen Krastinov (11261), Lord Alexei Barov (10504), Darkmaster Gandling (1853) | Proven: full run, level 60, 2026-12-25 (passed once on core 0.1.44: 542 of 542 steps, 129 of 129 pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, every listed gate open at each crossing) |
| The Stockade | 34 | `stormwind_stockade` | Targorr the Dread (1696), Dextren Ward (1663), Kam Deepfury (1666), Hamhock (1717), Bazil Thredd (1716) | Proven: full run, level 28, 2026-12-23 (passed once on core 0.1.44: 96 of 96 steps, 34 of 34 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Stratholme (live side) | 329 | `stratholme_live` | Timmy the Cruel (10808), Archivist Galford (10811), Balnazzar (10813), Cannon Master Willey (10997) | Proven: full run, level 60, 2026-12-25 (core 0.1.44, 260 of 260 steps in 1 hour 40 minutes, bots only, four boss steps, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Shadowfang Keep | 33 | `shadowfang_keep` | Rethilgore (3914), Razorclaw the Butcher (3886), Baron Silverlaine (3887), Commander Springvale (4278), Odo the Blindwatcher (4279), Fenrus the Devourer (4274), Wolf Master Nandos (3927), Archmage Arugal (4275) | Proven: full run, level 24, 2026-12-25 (passed once on core 0.1.44: 309 of 309 steps, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Uldaman | 70 | `uldaman` | Baelog (6906), Eric (6907), Olaf (6908), Revelosh (6910), Ironaya (7228), Obsidian Sentinel (7023), Ancient Stone Keeper (7206), Galgann Firehammer (7291), Grimlok (4854), Archaedas (2748, event hold) | Proven: full run, level 47, 2026-12-23 (passed once on core 0.1.44: 141 of 141 steps, 63 of 63 pulls, all nine bosses and the Archaedas hold, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Sunken Temple | 109 | `sunken_temple` | Atal'alarion (8580, statue event), Jammal'an the Prophet (5710), Weaver (5720), Dreamscythe (5721), Morphaz (5719), Shade of Eranikus (5709) | Proven: full run, level 54, 2026-12-23 (passed once on core 0.1.44: 4357 of 4357 steps, 101 of 101 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Dire Maul (West) | 429 | `dire_maul_west` | Tendris Warpwood (11489), Illyanna Ravenoak (11488), Magister Kalendris (11487), Immol'thar (11496), Prince Tortheldrin (11486) | Proven: full run, level 60, 2026-12-25 (passed once on core 0.1.44: 467 of 467 steps, 89 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Stratholme (undead side) | 329 | `stratholme_undead` | Nerub'enkan (10437), Magistrate Barthilas (10435), Maleki the Pallid (10438), Baroness Anastari (10436), Ramstein the Gorger (10439), Baron Rivendare (10440) | Proven: full run, level 60, 2026-12-26 (core 0.1.44, 446 of 446 steps in 2 hours 30 minutes, six boss steps, 2 deaths, 0 wipes, 0 pauses, 0 helps, nobody through a shut door) |
| Scarlet Monastery: Cathedral | 189 | `scarlet_cathedral` | High Inquisitor Fairbanks has no boss step. Mograine and Whitemane are the plan's event hold. The nave's packs that leg 0 passes are pulled on the way in, one pack at a time. | Proven: full run, level 40, 2026-12-25 (passed once on core 0.1.44: 99 of 99 steps, 53 of 53 pulls, the Mograine and Whitemane event done, 0 deaths, 0 wipes, 0 pauses, 0 helps, the locked Chapel Door open at each crossing; High Inquisitor Fairbanks waived) |
| Zul'Farrak | 209 | `zulfarrak` | Antu'sul (8127), Theka the Martyr (7272), Hydromancer Velratha (7795), Gahz'rilla (7273), Witch Doctor Zum'rah (7271), Sandfury Executioner (7274), Shadowpriest Sezz'ziz (7275), Chief Ukorz Sandscalp (7267) | Proven: full run, level 48, 2026-12-23 (passed once on core 0.1.44: 292 of 292 steps, 91 of 91 pulls, seven bosses, 1 death, 0 wipes, 0 pauses, 0 helps; Gahz'rilla waived) |
| Ruins of Lordaeron | 2999 | `ruins_of_lordaeron` | Witherfang (250483), The Baron (250660), Rath'mael (250657), The Abandoned (250631, event hold), Bjork (256097) | Proven: full run, level 60, 2026-12-23 (passed once on core 0.1.44: 183 of 183 steps, 141 of 141 pulls, all four bosses and the Abandoned hold, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
| Alcaz Prison | 2994 | `alcaz_prison` | Tidemistress Ca'zass (255997), The Questioner (256236), Overseer Wrex (255391), Katerina the Cleaner (257016), Blazeroar (255702) | Route changed on 2026-12-26 so that nobody walks through a shut door; the full run of 2026-12-23 played the older route, level 55 |
| The Drowned City | 2970 | `the_drowned_city` | Zul'Alai (258905), Var'Taka (258924, with two Brinescale Priestess 260096 as first adds), Captain Dreadrise (260042), Deathless Marrow (260202), Min'loth the Serpent (260243) | Proven: full run, level 40, 2026-12-23 (passed once on core 0.1.44: 159 of 159 steps, 59 of 59 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps) |
<!-- END generated: shipped-plans -->

A plan also carries its own walk points, pull groups, doors, loot, object use and waits. The [dungeon run leader](dungeon-run-leader.md) explains which steps the run can perform.

- In Lower Blackrock Spire, the party can approach the lone pit Grunt during the pull.
- In Scholomance, the party rests for full mana before the West B pull.

## Raid plans

The same tables carry raid routes; a raid group runs one only with `AiPlayerbot.DungeonRunRaid = 1`, which is off by default (see the [run leader](dungeon-run-leader.md#raids)). Every raid plan is a draft and none is live-checked: the route loads and its steps are stored, while the bots fight with their own combat AI and any [boss tactics](boss-tactics.md#raids) available for that raid.

<!-- BEGIN generated: raid-plans -->
| Raid | Map | Plan | Bosses in plan order | Run status |
| :--- | :---: | :--- | :--- | :--- |
| Molten Core | 409 | `molten_core` | Lucifron (12118), Magmadar (11982), Gehennas (12259), Garr (12057), Shazzrah (12264), Baron Geddon (12056), Sulfuron Harbinger (12098), Golemagg the Incinerator (11988), Majordomo Executus (12018), Ragnaros (11502) | Draft (not live-checked) |
| Blackwing Lair | 469 | `blackwing_lair` | Razorgore the Untamed (12435), Vaelastrasz the Corrupt (13020, event hold), Broodlord Lashlayer (12017), Firemaw (11983), Ebonroc (14601), Flamegor (11981), Chromaggus (14020), Nefarian (11583, event hold) | Draft (not live-checked) |
| Onyxia's Lair | 249 | `onyxias_lair` | Onyxia (10184) | Draft (not live-checked) |
| Naxxramas | 533 | `naxxramas` | Anub'Rekhan (15956), Grand Widow Faerlina (15953), Maexxna (15952), Noth the Plaguebringer (15954), Heigan the Unclean (15936), Loatheb (16011), Instructor Razuvious (16061), Gothik the Harvester (16060), the Four Horsemen (16064 with 16062, 16063, 16065 first), Patchwerk (16028), Grobbulus (15931), Gluth (15932), Thaddius (15928), Sapphiron (15989), Kel'Thuzad (15990) | Draft (not live-checked) |
| Ruins of Ahn'Qiraj | 509 | `ruins_of_ahnqiraj` | Kurinnaxx (15348), General Rajaxx (15341, event hold), Moam (15340), Buru the Gorger (15370), Ayamiss the Hunter (15369), Ossirian the Unscarred (15339) | Draft (not live-checked) |
| Temple of Ahn'Qiraj | 531 | `temple_of_ahnqiraj` | The Prophet Skeram (15263), Vem (15544 with Lord Kri 15511 and Princess Yauj 15543 first), Battleguard Sartura (15516), Fankriss the Unyielding (15510), Viscidus (15299), Princess Huhuran (15509), Emperor Vek'lor (15276 with Vek'nilash 15275 first), C'Thun (15727); Ouro (15517) is a hold | Draft (not live-checked) |
| Zul'Gurub | 309 | `zul_gurub` | High Priestess Jeklik (14517), High Priest Venoxis (14507), High Priestess Mar'li (14510), High Priest Thekal (14509), High Priestess Arlokk (14515), Bloodlord Mandokir (11382), Jin'do the Hexxer (11380), Hakkar (14834) | Draft (not live-checked) |
<!-- END generated: raid-plans -->

## Dungeons with no plan yet

- Upper Blackrock Spire: no plan ships yet.

A dungeon with no plan can still be cleared by a human leader with companion bots; only the self-driving run leader needs one.

## Not on ForeverCore yet

These Turtle WoW dungeons are **not on ForeverCore yet**: Crescent Grove, Dragonmaw Retreat, Emerald Sanctum, Frostmane Hollow, Gilneas City, Hateforge Quarry, Karazhan Crypt, Lower Karazhan Halls, Upper Karazhan Halls, Stormwind Vault, Stormwrought Ruins, Timbermaw Hold and Windhorn Canyon.
