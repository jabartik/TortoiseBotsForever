---
id: classes-warlock
title: Warlock Bot Guide
category: classes
summary: Complete guide to Warlock bot AI, DoT spreading, demon summoning, Soul Shard economy, Life Tap, and class abilities.
tags: [classes, warlock, dps, ranged, pet]
relates_to:
  - classes-overview
---

# Warlock Bot Guide

Warlocks provide sustained Shadow and Fire DPS through curses, damage-over-time (DoT) spells, demon summons, Healthstones, and crowd control (*Fear*, *Banish*).

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Affliction** | Ranged DPS | Multi-target DoT spreading and Drain Life sustain. |
| **Demonology** | Ranged DPS / Tanky | Demon damage, Soul Link damage sharing, and Demonic Pact. |
| **Destruction** | Ranged DPS | Fire burst damage, Incinerate nukes, and instant Conflagrate explosions. |

---

## What the bot does in combat

Warlocks skip automatic *Curse of Agony* on their current target at 20% health or less in ordinary PvE fights.

### Affliction
- Applies and maintains *Curse of Agony*, *Siphon Life*, and *Immolate* on primary targets. *Corruption* upkeep runs through the shared warlock rotation.
- Adds *Curse of the Elements* beside *Curse of Agony* on a boss above 60 % health when the warlock is above 30 % mana and another party member deals magic damage (below level 30 only a mage counts), no warlock has cursed it with Elements yet and no curse was chosen with `.bot choice` or a curse row.
- Spreads *Corruption*, *Siphon Life*, and *Immolate* across secondary attackers under the AoE strategy.
- Channels *Wrack* between DoT refreshes; while it channels, *Corruption*, *Siphon Life* and *Bane of Agony* tick faster.
- Uses *Life Tap* (own health) to replenish mana.
- With *Demonic Sacrifice* learned and no pet talent that needs the demon (Soul Link, Master Demonologist), summons and sacrifices the Imp out of combat for its shadow damage bonus; it keeps the buff up, summons no new demon while the buff runs, and keeps a player's pet order.
- When dealing damage against creatures, saves *Drain Life* for low health. Channels *Drain Soul* at or below 20% enemy
  health for shards.

### Demonology
- Level-60 damage dealers in raids use their demon for damage and *Soul Link*. *Soul Link*, *Master Demonologist*, and *Demonic Knowledge* each keep the raid demon from *Demonic Sacrifice*.
- Maintains *Immolate* and *Corruption*. Level-60 damage dealers in PvE use *Soul Fire* while a temporary *Decimation* aura is active, with *Shadow Bolt* as the regular filler.
- Against creatures, uses *Drain Life* between DoT refreshes below 25% mana if health is too low to tap and the target is
  above 15% health.
- Channels *Health Funnel* when the active demon falls below 50% health in combat, provided personal health exceeds 60%.
- Burns the *Fel Domination* cooldown to summon a replacement demon during combat if the active pet dies (Demonology kit only).

### Destruction
- Once *Curse of the Elements* is learned, keeps it on the main target. Damage dealers also apply *Bane of Agony* beside it
  to creatures above 20% health. Both take priority over *Immolate*.
- Uses *Conflagrate* in the last 3 seconds of its own *Immolate* at level 60 in PvE, and in the last 7 seconds elsewhere. It reapplies *Immolate* after the aura drops.
- Casts *Bane of Havoc* on the healthiest second mob by health percentage when two or more are in spell range.
  The main target needs at least 30% health and the second at least 40%. The second must be free of crowd control
  and of the warlock's own Agony or Doom. The warlock waits until its active Havoc expires before casting it again.
  Agony, Doom and Havoc share a Bane slot, so Agony spread leaves a Bane in place.
  A Curse such as *Curse of the Elements* can run alongside a Bane.
 - Casts *Incinerate* as the primary nuke (extra damage while Immolate ticks) and *Shadow Bolt* before Incinerate is learned and against fire-immune enemies. Channels *Rain of Fire* on packs of 3 or more clustered enemies. *Shadowburn* fires through the shared warlock rotation on dying targets.
- Against creatures, channels *Drain Life* below 25% mana when health is too low to *Life Tap* and the target is above 15% health, so health returns above the tap floor and mana recovers without falling back to the wand.
- Checks *Rain of Fire* every half second. It cancels the channel when fewer than two enemies it can damage have been fighting the group inside the blast for 1 second, or when a mob under the party's crowd control enters the channel's reach. *Rain of Fire* is not started while an enemy the group is not fighting yet stands inside the blast plus 2 yards. While it runs over enough enemies, the warlock's own Life Tap, mana recovery items and a new *Rain of Fire* wait; a player's order and low-health items still go.

