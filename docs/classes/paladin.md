---
id: classes-paladin
title: Paladin Bot Guide
category: classes
summary: Complete guide to Paladin bot AI, Holy healing, Protection tanking, Retribution DPS, blessing coordination, and Judgement upkeep.
tags: [classes, paladin, tank, healer, dps, hybrid]
relates_to:
  - classes-overview
---

# Paladin Bot Guide

Paladins provide resilient group utility, customizable auras, coordinated blessings, and capable Tank, Healer, or Melee DPS performance.

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Holy** | Healer | Efficient single-target healing, emergency saves, and raid upkeep. |
| **Protection** | Tank | High AoE threat, Consecration holding, and Holy Shield mitigation. |
| **Retribution** | Melee DPS | Two-handed melee holy burst, Seal cycling, and Judgement maintenance. |

---

## What the bot does in combat

All specs: *Divine Shield*, *Divine Protection* and a self-cast *Lay on Hands* share *Forbearance*, and the core refuses another one while it is up. Every emergency self-cast stands down then, so the row falls through to its heal instead of retrying a refused cast.

### Holy (Healer)
- Casts *Lay on Hands* on party members at critical health (20% default), claiming the target to prevent duplicate casts.
- Uses *Flash of Light* as the fast heal when a wound is urgent, when *Holy Shock* is on cooldown, or when incoming melee damage would drop the target out of its band before *Holy Light* lands (while healer mana is comfortable, or on critical prediction). Uses *Holy Light* (downranked to a cheap fitting rank) on slow or stable damage across both the symmetric self/party medium band (50–70%) and the 70–90% top-up band (falling back to *Flash of Light* if no downranked *Holy Light* rank applies). Out of combat, the medium band also prefers *Holy Light* with *Flash of Light* as the fallback, and a low-mana paladin finishes its drink to the stop line before medium/almost-full top-ups (see [healer resting order](overview.md#healer-resting-order)).
- Downranks direct heals (*Holy Light*, *Flash of Light*) to match wounds per [shared downranking rules](overview.md#shared-bot-behaviors).
- In level-60 raid combat, tries *Flash of Light* first for routine healing on non-tank allies without attackers, with *Holy Light* available as a fallback.
- Casts *Holy Shock* on allies below 50% health (`LowHealth` default), and on itself through its own low-health band.
- On Forever, keeps *Oath of Light* on the group's main tank: while the oath holds, the paladin's *Holy Light* and *Flash of Light* heal that ally harder. It is kept up outside combat too (normal-priority band), so the tank has it before the pull.
- On Forever, also keeps *Light's Vigil* on the main tank while the tank is in combat, below every real heal: the next *Holy Shock* on that ally costs no cooldown. It only fires when the paladin knows *Holy Shock*.
- Weaves *Holy Strike* only when already in melee reach, without moving out of healing position.
- Deals off-spec damage (*Hammer of Wrath* on dying targets, *Holy Shock*, *Judgement*, *Exorcism* on Undead or Demon targets, *Consecration* into packs) per [healer off-DPS rules](overview.md#shared-bot-behaviors) (the `offdps` default kit, `AiPlayerbot.EnableOffSpecStrategies`).
- Casts *Divine Shield* (Bubble) when personally critically wounded.

### Protection (Tank)
- **Automatic pull-back:** A paladin who knows Judgement uses it for a ranged pull. With the default `pull back` strategy, the tank then returns to the group. The return ends at the pull position or after `AiPlayerbot.PullBackMaxReturnTime` (15 seconds).
- Keeps *Righteous Fury* up in and out of combat, and puts it straight back if it drops mid-fight.
- Normally keeps *Seal of Fury* up once it is learned (level 10): Holy damage on every swing, and an absorb while a shield is equipped.
- Taunts with *Judgement*: with Seal of Fury up it is *Judgement of Fury*, which taunts the target. The tank judges a mob it lost, and a mob hitting another party member, the way a warrior uses Taunt. While Seal of Fury is up, no *Judgement* goes on an enemy that another tank holds (a player or a bot, or the party's pet holding it), neither from the taunt rows nor from the damage rotation; a player's own order still does. Before Seal of Fury is learned, Judgement is plain ranged threat. *Hand of Reckoning* exists only as a leftover rune spell, and *Righteous Defense* does not exist here.
- Drops *Consecration* against 3 or more attackers in melee reach while above medium mana (40% default), or against 2 at 70%+ mana.
- Keeps *Holy Shield* active on cooldown for block rating and reflective holy damage, down to `AiPlayerbot.MediumMana` (40 % default); below it the mana is kept for the taunt and the stun.
- With a mana user among the attackers, keeps *Hammer of Justice* for a cast and spends none on the walk to a pull or on a runner; below the low-health line it still stuns at once. Without one, as before.
- On Forever, presses *Hammer of the Righteous* on cooldown while the target is in melee and mana is at or above the low-mana floor: a class-line holy-damage hit on the target and the enemies around it, the tank's threat button. It shares its client cooldown category with *Holy Strike*: the hammer row is the only one offered once the bot knows it, so the cheap strike can never spend the category cooldown in the hammer's face. *Holy Strike* covers a bot without the hammer (below level 40, or before the class line teaches it).
- On Forever, adds *Swift Judgement* beside *Judgement* in the same 10-yard band, listed first so it wins the tie: a second judgement on its own cooldown that needs a Seal up but neither shares Judgement's cooldown nor spends the Seal. With *Seal of Fury* up it is the tank's second taunt: it is not used for damage, only on an enemy that left the tank or hits another party member while *Judgement* is on cooldown.
- On Forever, *Templar's Bulwark* replaces *Bulwark of the Righteous*: below the low-health line in combat it casts the self absorb (a share of max health) and stands down while *Forbearance* is up, so the paladin never queues a cast the core will refuse. *Bulwark of the Righteous* is not on Forever.
- At level 60 in raids, it can also use *Templar's Bulwark* before a boss swing that would put it below critical health.
- Heals itself in the emergency bands the way Retribution does: *Lay on Hands* first at critical health (the base row), then *Divine Shield* with *Flash of Light* and *Holy Light* behind it, and *Holy Shock*, *Flash of Light*, *Holy Light* through the low band (20–50%). *Divine Shield* gives *Forbearance*, so when *Templar's Bulwark* has just applied it the bubble stands down and the row falls through to the heals. *Templar's Bulwark* keeps its absorb slot above the low-band heals, so the absorb still lands before the cast.
- Casts *Blessing of Protection* on a non-tank party member in trouble, from the class kit every spec runs: never the tank, never a target under *Forbearance*, and the cached pick is rechecked at cast time.
- The automated `.tb train` pass does not apply *Templar's Bulwark*, *Hammer of the Righteous* or *Oath of Light*: the class-line pass keys the line by spell family and spell level, and these rows have one or the other missing (*Templar's Bulwark* and *Hammer of the Righteous* carry no paladin spell family, *Templar's Bulwark* and *Oath of Light* no spell level), so a paladin bot needs `.tb learn <bot> 1311015 1328548 407632` before those rows can fire. The class spell lists are not the module's to change.
- Before it learns *Seal of Fury*, the tank can judge with *Seal of Righteousness* for ranged threat.

### Retribution (Melee DPS)
- Maintains *Seal of Command* (falling back to *Seal of Righteousness*) and unleashes *Judgement* on cooldown. After a Wisdom or Light judgement, or once its own mana is back, it puts that Seal up again. A Seal a player ordered (`do seal of ...` or `cast seal of ...`) stays for as long as it lasts, and an ordered *Judgement* is cast below medium mana too.
- When no judgement is on the target and *Judgement* is ready, opens with *Seal of the Crusader*. A miss or resist also leads back to the damage Seal. Taunts and heals have priority. With *Unsealed Wrath*, switches from *Seal of Command* to *Seal of Righteousness* at three Echoes while *Judgement* is on cooldown, then restores *Seal of Command* after the swing, if the target dies, or when combat ends. Both swaps require at least medium mana.
- Uses *Holy Strike* as its melee strike. *Crusader Strike* is not on Forever (no class can learn the client's 2537), so the strike row and its action node are compiled out; without that node's melee fallback, *Holy Strike* gets the tick.
- Fires *Exorcism* on Undead and Demon targets and instantly upon *Art of War* procs (procced Exorcism hits any enemy).
- Casts *Consecration* with two or more enemies in its reach while nobody crowd-controlled stands near, and *Holy Shock* as damage when learned and nobody needs healing.
- Casts *Hammer of Wrath* as an execute when targets drop below 20% health.
- Off-heals wounded allies (*Lay on Hands* at critical health and *Holy Light* at low health) per [off-healing rules](overview.md#shared-bot-behaviors) (the `offheal` default kit, `AiPlayerbot.EnableOffSpecStrategies`). *Blessing of Protection* on an attacked ally is in the class kit, so every spec keeps it even with the off-spec kit off.

<details>
<summary>Judgement upkeep in groups</summary>

When enabled, paladin bots coordinate to maintain *Judgement of Wisdom* and *Judgement of Light* on bosses, elite targets and the tank's target inside a dungeon or raid while the target has at least 25% health:
- **Assignment:** Retribution paladins maintain *Judgement of Wisdom* while a healer or caster of the group is short of mana (from below 70% until all are above 85%; otherwise they judge their damage Seal); Holy paladins maintain *Judgement of Light*. A second non-tank paladin takes the unassigned debuff.
- **Protection:** In a five-player dungeon, a tank can backfill *Judgement of Wisdom* if no non-tank paladin can take it and `AiPlayerbot.ProtPaladinDungeonWisdom` is on.
- **Timing:** Debuffs are refreshed when 4 seconds or fewer remain.
- **Mana Gates:** Everyone needs at least medium mana; a healing paladin needs 50% mana and judges only while nobody is below the medium-health line (see [Combat settings](../server/settings/combat.md#aiplayerbotmediumhealth)).
- **Player Paladins:** A player's judgement is respected until it is due for refresh.

</details>

---

## Custom abilities

- **Holy Strike:** Forever's paladin melee strike, the Retribution strike and Protection's strike below level 40 (or before the bot learns *Hammer of the Righteous*; the two share one cooldown category).
- **The Art of War:** a proc that lets *Exorcism* hit any enemy instead of only Undead and Demons.
- **Templar's Bulwark:** Forever's Bulwark, a self absorb worth a share of max health that also applies *Forbearance*; the Protection tank uses it below the low-health line. **Bulwark of the Righteous:** Not on ForeverCore yet.
- **Crusader Aura:** Not on ForeverCore yet.

---

## Utility & interrupts

- **Blessings Coordination:** Coordinates blessings across party classes (*Kings*, *Might*, *Wisdom*, *Light*). Each paladin assigns one blessing per member, and multiple paladins stack distinct blessing families. Buff claims prevent duplicate casts. Holy healers never re-buff mid-fight; blessings are an out-of-combat job, and routine blessings wait when mounted and riding behind a mounted moving leader so the paladin stays mounted. *Blessing of Salvation* and *Blessing of Sanctuary* are Not on ForeverCore yet.
- **Manual Blessing Assignment:** [`.bot blessing`](../play/commands/bot-panel.md#blessings) sets, per paladin, the blessing each class gets; classes left on `auto` keep the coordination above.
- **Hands & Blessings:** Casts *Blessing of Protection* on non-tank allies facing physical danger in every spec, Protection included. The pick skips a tank, a target already carrying the blessing and one under *Forbearance*, so the cast is not refused; the cached pick is rechecked against the same rules at cast time, because *Forbearance* can land after the pick. Also casts *Blessing of Freedom* on rooted tanks (Holy) or rooted allies (other specs), for a root or a real slow, never a dazed one. The protection pick reads each party member's own attackers (health first), so an ally beaten by a creature outside the bot's usual threat scan is still covered. On Forever the rows cast *Blessing of Freedom* itself; the Turtle *Hand of Freedom* does not exist there.
- **Auras:** Holy runs *Concentration Aura*, Protection runs *Retribution Aura*, and Retribution runs *Sanctity Aura*. In raids, the first paladin bot in the fight auto-swaps to *Fire* or *Shadow Resistance Aura* on applicable bosses, then drops it out of combat. [`.bot choice`](../play/commands/bot-panel.md#choices) orders one aura per paladin instead; the spec upkeep and the raid swap both stand down.
- **Cleansing:** Uses *Cleanse* and *Purify* to remove poisons, diseases, and magic debuffs from self and allies.
- **Stopping casts (all specs):** *Hammer of Justice* stops the cast of the paladin's target, whatever `AiPlayerbot.InterruptAllowStun` says. A paladin tank also stops the cast another enemy within its range aims at a party member. It is held while a party bot has a kick ready and in reach for that cast, on bosses and stun-immune enemies, and on an enemy that is not in combat yet. It has no mana floor of its own: it costs less than a *Judgement*. Two bots never take one cast.
- **Crowd Control & Stuns:** Casts *Hammer of Justice* to stun dangerous casters or runners. *Repentance* interrupts with no humanoid restriction and also covers an assigned or automatic (`auto cc`) CC target; *Turn Undead* covers assigned-CC undead only.
- **Solo Survival:** Solo paladins with mana at or above the low-mana line (15 default) stand their ground and heal through combat rather than fleeing when outnumbered.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever paladins on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Holy / Protection / Retribution) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Holy** | Healer | `31 / 7 / 13` | Holy Shock, Divine Favor, Illumination, Holy Power, Light's Vigil. |
| **Protection** | Tank | `0 / 35 / 16` | Holy Shield, Reckoning, Shieldsworn, Iron Creed, Swift Judgement. |
| **Retribution** | Melee DPS | `12 / 8 / 31` | Seal of Command, Repentance, Vengeance, Champion of the Light, Sanctified Judgement. |

---

## Class settings

- [`AiPlayerbot.HolyPaladinMeleeWeave`](../server/settings/class-behaviour.md#aiplayerbotholypaladinmeleeweave): Controls whether grouped Holy paladins walk into melee of non-raid targets to weave *Holy Strike* and *Seal of Wisdom* when no urgent heal is needed. On by default.
- [`AiPlayerbot.PaladinJudgementUpkeep`](../server/settings/class-behaviour.md#aiplayerbotpaladinjudgementupkeep): Controls whether paladins coordinate to maintain Judgement of Wisdom and Judgement of Light on eligible targets. On by default.
- [`AiPlayerbot.ProtPaladinDungeonWisdom`](../server/settings/class-behaviour.md#aiplayerbotprotpaladindungeonwisdom): Enables Seal of Wisdom on five-player dungeon trash before Seal of Fury is learned and allows the tank to backfill Judgement of Wisdom when no non-tank paladin can own it. On by default.
