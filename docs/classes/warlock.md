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
| **Demonology** | Ranged DPS / Tanky | Heavy demon empowerment, Soul Link damage sharing, Demonic Sacrifice, and high durability. |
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
- Summons resilient demons, links damage via *Soul Link* (out of combat, and again after a demon is resummoned in a fight), and utilizes *Demonic Sacrifice* in raids.
- Maintains *Immolate* while casting *Shadow Bolt* fillers. *Corruption* upkeep runs through the shared warlock rotation.
- Against creatures, uses *Drain Life* between DoT refreshes below 25% mana if health is too low to tap and the target is
  above 15% health.
- Channels *Health Funnel* when the active demon falls below 50% health in combat, provided personal health exceeds 60%.
- Burns the *Fel Domination* cooldown to summon a replacement demon during combat if the active pet dies (Demonology kit only).

### Destruction
- Once *Curse of the Elements* is learned, keeps it on the main target. Damage dealers also apply *Bane of Agony* beside it
  to creatures above 20% health. Both take priority over *Immolate*.
- Delivers burst damage using *Conflagrate* (only while Immolate ticks with 7 seconds or less left) and *Shadowburn*.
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
- **Life Tap Safety:** *Life Tap* requires personal health above the low-health line (50% default). The urgent tap fires at or below medium mana (40% default) in combat, while top-up tapping occurs only out of combat between pulls to avoid pausing spell damage. Top-up tapping stops at 85% mana. With [Warlock Raid Rotation](../server/settings/class-behaviour.md#aiplayerbotwarlockraidrotation) enabled, the combat tap also takes priority over low-mana wanding even when the warlock could pay for two *Shadow Bolts*.
- **Wand threshold and finish:** Below `AiPlayerbot.LowMana` (default 15 %) the wand is the main damage and mana is kept for emergencies (*Fear*, *Banish*, life-saving casts); solo, a mob within three wand hits is finished with the wand instead of another nuke. Dedicated triggers stop active wanding when spells become affordable (not for intentional raid or low-mana wands) or crowd control is needed.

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
- **Pet Entry:** In a party the demon is held about 2 seconds for the tank to build a lead; a mob already on the warlock, an enemy player, a tankless party, and an explicit `pet attack` order send it in at once. Crowd-controlled and immune targets are never attacked.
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

---

## Class settings

- [Spec pet choice](../server/settings/class-behaviour.md#aiplayerbotwarlockpetbyspec) is on by default in PvE.
  Affliction and solo Demonology prefer the *Felhunter*. Destruction prefers the *Imp*. A party without a
  tank can use a *Voidwalker*.
- With [spec pet choice](../server/settings/class-behaviour.md#aiplayerbotwarlockpetbyspec), Demonology damage dealers in
  a PvE party with a tank summon the *Succubus* if they know the spell and have a Soul Shard, or the *Imp* otherwise.
  They keep either demon once it is out. Player orders take priority.
- [`AiPlayerbot.WarlockRaidRotation`](../server/settings/class-behaviour.md#aiplayerbotwarlockraidrotation): Opt-in raid rotation that keeps DoTs, curses and *Drain Soul* off targets that are about to die (bosses and the raid-utility curses are exempt), caps each raid DoT spread row at two extra targets, and taps for mana only when two *Shadow Bolts* cannot be paid for.
