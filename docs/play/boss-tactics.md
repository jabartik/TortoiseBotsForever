---
id: play-boss-tactics
title: Boss Tactics
category: play
summary: Per-boss rules for the classic five-mans and the raids (interrupt, kill first, stay behind, avoid a blast) and the stand seats that move a party to ground the boss cannot sweep.
tags: [guide, dungeon, boss, tactics]
relates_to:
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-dungeon-reference
---

# Boss Tactics

Boss tactics are per-boss rows read once at startup, applied by a bot that has the opt-in `boss tactics` strategy in
combat. They run on the dungeons and raids in [the table below](#which-dungeons-have-rows). The raid rule engine is in the build too: a bot entering Molten Core,
Blackwing Lair, Naxxramas, Ahn'Qiraj, Zul'Gurub or Onyxia's Lair arms that raid's strategy, and a boss-fight strategy
starts and stops with each encounter. Naxxramas and Ahn'Qiraj ship raid rows; the other raids keep the fight switch and
have no shipped boss rows.

## What a party sees

- **Interrupt**: a bot that can cast its interrupt right now answers a listed boss cast (a heal, a nuke, a fear). With
  `AiPlayerbot.DungeonRunInterruptOrder = 1`, a party answers a listed cast by the first member of its rank order that
  can cast its kick; a dead, cooling-down or otherwise unable member passes it to the next one, and a claim that runs
  out without a kick moves the cast on instead of retrying the same member (see
  [Dungeon run leader](dungeon-run-leader.md#interrupt-order)).
- **Kill first**: damage dealers switch to the listed add while it is engaged; explicit orders still win. An add more
  than 40 yards away is not worth the run, and of two adds at the same priority the one chewing on a healer comes first.
  In Zul'Farrak, damage dealers outside a dungeon run focus visible Greater Healing Wards from the party's fight.
  In five-player dungeons you lead, the tank keeps the kill-first boss between casts while you have it selected and are
  fighting it. Attacking another enemy, marking a target or giving an order can change the tank's target.
- **Stay behind**: a non-tank outside melee leaves the boss's front cone/marked radius.
- **Avoid cast**: a bot inside a listed blast's radius walks out of it while the cast runs. A tank the caster is on
  holds position unless `AiPlayerbot.DungeonRunAvoidCastAll` is on, which sends every role out.
- **Charmed ally**: bots protect allies under ordinary charm when a player is in the same instance or the player leader
  is returning in a [five-player dungeon outside a bot-led run](dungeons-and-raids.md#crowd-control).
  In other groups, while a creature charms a party member, the party's area spells and harmful bolts skip that member
  (`AiPlayerbot.DungeonRunCharmYield`). A member possessed by a damage-breaking possess (Baroness Anastari's Possess)
  is the exception: damage dealers hit it with direct single-target damage only (no area damage, crowd control,
  interrupts, damage-over-time, channels or big finishers; a snare on a damage spell such as Frostbolt still counts
  as damage, a snare alone does not); below 40 % health only one damage dealer attacks it —
  the same pick for every bot, from the group alone: a melee non-rogue (warrior, paladin, shaman), else a wand user,
  else a hunter, else a rogue, never the tank or a healer — and it only auto-attacks (melee swings, Shoot, Auto
  Shot), no spell or ability. It keeps hitting down to below 25 % health; below 25 % everyone stops. When no damage
  dealer is free in a five-man dungeon the tank takes over; in a raid the party stays on the boss. Healers stay off
  it and the tank keeps the boss's place while a damage dealer is free. With only a real player as free damage
  dealer it is left to the player below 40 %. Damage-over-time
  procs from allowed hits (Deadly Poison, Deep Wounds, Ignite) can still tick on it. This works whether the setting
  is on or off.
- **Escape**: a non-tank victim of a boss that cannot be taunted uses its own way out (Feign Death, Vanish, Ice Block,
  Divine Shield), or a paladin puts Blessing of Protection on it (`AiPlayerbot.DungeonRunImmuneBossVictimEscape`). A hunter whose Feign Death would leave an enemy with nobody of the group on its threat list counts as having no way out of its own.
- **Stand seat**: the healer and casters walk to seats around the boss's anchor; a tank row keeps the tank at the
  boss. A seat is used only while it fits the fight now: ranged and healer seats stay 8–35 yd from the boss's current
  position with line of sight (a healer seat also within heal range of the tank), a melee seat inside melee reach;
  otherwise the seat is skipped, logged once (`rule=stand-skip`), and the bot fights from where it stands. A hold is
  dropped at once when the boss it was for dies or changes entry. A seat is given up after three refused moves, and
  the bot falls back to its ordinary reach. After reaching its seat the bot attacks and casts from there; the hold
  only stops further movement. In a dungeon run a stand pull gives no seat from the pull order until the fight is
  over: the party stays at the stand. Where the pull releases its members to follow the tank, the seats apply again.
- **One mover at a time**: with any of `DungeonRunTankPost`, `DungeonRunTankPostHealers`, `DungeonRunSeekAura`,
  `DungeonRunBossSpread` or `DungeonRunAuraTactics` (in a raid with `DungeonRunRaidAuraTactics` too) on, a bot obeys one boss mover per tick, in this order: survival
  (freeze, flee, avoid cast, step behind), tank post, post healer, gather (until the buff lands), the walk to its
  kill-first pick when that pick is out of reach from its seat, its seat, the spread. A lower mover waits instead of
  walking the bot back (`ai/playerbot/BossMovementOwnerPolicy.h`). All five off: each mover acts as before.

## Which dungeons have rows

| Dungeon | Map | Tactic rows | Stand rows |
|:---|:---|:---|:---|
| Ragefire Chasm | 389 | 9 | 1 (tank) |
| Wailing Caverns | 43 | 20 | — |
| The Deadmines | 36 | 6 | 45 |
| The Stockade | 34 | 1 | — |
| Shadowfang Keep | 33 | 1 | — |
| Blackfathom Deeps | 48 | 2 | — |
| Uldaman | 70 | 18 | 22 |
| Gnomeregan | 90 | 2 | — |
| Sunken Temple | 109 | 1 | — |
| Zul'Farrak | 209 | 9 | 9 |
| Blackrock Depths | 230 | 17 | — |
| Scholomance | 289 | 11 | 30 |
| Stratholme | 329 | 8 | 19 |
| Dire Maul | 429 | 6 | — |
| Hall of Thanes | 3065 | 4 (not run: map 3065 is not a boss-tactics map) | — |
| Ahn'Qiraj Temple | 531 | 7 | 28 |
| Naxxramas | 533 | 24 | 27 |

Rows run only on the maps in `BossTacticsFiveManPolicy.h` (`FiveManMap` and `RaidTacticsMap`); the four map 3065 rows ship but never arm the strategy.

A map without a row plays exactly as before. Most of the five-mans' rows are
`forever/sql/world/2026_11_29_00_tortoisebots_boss_tactics_five_mans.sql`; RFC's and WC's are their own migrations, and later migrations add and change rows.
Ahn'Qiraj's rows are `forever/sql/world/2026_11_30_01_tortoisebots_boss_tactics_ahnqiraj.sql`. Every row's boss entry
and spell id is ForeverCore's own world data (verified against the client DB2 and the world `smart_scripts`/classic
scripts); a spell ForeverCore does not carry is not listed. Fankriss' Mortal Wound 25646 is a client-DB2 spell the
classic script casts. Viscidus' self-cast Poison Shock 25993 is cast by the script but absent from the client DB2, so no
row names it; Toxin 25989 is a ground cloud, not a boss cast, and the `react` rows answer it.

### The Stockade, Shadowfang Keep and Blackfathom Deeps

These rows come from Karrz's dungeon tactics tables (his `forever-bots` branch, GPL-2.0, used with permission):
`forever/sql/world/2026_12_01_00_tortoisebots_boss_tactics_karrz.sql`, generated by
`forever/tools/karrz_tactics_convert.py`. Only spells our client data records and our table can express are
written; his trash-mob rows and the spells our table has no kind for stay out.

| Dungeon | Boss | Row |
|:---|:---|:---|
| The Stockade | Hamhock (1717) | interrupt Chain Lightning 421 |
| Shadowfang Keep | Archmage Arugal (4275) | interrupt Void Bolt 7588 |
| Blackfathom Deeps | Twilight Lord Kelris (4832) | interrupt Sleep 8399; cleanse Sleep 8399 from a party member (needs `AiPlayerbot.DungeonRunAuraTactics`, on by default) |

A boss with no row (Dextren Ward, Kam Deepfury, Targorr, Bazil Thredd, the rest of Shadowfang Keep's bosses,
Ghamoo-ra, Lady Sarevess, Gelihast, Lorgus Jett, Old Serra'kis, Aku'mai) has nothing his table counters with a
row our table can express: an instant nova cannot be stepped out of, a self-buff has no purge kind, and a summon
that is a quest NPC or an intro cameo is not a fight add.

### Trash casts in Gnomeregan, Blackrock Depths, Wailing Caverns and Ragefire Chasm

`forever/sql/world/2026_12_06_03_tortoisebots_trash_tactics_karrz.sql` (Karrz's `forever-bots` tables, GPL-2.0-or-later,
used with credit) keys the same rows by a trash creature instead of a boss: 22 new `interrupt` rows and 2
`dispel_priority` rows (Druid's Slumber, Terrify) for 18 creatures, for example the Holdout Medic's Heal and the
Ragefire Shaman's Healing Wave (the Druid of the Fang's three kicks were already in the Wailing Caverns migration). They are read with `AiPlayerbot.DungeonRunInterruptOrder`
(the rotation then kicks a listed cast at once) and `AiPlayerbot.DungeonRunAuraTactics` (the cleanse). With both off a bot
still kicks any kickable cast and puts heals and crowd control first, so the rows add the guaranteed kick of a damage
cast and the cleanse. `data/boss/karrz_trash_import.csv` lists every candidate and why a spell was dropped.

Naxxramas' base rows are `forever/sql/world/2026_11_30_00_tortoisebots_boss_tactics_naxxramas.sql`; apply `2026_12_04_00_tortoisebots_naxxramas_review.sql`, then `2026_12_05_00_tortoisebots_naxxramas_sapphiron_hide_fix.sql` and `2026_12_05_01_tortoisebots_kelthuzad_add_keys.sql`. These remove the Life Drain interrupt and obsolete fixed hide seats, and restore each Kel'Thuzad add priority to that add's own entry. Kel'Thuzad is untargetable in phase one, so encounter-keyed rows cannot activate then; the living adds' rows keep their relative priorities as types die out. Loatheb's 29234 cycle is unused by the classic script; spores spawn on its own timer.

## The tables

`ai_boss_tactic` keys a rule by map and the boss the bot is fighting:

| Column | Meaning |
|:---|:---|
| `kind` | The five-man kinds are `interrupt`, `kill_first`, `behind`, `avoid_cast` or `dispel_priority`. Raid rows also use the kinds listed in [Raids](#raids) and in `RaidKind` (`BossTacticsFiveManPolicy.h`); `FiveManMap` and `RaidTacticsMap` there give the exact maps each set runs on. |
| `target_entry` | the add or caster the rule is about; 0 = the boss itself |
| `spell_id` | interrupt/avoid_cast: the spell; dispel_priority: the aura to cleanse |
| `priority` | kill_first and dispel_priority: lower comes first |
| `param` | behind/avoid_cast: the radius in yards |
| `hp_min`, `hp_max`, `bot_aura` | optional gates (boss health band, an aura a bot must carry) |

`ai_boss_stand` is the seat set. One anchor (the boss's stop point, with the radius the boss is "at" it) holds,
per role and window, up to two sides of points:

| Column | Meaning |
|:---|:---|
| `role` | `tank`, `melee`, `ranged` or `healer` |
| `side`, `seq` | which side of the boss's lane the point is on and its order there |
| `x`,`y`,`z` | the point; `slots` bots sit on it in a line 9 yards apart |
| `window_spell`, `aura` | the point applies only while the boss casts this spell / wears this aura |
| `hold_ms`, `release_anchor` | a window seat outlives the cast up to this long, unless the boss reaches the far anchor |
| `window_signal` | `cast` (a cast-time spell) or `stopped_no_target` (a triggered cast leaves this state) |

A bot takes the side of the lane it stands on and the nearest free point there, never crossing the lane for a seat;
the party computes the same plan because the assignment is a pure function of positions. A side with more bots than
seats leaves the extra bot unseated (it keeps the reactive dodge).

## Turning it on

Bots run boss tactics when all of these hold:

- `AiPlayerbot.DungeonTactics` is on (default 1), or the bot is in a group a remote commander has bound.
- The bot is on a dungeon or raid map with rows.
- The bot has the `boss tactics` strategy in combat, which the dungeon strategy adds on that map.

`.tb run start` tours also set it. `AiPlayerbot.BossStandWholeRaid` (default 0) widens "in the fight" to both sides
in combat, so a threat wipe does not cost a bot its seat.

## Boss plans

You can change how the bots play a boss, in dungeons and raids, without asking an admin. The server's own tactics are never touched: your plan sits on top of them, and a reset only removes your plan.

**What you can set, per boss**

| Setting | Choices | What the bots do while that boss fights |
| :--- | :--- | :--- |
| Kill order | Default, Adds first, Boss first, Custom | Adds first: the damage dealers leave the boss to the tank while an add is up. Boss first: they stay on the boss and the tanks keep the adds. Custom: the order you gave for this boss's adds and the boss (addon only). |
| Area spells | Default, No AoE | No area spells. |
| Fear | Default, Never | No fear effects. |
| Other crowd control | Default, Never | No sheep, banish, shackle, sap, sleep, trap or charm. |
| Tank position | Default, Tank here | The tank holding the boss drags it to the spot where you stood when you set it. The bots at range then keep their normal distance instead of the seats that fit the old place. A boss that will not follow (it stands and casts) is fought where it stands. |

A plan can only hold something back: it never turns on something your party has switched off. A fight of several bosses (the Four Horsemen and similar) has one plan for the whole fight, and its kill order is off. A boss whose own rows already place the tank keeps that place. A tank spot is refused on another map, without a walkable route to it, or inside a known hazard.

**Whose plan counts.** The leader's plan counts for the whole group; if the leader is a bot, the plan of the player who commands it. A group without a real player has no plan. Everybody edits their own plan, and it becomes active when they become the leader. Other players' plans are not shown.

**What wins, highest first**

1. Survival and hard rules: running from a danger, standing still, avoid-cast, hold-kill, gate-hold, one-at-a-time, linked-death, needs-aura and the built-in Fankriss, Viscidus and Four Horsemen logic.
2. A live order of yours: attack, a raid mark, a crowd-control mark (the skull still yields to the tank's target; with `AiPlayerbot.DungeonRunSkullStaysOnHeldUnit = 1` the run's own skull stays while another living tank of the group holds it).
3. Your boss plan.
4. The orders a bot-led dungeon run gives by itself.
5. The server's default rows.

A change or a reset works at once, also in combat. If the preferred target cannot be attacked, the bot picks its usual target instead of standing idle. Bots do not announce the plan in chat.

**Where to set it.** In the addon, the Boss plans entry in the left menu works also outside an instance, so you can prepare before a raid. In chat, `.bot tactics` shows the bosses you changed in your instance, `.bot tactics <boss>` shows one, and `.bot tactics <boss> adds-first|boss-first|default-order|no-aoe|default-aoe|no-fear|default-fear|no-cc|default-cc|tank-here|default-spot|reset` changes it; `.bot tactics reset all` clears every plan you made. The boss is part of its name (any case; the instance you are in is searched first), its entry number, or `target`. A custom kill order can be set in the addon only. Boss plans are off by default. Set `TortoiseBots.Player.BossPlans = 1` to apply, edit or reset them. While off, your plans stay saved and the addon hides the entry.

## Raids

No raid is proven by a live run with these rules yet; raids come after 1.0. The shared raid kinds read the same table: `spread`, `tank_post`, `hold_kill`, `one_at_a_time`, `linked_death`,
`threat_successor`, `swap_on_aura`, `taunt_after_cast`, `dispel_priority`, `burn_mana`, `ranged_only`, `use_object`,
`heal_reserve`, `gate_hold`, `seek_*` (cloud and gather), `carrier` and the protection potion. The general switch, `AiPlayerbot.DungeonTactics`, is on by default. Commanded groups can also use the rules when that general switch is off. The raid rule kinds keep their own
keys, off by default except the first: `AiPlayerbot.DungeonRunAuraTactics` (the aura holds and the swap window; on by default
since 1.0 in five-man dungeons only: in a raid it also needs `AiPlayerbot.DungeonRunRaidAuraTactics = 1`, off by default
because the raid behaviour is unproven),
`AiPlayerbot.DungeonRunTankSwap` (the swap itself), `AiPlayerbot.DungeonRunTankPost` (the posts; `DungeonRunTankPostHoldSpot` enables dragging a held subject back to its post),
`AiPlayerbot.DungeonRunBossSpread`, `AiPlayerbot.DungeonRunLinkedDeath`, `AiPlayerbot.DungeonRunSeekAura` and
`AiPlayerbot.RaidReactions` (the ground-cloud dodge). Kill-first, behind and the stand seats need only `DungeonTactics`.

A `spread` row names who joins it: the ranged damage dealers always, the healers only when its `tactic_mode` is
`with_healers` (a healer is decided by its role, whatever its class), never melee or tanks. Each bot keeps the spacing
from the other members of that join set. A `tank_post` row names its tank by `priority` (0 the main tank, 1 the first
assist); when a tank swap puts that tank on the boss, it keeps the boss and the post passes to the main tank the swap
relieved, and back again on the next swap.

Ahn'Qiraj uses them for: Fankriss' Spawn of Fankriss focus and Vekniss Hatchling order, the off-tank post that waits at
the pull centre for a Spawn (after a five-stack swap the tank now on Fankriss keeps him and the other tank takes the
post), the five-stack Mortal Wound swap between the tanks, and the rear stand that keeps the tank
on the boss with melee, ranged and healers stacked behind it; and Viscidus' Glob of Viscidus focus when it shatters, the
ranged spacing (healers out: they keep their own seat), and the seat ring that holds melee at the boss and ranged and healers at distance. The toxin cloud that
the Viscidus trigger places is a ground hazard: `AiPlayerbot.RaidReactions` on makes the `react` rows walk a bot out of
it. The rows do not express everything TortoiseBots' Fankriss and Viscidus code did: the Fankriss control crew that
chains crowd control on the focus Spawn and the no-area-damage rule while Fankriss is engaged, and Viscidus' frost-hit
counter with the rank-one Frostbolt, the melee ring that follows the shrinking boss and the retreat that reads its live
melee reach, stay out until their own movement rules land. The static seat ring and the hazard dodge are what runs today.

Viscidus spread is a fallback for unseated ranged bots: a valid 18-yard stand seat owns movement before the 10-yard spread rule. Fankriss uses priority 1 (first assist), with `param=30` as its radius; the row's `slot=0` is not its tank selector. a boss swap in either direction releases the outgoing holder.

Naxxramas supplies add priorities, Loatheb's spore gather, Patchwerk threat roles, Gluth tank swaps, Grobbulus runout, Sapphiron spread, Kel'Thuzad add/post/runout rules and never-dispel Horsemen marks. It does not supply Heigan dance/platform seats, Thaddius polarity/platform/pet routing, Sapphiron ice-block hide seats, Horsemen corner seats or Razuvious mind control.

The shipped raid settings leave the rules that take over a bot's movement off. The aura rules need `AiPlayerbot.DungeonRunRaidAuraTactics = 1` in a raid.

The rows do not move a bot along a scripted path or pick a side from a charge. Heigan's section walk, Thaddius' polarity
side by charge and balcony descent, Sapphiron hiding behind an ice block, Razuvious' mind control of an understudy, and
Patchwerk's legacy soaker stances stay out until their own movement rules land; the seats and the hazard dodge are what
run today.

Known limits of the Naxxramas rows: on Loatheb every DPS kills spores, so buffed bots can kill the next spore before the
unbuffed ones reach it (no recipient coordination); and Kel'Thuzad's seats stay valid while he is within 40 yd of his
anchor, so a tank holding him off the anchor can leave a seated caster out of range (the seat holds the caster reach).

Naxxramas' spread rows retain healer participation through a corrective `with_healers` migration; Viscidus leaves healers on their seats.

## Not on ForeverCore yet

The other raids' boss rows (they arrive per raid), `add_crew`, pull gates, the seek walk-out and meet ladder, spread
ring slots, and the `BossStandEvents`/`BossStandOutranksBreathDodge` read-outs.

## Checks

- `tools/test_boss_movement_owner_runtime.py` compiles the actual claim reader and memo with controlled world queries across repeated updates.
- `tools/test_tank_post_runtime.py` checks the actual post action's rejected launches, in-flight guard and displacement retry, plus the wave lifetime state machine.
- `tools/test_tank_post_reader_runtime.py` compiles the actual post reader: a living Spawn remains its subject beyond the wait deadline, death releases its reservation, later waves restart the post, and swaps or stale/changed encounters release the old record. These tests do not exercise core pathfinding or a live raid.

- `forever/tools/test_boss_tactics_data.py` holds the RFC and WC rows to their exported facts.
- `forever/tools/test_boss_tactics_five_mans.py` holds the five-mans' spell ids to the Forever data, makes every
  shipped five-man plan boss have a row, and checks every stand row the table would load.
- `forever/tools/test_boss_tactics_ahnqiraj.py` does the same for the Fankriss and Viscidus rows, refuses the absent
  Poison Shock spell id, and keeps the melee, ranged and healer seats at their distances.
- `tools/test_boss_stand_reader.cpp` seats a multi-bot set, slides a window into its hold and releases it, and
  `tools/test_boss_stand_policy.cpp` covers the seat planner.

The Naxxramas SQL is also checked by `forever/tools/test_boss_tactics_naxxramas.py`.
