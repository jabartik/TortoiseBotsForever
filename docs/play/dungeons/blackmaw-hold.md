---
id: play-dungeons-blackmaw-hold
title: "Blackmaw Hold Guide"
category: play
summary: "The Blackmaw Hold route for the run leader on map 2974, with its level-60 party, eight legs, 378 steps, 55 pulls, eight boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, blackmaw-hold, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: blackmaw_hold
map: 2974
dungeon: "Blackmaw Hold"
order: 29
reference_order: 6
level: 60
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 378 of 378 steps, 55 of 55 pulls, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
reference_bosses: "Impaan (247206), Tunnelweb Matriarch (250034), Withermaw (247195), Bonesnout (247198), Unbound Spirit (247231), Elder Shaman Bloodmane (247209), Blackmaw Behemoth with Clawbert (247207, 247996), Varrox (247234)"
players_blurb: "The route, eight legs, 55 pulls, 8 boss steps, the run keys, the weak spots and the level-60 run."
guide_blurb: "the eight legs, 55 pulls and 8 boss steps, run to the end at level 60"
---

# Blackmaw Hold Guide

**PROOF:** passed once, on 23 December 2026, at level 60 on core 0.1.44: all 378 steps, all 55 pulls and all eight bosses,
with no deaths, no wipes, no pauses and no help, in 79 minutes.

Blackmaw Hold is a Forever-only dungeon on map 2974 (the level range of its mobs is 57 to 60). The `blackmaw_hold` plan has been run end to end at level 60.

- **Recommended level:** 60 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `blackmaw_hold` (8 legs, 378 steps, 55 pulls, 8 boss steps).
- **Time:** about 79 min in the run on ForeverCore 0.1.44.

## If you lead yourself

- Gather your four bots at the entrance before you go in. Wait until everyone is out of combat.
- Clear the packs to **Impaan the Imprisoner** and fight the enemies with him. Continue to **Tunnelweb Matriarch**.
- Fight **Withermaw** and mark him so the bots focus on him as he calls more maggots. Continue to **Bonesnout the Unbroken**.
- Let the healer fill up before you go near Elder Bramblesnap. Getting close starts the event. Defend him from the spiders
  until **Unbound Spirit** can be attacked.
- Go on to **Elder Shaman Bloodmane**, then **Blackmaw Behemoth**. Watch for the Behemoth eating Clawbert during the fight.
- The bot-led route ends with **Varrox Bleakhoof**. It brings the bots down to his cave after the Behemoth. The route shows
  no crossing for you to lead them through, and the bots won't make that trip on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start blackmaw_hold`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> blackmaw_hold
```

The plan's first step stands at 3372.760 3810.514 308.379. It needs no key and no player hand.




- **Offline start.** Teleport the party onto the first stand: `.tb tele <LeadBot> 2974 3372.760 3810.514 308.379 4.788`, then `.tb tele <member> to <LeadBot>` for every other member. With server area triggers enabled, `.tb enter party map 2974` lands near the exit instead; move the leader to the first stand before you gather the followers.
- **Defend Elder Bramblesnap.** The plan holds at the Unbound Spirit event until the Spirit can be attacked. After the Behemoth the run brings the living party down to the cave and checks every landing; no player crossing is provided, so the run is bot-led and offline only.
- **The commander stays upstairs.** The commander stood outside the party for the whole run and did not go down with it.
- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 16 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 16 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `230` | `720` | The cap that run used. The run of 23 December took 79 min. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is eight legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `impaan` | 66 | 15 | 15 pulls, boss step Impaan the Imprisoner (247206) at seq 65. |
| 1 | `matriarch` | 73 | 13 | 13 pulls, boss step Tunnelweb Matriarch (250034) at seq 72. |
| 2 | `withermaw` | 8 | 0 | boss step Withermaw (247195) at seq 7. |
| 3 | `bonesnout` | 51 | 8 | 8 pulls, boss step Bonesnout the Unbroken (247198) at seq 50. |
| 4 | `purification` | 102 | 10 | 10 pulls, an event hold at seq 99, boss step Unbound Spirit (247231) at seq 101. |
| 5 | `bloodmane` | 47 | 5 | 5 pulls, boss step Elder Shaman Bloodmane (247209) at seq 46. |
| 6 | `behemoth` | 28 | 4 | 4 pulls, boss step Blackmaw Behemoth (247207) at seq 27. |
| 7 | `varrox` | 3 | 0 | a portal step at seq 0, boss step Varrox Bleakhoof (247234) at seq 2. |

## The bosses

The plan carries eight boss steps. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Impaan the Imprisoner (247206) | 0 / 65 | Boss step with adds 247235, 255347 and 255394 (timeout 300 s). |
| Tunnelweb Matriarch (250034) | 1 / 72 | Boss step (timeout 300 s). |
| Withermaw (247195) | 2 / 7 | Boss step with add 268865 (timeout 300 s). The skull goes on Withermaw, not only on the maggots he keeps summoning. |
| Bonesnout the Unbroken (247198) | 3 / 50 | Boss step (timeout 300 s). |
| Unbound Spirit (247231) | 4 / 101 | Preceded by a hold (up to 600 s) that defends Elder Bramblesnap until the Spirit can be attacked; the boss step has add 248781 (timeout 300 s). |
| Elder Shaman Bloodmane (247209) | 5 / 46 | Boss step with add 277474 (timeout 300 s). |
| Blackmaw Behemoth (247207) | 6 / 27 | Boss step with Clawbert (247996) as an add (timeout 300 s). The Behemoth eats Clawbert mid-fight. |
| Varrox Bleakhoof (247234) | 7 / 2 | Last boss step (timeout 300 s), after the party has been brought down to the cave by the portal step. |

**Varrox's area radius evidence.** The boss script's 40-yard number selects a target for the warning aura (spell 1246456); it is not the radius of the damage spell (spell 1246364). To check the damage spell's radius from local spell exports only, run:

```text
python3 forever/tools/varrox_area.py --effects <effects.tsv> --radii <radii.tsv>
```

The effects export needs `SpellID, DifficultyID, EffectIndex, Effect, ImplicitTarget1, ImplicitTarget2, EffectRadiusIndex1, EffectRadiusIndex2`; the radii export needs `ID, Radius, RadiusPerLevel, RadiusMin, RadiusMax` (extra columns are allowed; `--help` has a worked example). The check prints `STATIC BASE RADIUS N yd` only for one enemy-area slot of spell 1246364 with a fixed, level-independent radius; otherwise it prints `NOT CHECKED`. A static base radius is source evidence only: it does not give the hit reach after modifiers and is not a movement override.

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **The Unbound Spirit event starts by itself.** In the run of 16 December it began while the lead was still walking to its step; Elder Bramblesnap stands nearby and a living player within 15 yd is needed. The run fought Ethereal Spiders (10 kills, party minimum 63%), the encounter completed, and the plan moved on.
- **Withermaw's skull is newer than the run of 16 December.** On the newer core the party could spend the fight on the maggots, so the plan now marks Withermaw. That stretch was tried twice on its own, with no death.
- **The bring after the Behemoth.** The plan's portal step brings the whole living party to the cave and checks every landing. All five arrived; the commander stayed upstairs. No player crossing is provided.
- **Not tested.** The run of 16 December did not force a Varrox wipe or a refused bring.

## Proof

- **Proof run (2026-12-23, level 60, core 0.1.44):** 378 of 378 steps in 79 minutes, 55 of 55 pulls, all eight bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-16, level 60):** 378 of 378 steps in 82 minutes, all 55 pulls, all eight bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps; the tank never died.

## Known limits

- **One run.** This is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