<details>
<summary>Soul Shard harvest and Life Tap safety</summary>

- **Shard Harvest:** Warlocks harvest Soul Shards organically with *Drain Soul* when targets drop to at or below 20% health. Bots keep up to 5 shards and destroy excess shards out of combat. With `AiPlayerbot.PartyHealthstones = 1` (default `0`), a grouped warlock keeps one more than its group size, between 5 and 8.
  Outside raids, warlocks who know *Rain of Fire* wait until one or two enemies remain before using *Drain Soul*.
- **Life Tap Safety:** Level-60 Demonology and Destruction damage dealers in PvE tap at 55% mana or less in combat, or at the configured medium-mana line if it is higher. Paying the health cost must leave at least half their maximum health. They can use *Drain Life* below 25% mana when this check blocks a tap. Other warlocks use the medium-mana line (40% default), or the two-*Shadow Bolt* rule with [Warlock Raid Rotation](../server/settings/class-behaviour.md#aiplayerbotwarlockraidrotation) enabled. Top-up tapping stops at 85% mana out of combat.
- **Wand threshold and finish:** Below `AiPlayerbot.LowMana` (default 15 %) the wand is the main damage and mana is kept for emergencies (*Fear*, *Banish*, life-saving casts); solo, a mob within three wand hits is finished with the wand instead of another nuke. Dedicated triggers stop active wanding when spells become affordable (not for intentional raid or low-mana wands) or crowd control is needed.

</details>

<details>
<summary>Demonology and Destruction raid priorities</summary>

These are the warlock combat rows in priority order. Rows provided by the pet, CC, buff, boost, curse, and AoE strategies require those strategies to be active. A learned spell still needs a legal target, enough resources, and a ready cooldown. Casts can also be held by range, threat, crowd control, or encounter rules. Values below are the rows' priorities before these checks.

| Priority | Shared rows and gates | Spec-specific rows and gates |
| :--- | :--- | :--- |
| 90 | Voidwalker *Sacrifice* at critical owner health (20% default). | |
| 51–40 | Felhunter *Devour Magic* purge (51) or cleanse (50), healer *Spell Lock* (47), *Spell Lock* (46 or 42), *Death Coil* (45) or its healer and snare rows (44, 43), stop wand for CC (43), *Banish* (42), *Fear* (41), *Seduction* (40), and *Shadow Ward* (40). CC and interrupts need an eligible target. | |
| 29–22 | Wands at 29 if holding aggro in a real raid group. Checks *Rain of Fire* at 23 to cancel an unsafe or mostly empty channel. Sends the demon at 22 when it has an eligible target and passes the pet holds. *Shadow Trance* gives the instant *Shadow Bolt* priority 22. | |
| 21–19 | *Drain Soul* at 21 on targets at 20% health or less, with bag space and fewer than five shards by default. The rotation setting lowers it to 19, limits it to fewer than two shards and skips bosses. At 20 the bot tries *Shadowburn* on targets under 20%, *Rain of Fire* on safe packs of at least three, and ready trinkets on the periodic boost check. *Amplify Curse* needs its talent. *Inferno* needs two or more attackers, the spell, and an Infernal Stone, then passes a one-in-three roll. With AoE, secondary DoTs and curses are generally 19. Manual curse rows take priority at 20, or 21 for spread. | Demonology attempts *Fel Domination* at 20 when petless, then has a Voidwalker summon at 19. Destruction's preset learns *Shadowburn*. |
| 15–12 | Stop wand at 15 when normal casts are affordable and the wand is no longer needed for low mana or threat. *Life Tap* and saved curse choices run at 12. | Demonology offers *Elements* at 12.5 if its Curse slot is free, a boss is above 60%, mana is above 30%, and a nearby group caster benefits. *Agony* runs at 12. Destruction offers *Havoc* at 13, *Conflagrate* at 12, and *Elements* at 12, with *Agony* at 11.5 when the Bane slot is free and the target is above 20%. *Havoc* needs a main target at 30% or more and an eligible second target at 40% or more. |
| 11–9 | *Corruption* at 11 while the target is above 20% and the bot's own aura is missing. *Health Funnel* at 11 with a pet below 50% and owner above 60%. *Recklessness* at 11 once *Elements* is up and the warlock has a free Curse slot. Wands at 10 below the mana reserve (15% default). Imp *Blood Pact* and *Fire Shield* upkeep run at 10 and 9. | Both put *Immolate* at 11 if their own aura is missing, spread at 10, and use *Drain Life* at 9 when below 25% mana, a tap is unsafe, and the target is above 15%. Demonology adds secondary *Corruption* and *Soul Link* at 10. |
| Default | The filler runs when no higher-priority action can go. | Demonology uses *Soul Fire* at 2 during *Decimation*, then *Shadow Bolt* at 1. Destruction uses *Incinerate* at 5.6 and *Shadow Bolt* at 5.5. The optional spell-school switch can use *Searing Pain* from the Shadow Bolt filler against shadow immunity or at least 10 percentage points of extra fire damage by default. |

The optional raid rotation setting adds a 35% main-target and above-50% spread health gate, with boss and utility-curse exceptions. A raid group can have up to two extra affected targets per spread row. The usual aura cap is 16. The level-60 damage dealer *Life Tap* rule works with either value of that setting.

</details>

---

## Custom abilities

- *Rain of Fire* respects the 50% [party threat back-off](overview.md#shared-bot-behaviors) before casting.
- In party fights against ordinary enemies, *Rain of Fire* comes before filler once at least three enemies in the blast are [held by the party](overview.md#shared-bot-behaviors) and the warlock can afford the cast.
- Without a living tank present, warlocks use the usual *Rain of Fire* rules.
- The warlock can move the blast away from a controlled enemy and still hit three. An enemy outside the fight can still stop the cast.
- **Dark Pact:** Not on ForeverCore yet (the Forever build compiles the row out).
- **Dark Harvest:** Not on ForeverCore yet (the Forever build compiles the row out).
- **Power Overwhelming:** Not on ForeverCore yet (the Forever build compiles the row out).

---

## Utility & interrupts

- **Demon Summons:**
  - *Voidwalker:* Tanking demon that taunts with *Torment* in solo or tankless play and shields the warlock with *Sacrifice* in emergencies; grouped with a tank it never taunts.
  - *Imp:* Raid pet providing *Blood Pact* stamina buffs and ranged fire support.
  - *Felhunter:* Utility pet casting *Spell Lock* for ranged interrupts and *Devour Magic* for offensive and defensive dispels.
  - *Succubus:* CC demon casting *Seduction* on humanoids, a marked one or, with `auto cc` on, one of the pack (never a dotted one).
  - **Demon spells are bought:** the core gives a demon only its first spell (*Firebolt*, *Torment*, *Lash of Pain*, *Devour Magic* rank 1). Every other rank and ability — *Seduction* (level 26), *Spell Lock* (36), *Fire Shield*, *Blood Pact*, *Sacrifice*, *Suffering*, *Consume Shadows* and the rest — is a Grimoire sold by the demon trainers, and the bot pays for it from its own purse (a quarter of the price stays behind). A free pool bot with a live demon buys the best book its demon is missing, *Seduction*, *Spell Lock* and *Devour Magic* first, then the damage, taunt and survival rows, then the rest, and uses it on the demon at once. It walks to a demon trainer for it the way it walks to a mount vendor, or buys when one is within 150 yards. Only the top rank the demon's level allows is bought, so a rank is never paid for twice. A pool warlock is made with the books of its level (its demon gets them in the bot's first hour of play); after that nothing is taught for free: a bot too poor for the book waits. A bot grouped with a player does not shop; it buys once it is back in the pool.
  - **Imp Fire Shield:** the imp casts *Fire Shield* on the group's main tank while the tank lacks it (its own autocast shields only the warlock).
  - **Default Demon:** the usual summon order is *Felhunter*, *Succubus*, *Voidwalker*, then *Imp*, skipping any
    summon the warlock has yet to learn. Every demon except the Imp needs a Soul Shard, so a petless warlock without
    a shard summons the Imp. Petless PvE warlocks can summon during combat, and live demons stay out during combat.
    A manual `pet <demon>` strategy or a [`.bot choice`](../play/commands/bot-panel.md#choices) order takes priority.
    In PvE, [spec pet choice](../server/settings/class-behaviour.md#aiplayerbotwarlockpetbyspec) takes priority over
    the usual summon order.
  - **Demon Order:** [`.bot choice <bot> pet <imp|voidwalker|succubus|felhunter|auto>`](../play/commands/bot-panel.md#choices) picks the demon per warlock. Out of combat the warlock summons it over the current one; the spec pick, the solo Voidwalker upgrade and the chat `pet <demon>` rows stand down. Every demon but the Imp needs a Soul Shard unless the bot has the item cheat; without one it keeps its demon and says so once. The dungeon run's Seduce needs a live Succubus.
- **Spawn Placement:** A newly summoned demon that appears more than 30 yards away, more than 5 yards above or below the warlock, or out of the warlock's sight is moved beside the warlock once. A normal summon is left alone, and a replacement demon is checked again.
  - **Pet Entry:** Level-60 Demonology and Destruction damage dealers send their demon as soon as the raid is fighting the target. A player's wait or pull order and encounter, crowd control, and immunity gates still apply. Other grouped demons usually wait about 2 seconds for their tank.
- **Healthstones & Soulstones:** Creates a Healthstone out of combat when it holds none, and only while a Soul Shard is spare (the first shard goes to a missing Soulstone). With party sharing enabled it hands its own Healthstone to each party bot that has none (bots only, same map, within 40 yards, out of combat; the item really moves, and the warlock then makes its own again), so the bots use it at low health in a fight under the normal healing-potion rules. With sharing enabled, the warlock keeps up to 8 shards to cover the party. Drain Soul on trash refills them. It stones one target out of combat, prioritizing the party healer, then the tank, then the leader (a real player when nobody else fills a role). Each warlock keeps one stone up at a time; a second warlock stones the next target. `nc +ss self`, `nc +ss master`, `nc +ss tank` or `nc +ss healer` pins the target instead (a role nobody fills falls back to the default order). A Healthstone is carried one per rank, so the hand-over is one per bot. Set `AiPlayerbot.PartyHealthstones = 1` to enable the hand-over. You can order a Healthstone with `.bot service <Name> conjure healthstone`. A player gets theirs by trade: open a trade and the warlock puts a Healthstone in its side by itself (making one when it has none and a shard to spare, otherwise it says so), and casts the Soulstone on you when you have none; Soulstone items cannot be traded, so the buff is what you get.
- **Weapon Stones & Buffs:** Conjures and carries *Spellstones* (Affliction/Demonology) or *Firestones* (Destruction) in bags. Maintains *Demon Armor* (*Demon Skin* fallback) and *Unending Breath* on self and party while swimming.
- **Curse Overrides:** Defaults to spec-appropriate curses (*Curse of Agony* or *Curse of the Elements*; second warlocks in raids cover *Recklessness* over Shadow). On Forever *Curse of Doom* is named *Bane of Doom*; the bot answers to the Classic name, so the `doom` order and the *Curse of Doom* rows cast it as before. Players can order one curse per warlock with [`.bot choice <bot> curse <shadow|weakness|elements|agony|doom|tongues|exhaustion|recklessness|auto>`](../play/commands/bot-panel.md#choices) (GameMasters can also use `.tb strategy`). On Forever *Curse of Shadow* was merged into *Curse of the Elements*, so the `shadow` and `elements` orders both cast that one curse and an order saved as `shadow` keeps working. An ordered curse replaces the bot's own curse in the same slot — one Curse (Elements to Weakness and back) or one Bane (Agony to Doom) — instead of waiting for the aura to expire, and goes through even on a target at the debuff limit because the swap keeps the count flat; the automatic pick leaves a running curse alone. On Forever a Bane and a Curse each keep their own slot per warlock, so ordering a Bane leaves the bot's running Curse in place, and ordering a Curse (Elements, Weakness, Tongues and so on) leaves the automatic *Curse of Agony* running beside it. A saved order wins over a stale panel row that names another curse in the same slot, on the main target and on spread targets alike, and two rows for one slot do not fight: the curse already up keeps it, so the bot never swaps one aura back and forth. Exhaustion snares runners. Curse claims prevent duplicate picks on the main curse rows.
- **Crowd Control:** Casts *Fear* on assigned CC marks (skipping undead, mechanical, or already controlled targets; off in dungeons, raids, and real-player groups unless that bot holds the `aoe fear` strategy, set with [`.bot strategy`](../play/commands/party-actions.md#strategies) `+aoe fear` and cleared with `-aoe fear`) and *Banish* on Demons and Elementals (assigned marks, and with `auto cc` on — the default for a real player's party — also on one demon or elemental of the pack (casters first): a loose one, in a pack of three or more also one on the tank that nobody means to kill now, see the [rules](../play/commands/party-actions.md)). Damage dealers leave a banished mob for the tank's target or the next valid one. Area spells avoid targets near CC marks.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever warlocks on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Affliction / Demonology / Destruction) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Affliction** | Ranged DPS | `35 / 11 / 5` | Siphon Life, Shadow Mastery, Nightfall, Wrack, Pandemic. |
| **Demonology** | Ranged DPS / Tanky | `10 / 36 / 5` | Soul Link, Master Demonologist, Demonic Sacrifice, Demonic Knowledge, Demonic Pact. |
| **Destruction** | Ranged DPS | `7 / 11 / 33` | Conflagrate, Ruin, Shadowburn, Incinerate, Shadow and Flame. |

<details>
<summary>Level-60 presets and Forever spell data</summary>

The build table in [TbTalentsPure.h](../../forever/src/host/TbTalentsPure.h) follows [talent-builds.csv](../../forever/data/waterys/talent-builds.csv) and the [exported trait tree](../../forever/data/waterys/talent-trees-70959.csv). Both presets spend all 51 points. The Demonology tree requires *Demonic Sacrifice* before *Soul Link*, and *Soul Link* before *Demonic Pact*. Destruction invests in its fire filler and already has Improved Life Tap. The supplied damage measurements do not isolate a talent change.

| Spec | Spending order and rank |
| :--- | :--- |
| Demonology | Unholy Power 5, Demonic Energies 2, Fel Vitality 3, Master Summoner 2, Demonic Sacrifice 1, Improved Sayaad 3, Demonic Brand 3, Fel Domination 1, Soul Link 1, Demonic Knowledge 3, Demonic Embrace 1, Master Demonologist 5, Improved Corruption 5, Demonic Pact 1, Suppression 5, Decimation 2, Bane 5, Improved Imp 3. |
| Destruction | Bane 5, Aftermath 5, Cataclysm 3, Shadowburn 1, Ruin 5, Conflagrate 1, Agonizing Flames 3, Fire and Brimstone 3, Bane of Havoc 1, Shadow and Flame 5, Incinerate 1, Suppression 5, Demonic Embrace 5, Improved Life Tap 2, Fel Vitality 3, Demonic Aegis 2, Demonic Sacrifice 1. |

- The [spell audit](../../forever/data/spell-audit/class-spells.csv) shows separate Curse and Bane families. *Bane of Agony* starts at level 8, *Bane of Doom* at 60, and the merged *Curse of the Elements* at 20. *Bane of Havoc* is Destruction's talent spell 1225228. *Demonic Energies* replaces Improved Stones in the Demonology preset, and *Agonizing Flames* replaces Demonic Swiftness in Destruction.
- The [trainer and rank export](../../forever/data/spell-audit/chain-spells.csv) has *Shadow Bolt* through rank 10, *Life Tap* through rank 6 at level 56, *Searing Pain* through rank 6 at 58, and *Soul Fire* ranks at 48 and 56. *Conflagrate* has six ranks and *Incinerate* has three. The [talent mapping](../../forever/data/waterys/talents-detail.csv) and trait export also show *Decimation*, *Demonic Knowledge*, *Demonic Pact*, *Fire and Brimstone*, and *Shadow and Flame*. Passive talents take effect through the core.
- The audit lists *Chaos Bolt*, *Shadowflame*, *Metamorphosis* and its forms or attacks, *Ritual of Doom*, *Hellfire*, *Fel Armor*, *Summon Incubus*, and the Felguard engraving. These have no automatic cast in the two raids' kits. The line and engraving entries alone give no evidence that the bot can learn those spells. *Bane of Doom* is available by player order, while *Searing Pain* is a school-switch fallback. The [full spell audit](../developers/data/spec-audit-warlock.tsv) lists the other unused rows, including passive talents and engraving records.

</details>

---

## Class settings

- [Spec pet choice](../server/settings/class-behaviour.md#aiplayerbotwarlockpetbyspec) is on by default in PvE.
  Affliction and solo Demonology prefer the *Felhunter*. Destruction prefers the *Imp*. A party without a
  tank can use a *Voidwalker*.
- With [spec pet choice](../server/settings/class-behaviour.md#aiplayerbotwarlockpetbyspec), Demonology damage dealers in
  a PvE party with a tank summon the *Succubus* if they know the spell and have a Soul Shard, or the *Imp* otherwise.
  They keep either demon once it is out. Player orders take priority.
- Level-60 raid Demonology runs the spec pet choice before combat, usually *Succubus* with a shard or *Imp* without one. Destruction's raid summon is the *Imp*. Existing player pet choices take priority.
- Once one warlock covers *Elements*, a second with a free Curse slot can apply *Recklessness* alongside their Bane.
- Automatic aura trinkets for level-60 Demonology and Destruction in raids use the [offensive cooldown rules](overview.md#shared-bot-behaviors). Mana and defensive trinkets use their own thresholds.
- [`AiPlayerbot.WarlockRaidRotation`](../server/settings/class-behaviour.md#aiplayerbotwarlockraidrotation) adds DoT, curse and shard-harvest limits plus a spread cap of two extra targets per row. Its two-*Shadow Bolt* Life Tap rule applies to the other warlock builds and levels.
