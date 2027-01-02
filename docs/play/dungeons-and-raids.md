---
id: play-dungeons-and-raids
title: Dungeon & Raid Tactics Guide
category: play
summary: How companion bots fight in ForeverCore instances, including pulling, crowd control, interrupts, hazards, wipe recovery, loot and the GameMaster run leader.
tags: [dungeon, raids, tactics, pulling, cc, wipes, instances, loot]
relates_to:
  - play-commands-party-actions
  - play-dungeon-reference
  - play-known-limitations
  - server-settings-dungeons-raids
---

# Dungeon & Raid Tactics Guide

A bot party on **ForeverCore** fights with the same class AI it uses in the open world: it assists, interrupts, crowd-controls, loots and follows. This page covers what works inside instances, the orders that help, and the parts that are not built yet.

## Before you go in

- The server must be built with the bot engine (`TORTOISEBOTS_SLICE1=ON`) and the module enabled.
- Your party is made of your own characters (`.bot add <Name>`, four by default; `TortoiseBots.Player.MaxBots` allows up to 39), hired companions, and free bots that joined you if the server runs a pool.
- Bring a tank and a healer. A bot picks its role from its talents; a protection warrior, a protection paladin or a bear druid tanks, a holy/restoration bot heals.
- Everything in the instance, including the loot rules below, applies to bots in your group. A free bot that is not grouped with you is not yours to order.

## Pulling

If the dungeon leader logs out during a fight, bots bound to that leader keep attacking and healing while enemies attack the party or its pets, without starting another pull.
Damage to the party or its pets between instant shots can keep the bots fighting while an enemy is still engaged.
Logout grace starts after five quiet seconds. Idle enemies can extend that wait to 30 seconds. Rejoining ends it at once.

When you open a fight without a boss in a five-player dungeon you lead, your tank sticks to the enemy you hit for up
to eight seconds.
Its first landed swing or damaging ability on that enemy ends the priority, even if the swing is fully absorbed.
Misses, evades, immune swings and damage reflected by a shield or a block leave the priority in place.
The tank gives up its opening target if the enemy dies, evades or is charmed, or if a known shut door or another
approach rule bars the route.
A brief pause before retrying its movement preserves the target.
The tank can leave to fight an eligible enemy attacking the healer and return to your target within the same eight seconds.
Helping you below 60% health, attack orders, pull orders and marks take precedence.
If you open on an encounter boss or one is fighting a party member or a nearby party pet, the usual target priorities apply.
In a boss fight, a damaging ability on the opening enemy or the eight-second limit ends the opening preference.
The tank can pick up the opening enemy from a targetless start. It starts swinging in melee range with line of sight and can
still taunt and interrupt without changing targets.
During the opening, the tank can stop another enemy's cast if the enemy is within melee reach and the interrupt is ready.
Bots stay in combat while a living enemy is attacking a party member within 40 yards of them.
In five-player dungeons you lead, bots retry their usual target choice sooner after losing an enemy, including while
approaching it on their own. They still respect ordered movement, the opening wait and crowd control.
If ranged damage kills the first enemy during the tank's approach, the tank can look for another enemy within half a second.
Heals, shields and buffs keep their full pause.
In a five-player dungeon you lead, when you attack a boss the dungeon plan says to kill first, damage dealers stay on your target. The tank stays with the boss while it can reach it or already holds it. If the tank switches to a helper attacking the healer in melee, it keeps that target while the helper is still attacking the healer in melee.
In a player-led five-player dungeon, bots treat enemies attacking a friendly, active escort within 25 yards of the leader as attackers of the party.
In a player-led five-player dungeon, the bot tank can leave enemies it already holds to help the non-tank leader below 60% health or under attack by at least three enemies, giving a healer below 40% health first priority and taking a clear route of up to 40 yards while staying with any boss it already holds.
When distance, sight or pathfinding rules out emergency help, the tank can still pick that enemy normally.
While holding a boss in that emergency, the tank can use a ready taunt on an enemy attacking the healer or leader.
The tank keeps attacking the boss and skips taunts that require moving or target an enemy already ruled out for rescue.
Warrior tanks holding the boss during that emergency skip Charge and Intercept.
After your pull ends, an idle tank in your dungeon party (up to five) waits five seconds, then walks toward the nearest enemy attacking the party if it has a complete, safe route. Your orders and marks take priority.
While its taunt recovers, a tank can switch to an enemy on a healer or caster within 25 yards once every four seconds
if its threat lead is secure or its current enemy is at 10% health or less. The route must avoid crowd-controlled
enemies and sleeping packs. A tank holding a boss does not leave it for a loose enemy. Opening targets, dungeon
stand rules and pull holds still take priority. The four-second pause starts after the tank successfully switches targets.

| You want | Order | What happens |
| :--- | :--- | :--- |
| Open a pull | `pull` | The tank attacks. With `AiPlayerbot.RangedPull = 1` it opens with a ranged weapon before closing in. |
| Start the fight without an order | *(automatic)* | A tank bot can pull a nearby target when the party is alive, out of combat and its healer has enough mana. |
| Pull around a corner | `pullback` (addon action) | The tank pulls from range and runs back to your spot; the party waits for it. |
| Abandon a pull | `end pull` | Cancels the pull. |
| Give the pull time | `pull 5`, `pull ranged`, `pull body` | Sets the opener or a wait in seconds (up to 60). |

The pull waits are `AiPlayerbot.PullDpsJoinDelay` (10 seconds before damage dealers join an ordinary pull) and, for a pullback, `AiPlayerbot.PullBackMaxReturnTime` (15 seconds for the tank to come back) plus `AiPlayerbot.PullBackDpsJoinDelay` (5 seconds before damage dealers join). If the tank cannot return in time, the pull ends and the party can fight. An automatic pull by a tank kit uses the same return leg, so the pack comes to the group instead of being fought where it stands.

While it waits, a bot moves out to casting distance on its own side of the enemy, never to a spot or along a way that would wake an enemy that is not fighting yet, and not through the enemy it is waiting on. With no such spot it stays put.

In a five-player dungeon you lead outside a dungeon run, ranged bots and healers look for a firing spot they can reach without waking an idle group. If a walk is refused and no clear spot is available, they stay put, keep their target, and try again after two seconds, or sooner if the target changes or moves more than three yards. A hunter who cannot see the target can still switch to melee if no walk was refused. Your attack orders and enemies attacking that bot bypass this check.

In a five-player dungeon you lead, hunter bots step out to spots within 27 yards of the living tank, counting height, or move closer if already farther away. This limit applies while a living tank is in the same dungeon instance.

With `TortoiseBots.Player.KeepClearOfIdle = 1` (the default), in a five-player dungeon you lead outside a dungeon run:

- Ranged bots and healers look for a way to flee without waking a sleeping group.
- Mage bots skip a Blink whose path or landing would wake a sleeping group.
- Hunters check the whole step out of their dead zone and prefer clear spots closer to you or the healer.
- When a sleeping group blocks every walk, the bot stays and tells you once at that spot.

Your orders and a healer's walk to a party member take priority.

The same setting limits chases in any five-player dungeon you lead.

- Tanks and melee damage dealers hold their ground for up to six seconds from the party's first damage dealt or taken if the target is over 8 yards from you and the tank and an idle enemy is within its waking range plus 5 yards of that target. Additional packs share the original deadline for bots already in the fight.
  - Bots can approach an enemy attacking a living party member below 60% health.
  - When an enemy comes within 8 yards of you or the tank, the wait ends for that fight.
  - A landed melee hit on a living party member ends the wait even when fully absorbed.
  - Outside boss fights, tanks and melee bots can skip the wait for visible shooters on a path clear of sleeping groups.
  - Bots stop their own chases and walks toward enemies during the wait. They can attack from where they stand.
    Healing, escapes, following and direct orders still work.
- Tanks and melee bots stop a chase, charge or leap toward a non-boss if it takes them farther from you, past 20 yards, and the way or landing would wake an idle enemy.
- They stop chasing runners past 20 yards even when the way is clear. Bots can slow, stun or shoot a runner in reach from where they stand.
- When a chase is held, tanks and melee bots pick the nearest enemy they can approach. If none is available, they stay near you, keep their target, and can still attack in range. They can take a runner again when it comes within 15 yards of you.
- Bosses, your attack orders and target marks bypass the chase limit. A tank still uses its usual rules for picking up adds and protecting party members.
- Bots can help a party member under attack within 8 yards of the enemy, even near a sleeping group. If the enemy attacks from farther away, tanks and melee bots only walk or charge if the route and landing leave sleeping groups alone and the landing is within 20 yards of you. Bots stop a chase when it no longer meets those checks. The limit moves with you. Recent attacks count for five seconds, even if they deal no damage.
- Outside boss fights, melee bots can walk past 20 yards on a clear route to a stationary shooter you both see.
- After ten seconds of refused approaches, a melee bot tries a reachable enemy in the same fight or stays near you.

With `TortoiseBots.Player.HunterDeadZone = 1` (off by default, a trial switch), in a five-player dungeon you lead outside a dungeon run:

- A hunter bot too close to shoot, while another member holds the enemy, looks for points around the enemy when it cannot step back.
- After three attempts it fights in melee, or walks at most 8 yards into melee reach.
- With stay, hold position or your attack order it does not move in any new way.

## Swimming with the party

- Bots use the swimming pose in deep water even when they stop moving. They wade where a ledge makes the water shallow.
- Bots keep the swimming pose through shallow water while moving, wade when they stop there and walk when they reach shore.
- With Water Walking, bots show the swimming pose underwater and the walking pose at the surface.
- When a reach or follow in water cannot move, the bot can try other actions.
- With no ground route, bots swim toward allies in water, checking the line for walls, shut doors and ledges.
- In a five-player dungeon you lead, a follower outside combat joins the nearest reachable point within 5 yards
  of your recorded swim, including from a wet ledge.
- One clear sight line is enough for the short entry. The follower can rejoin the next reachable recorded swim point.
  It checks the whole line before swimming directly to you when you are in sight or there are no swim points left ahead.
- Between fights, a follower can skip a blocked leg via a reachable water point, even just after joining your swim.
- After a straight swim, the follower counts the latest visible point ahead within three yards of where it arrived.
  If there is none, or the swim was cut short, it counts consecutive points within three yards of the leg it swam.
- The follower keeps the latest 120 track points, including after you leave the water. If it catches up while you are
  still swimming and in sight, it starts a fresh route at your current position.
- A nearby swim point stays available as an entry while the follower is still ashore.
- Walls, shut doors, exits, hazards and idle enemies can block a leg. After 10 seconds without 2 yards of progress,
  the follower can retry past the blocked leg or try a water entry.
- The retry timer keeps counting while you fight if the follower is out of combat and has an active swim track.
- Once you are ashore, dry followers walk to you when they can and keep using points ahead until they reach the last swim
  point or a later dry step.
- Once their swim leg ends, followers can use your checked shore exit even if your last swim point is hidden.
- After a swim shortcut, followers go straight to your recorded shore exit when the way is clear.
- A follower within follow range and in sight stops beside you. It tries an entry there only if you are in water deep enough
  to swim and the follower still needs to enter it.
- A swimming follower stays at your depth on a dive and can resume your route after coming up for air.
- A bot in combat without a target tries a clear swim toward its fighting leader before asking for a ground route.
- A bot standing in shallow water can use a checked entry into deeper water or take a step up or down to rejoin the group.
- While you swim, swimming followers skip formation moves and wait in the water if the next leg is blocked.
- A follower on the bank can join a newer point within eight yards if it is over three yards closer than the first pending wet point.
- A follower under water whose dry party member is up to 60 yards away straight, while the path is more than twice as long, swims up to the surface and straight to the nearest walkable edge at most two yards above the water when the line is clear and the edge leads on foot to the party member's side; it looks toward the party first, tries a few edges at most, and tries again after 3 seconds once the bot or the party member moved more than 5 yards; then it follows as usual. A formation station, loot or a new follow order waits while a climb-out runs, for at most 10 seconds.
- Out of combat, a swimming party bot on follow, stay or guard can use your clear exit within 60 yards, even if it started walking around the pool. Other movement waits during the climb and resumes if the route is blocked or you move away before the climb starts. A follow order given during the climb takes effect when it ends.
- For five seconds after you enter deep water, dry followers within 20 yards head only to your last dry edge.
  They dive when you are more than four yards past it and the entry is clear, even if ordinary follow has a short route.
  After that, they try your recent entry if the ordinary route is missing or more than 1.5 times the direct distance.
- If the straight walk to the edge is blocked, followers can walk a route of up to 25 yards to it before diving.
  The edge must be dry, with no liquid above its floor. The checked drop down to the water is at most 14 yards.
- Recent hits or a reachable enemy stop a follower's dive while it is still on land. A stay order takes priority.
- A follower already in the air finishes its dive if you change maps.
- Bots skip or stop a dive after you when their follow target is another party member.
- A follower stuck on a bank can enter the water on a short, clear downhill route to your swim trail. Usual waits apply.
- Healers cast from the water as soon as the patient is in spell range and in sight.
- A bot coming up for air waits for a full breath before following again, even when a healer is on the way to a dead party member.

With `AiPlayerbot.FollowPlayerWaterTrack = 1` (off by default), followers in dungeons with the breath watch remember your last
120 yards in and out of water. While you swim, a follower that would swim after you or falls more than about 8 yards
behind uses your route in place of ordinary follow and formation. It aims about 5 yards behind you at the depth you swam.
Once you have been dry for a second, a swimming follower follows your recorded route ashore. If it cannot reach the route,
it tries surfacing up to three times while you are ashore. If it spends five seconds with your route ready, no route movement
underway and more than 8 yards to go along it, it returns to ordinary follow for ten seconds before trying your route again.
Starting to move on your route restarts that count. If the route gives the bot no move, it tries ordinary follow immediately.
Shut doors stop the follower, as do idle hostile packs it can see from
the part of the route where it would pass them.
Fighting, a stay or attack order, or a stun interrupts the route. After the fight the bot rejoins at the nearest point it
can reach. After coming up for air, it waits until its breath is full, then swims down to within about 5 yards of where you
are now if the water between you is clear.
If that swim is blocked, the follower can take a clear route to a recent point on your trail while you stay still.
A follower near you underwater stays there until its breath runs low.
The follower finishes escaping lava or other damaging liquid before it tries to follow your route.

## Fleeing enemies

- `TortoiseBots.Player.RunnerGuard` is off by default. With it on, bots use the runner guard in five-player dungeons when their master is a player in the group and they are outside an active dungeon run.
- Damage dealers prioritize enemies that can flee below 30% health and use available slows or stuns. Bots and pets stop chasing a runner near an unpulled group. Bots in range keep attacking from where they stand.
- The tank stays with the other enemies. Bots obey a player's attack order.
- Active dungeon runs use `TortoiseBots.Run.RunnerGuard`.
- Mages trying to slow a runner more than 10 yards away go straight to Frostbolt.

## Crowd control

- In a five-player dungeon without a bot-led run, bots avoid harming a party member under creature control, that member's
  pet, or a pet under creature control itself when a player in the party is in the same instance or the player leader is
  returning after dying inside.
- Bots stop swings, Auto Shot, wand shots and queued strikes aimed at the controlled member, and skip area or multi-target attacks that would hit them.
- Bot pets stand down during the charm, and other bots keep fighting hostile creatures, preferring the charmer when they can attack it safely.
- Bots may use ready crowd control that deals no damage, such as Polymorph, Fear or Sap.
- A controlled bot lets the creature drive it, and it still counts as alive for wipes while it is alive.
- Normal targeting and pet stances resume when the charm ends.
- While a party member has a possession that ends when their health drops, bots use the usual rules for breaking it.

- Bots use their own class control: Polymorph, Sap, Shackle Undead, Banish, Hibernate, Freezing Trap and fear effects. A bot keeps damage off a unit it is holding. In a dungeon you lead, a hunter does not walk far to trap a target you did not mark or order: at most 8 yards, and never past a sleeping group.
- `cc <mark> [bot]` puts a crowd-control mark on your target and `cc clear` removes it (see [Party Actions](commands/party-actions.md)).
- By default (no switch needed), bots check a cylinder of the spell's blast radius plus 2 yd (including the target's combat reach) before casting an enemy-area spell, cone, or chain jump (Flare does no damage and is exempt; Frost Trap, Magma Totem and Fire Nova count with their 10, 8 and 10 yd, Fire Nova around the fire totem) and skip it if it would hit damage-breakable crowd control or held CC marks (5 yd margin for wandering Polymorph or confuse effects) or any unpulled hostile or neutral enemy (except a tank's own-position areas such as Thunder Clap, Consecration, Whirlwind, or Swipe, direct player orders such as `do blizzard`, and neutral mobs on emergency Frost Nova or Psychic Scream while hit in melee). Running area channels (Blizzard, Volley, Rain of Fire, Hurricane) check every 0.5 s and stop if breakable CC enters (with 2 yd hysteresis on the start limit) or if no fighting enemy stands inside for 1 s (player orders get a 3 s target grace); you can still call AoE off with `aoe`.
- Two related switches ship off (`0`) in `aiplayerbot.conf`: `AiPlayerbot.AoeIgnoresLooseTrash` lets the AoE threat cap ignore loose non-elites attacking non-tanks (unless the caster is below medium health), while leaving the CC and unpulled-enemy checks on; `AiPlayerbot.AvoidAoePackGuard` keeps bots stepping out of hostile ground effects from walking into or past unpulled packs (plus 2 yd), and does not gate area-spell casts.
- Pets follow their owner's target. A hunter's pet and a warlock's demon are part of the fight.

## Interrupts and dispels

The addon's `interrupt` action picks one party member that can interrupt the current cast and sends it. The engine also interrupts on its own when a dangerous cast is in progress (`AiPlayerbot.InterruptIgnoresThreat`, `AiPlayerbot.InterruptAllowStun`). Healers and hybrid bots dispel what their class can dispel.
In five-player dungeons you lead, Kick, Pummel and Shield Bash can pass the threat limit when they can stop the enemy's
current cast, including when bots target a different enemy to interrupt a heal.

## Hazards

In five-player dungeons, bots use a ground aura on them to find a damaging cloud left by a defeated enemy.
They take the shortest checked way out they find on their floor, clear of unpulled enemies.
The tank draws its target out when it can. Melee can fight from a clear side, and healers and ranged bots keep clear.
If the only way out is past the ledge line, bots check for other damaging clouds along that route before taking it.

Bots step out of harmful ground effects automatically. `AiPlayerbot.AvoidCreatureAuras` (on by default) also covers listed
creature auras and mines. `AiPlayerbot.AvoidAoePackGuard` (off by default) checks that the way out stays clear of unpulled
enemies. A bot with no clear way out tries moving towards a party member standing clear. If it finds no safe route, it
stays and can keep casting. Some boss mechanics need specific movement, such as kiting, jumping or spreading out.

Bots ignore their own ground spells and harmless allies' spells. An opponent's cast of the same spell still poses danger.

Bots can keep their escape destination from a cloud or trap in player-led five-player dungeons and in five-player runs.
A walk headed for the chosen safe spot is held until the bot arrives, the spot becomes harmful or time runs out.
In player-led five-player dungeons, bots can leave overlapping creature auras in one walk.
They prefer routes that avoid entering or re-entering creature pulses and movement rings.
If the creature route check blocks every direction, they try the first eligible exit again.
A ground cloud's radius sets how far above and below it can deal damage in those parties.
Bots check each creature pulse by horizontal distance, including the bot's combat reach, and by height.
They check for pulses when choosing an escape destination and during the walk, including when leaving a cloud or trap.
Mine and spin escapes keep their usual reaction timing.

For Gnomeregan's Dark Iron Land Mines, a tank holding a pack waits until the walk fits in the arming time left (about 2.5
seconds at normal speed), then steps out before the mine can fire and draws its target along. Other bots step out as soon
as they detect the mine. The stand-pull leash, fight tether, follow and chase keep bots out of live mines on the same level.
The stand-pull check uses the route the bot will walk, including a straight line when no navmesh path is found. It allows
walks out of the ring. Leash and tether walks are checked twice a second and stop if a mine appears on the route or a root
causes an unsafe change of route.

- When firm hazard avoidance and keeping the dodge landing both apply, bots also check for other hostile ground clouds
  on ordinary walks. Healers use their usual movement rules for those clouds.
- If a follow slot is inside a cloud, a follower covered by this rule stops at the first clear spot within reach and sight of the leader, or at the last clear spot before the cloud. The follower can continue when the cloud clears or the leader moves.
- At dispatch, the rule lets a tank in combat or a melee bot facing a target too deep to reach from clear ground walk into the cloud.
- A melee walk aimed into a cloud tries up to four clear positions within reach of its target.
- A melee bot that can already hit its target from clear ground stays there if its flank or rear position is in a cloud.
- Ordinary walks share one cloud check per bot update, covering ground effects up to 50 yards away.

## Following and catching up

- When you walk through a dungeon portal, a bot of your party that stands within 40 yd of it walks in after you, into your copy of the dungeon; one the dungeon does not take (its level, another instance lock) stays outside and you are told why. One that is farther off, in a fight or told to stay waits outside: `.bot summon <Name>` brings it, and a message names followers still out of portal reach after combat. After a server restart, or when you log out and add the bot again, a bot starts with its saved settings: it can stand on a `stay` that was saved with them, even when you said `follow` since. That stay no longer counts as your order: the bot walks through the portal after you, and follows you again when a dungeon run ends. Say `stay` again to keep it there. A bot that falls behind is never teleported into an instance by itself; use `.bot summon <Name>`.
- A party bot of a real player that was just added with `.bot add` and is waiting to be placed is brought into your dungeon once per login by the same summon, when its party, level, lockout, free place, quiet copy, arena, battleground and bench rules allow it. When they do not, one chat line gives the reason and what to do, and the bot keeps its controller where it stands.
- A nearby follower stops eating or drinking to take the portal into a five-player dungeon you lead.
- A bot that gets into a fight on the way to the portal can try again when the fight ends.
- The notice tells you which followers are too far from an entrance, including bots away on an errand.
- Followers that fall far behind mount up when `AiPlayerbot.BoostFollow = 1` (on by default).
- In a five-player dungeon party of only bots, a stuck follower with no floor underfoot can drop up to 14 yards onto
  the lead's recent route if it is within three yards horizontally and the way is clear.
  The follower dismounts first if needed.
- Between fights in a dungeon you lead, bots on foot try to catch up if they are over 20 yards away or over six yards
  above or below you and have not come two yards closer in three seconds.
- Bots keep walking to their formation places while making progress and finish gathering within their allowed range.
- In a five-player dungeon you lead, distant followers can walk around a bend that first leads away from you as you wait.
  A leg starting within ten yards still needs to finish within five yards of you. Idle enemies can stop the walk.
- In a five-player dungeon you lead, a follower within 40 yards tries your recorded steps and can replace a long walk with a checked shortcut up to 40 yards.
- If the ground route fails, a follower tries your recent steps.
- When the mesh confirms part of a refused route past a floor lookup miss, a follower can walk that part and try a new route from there.
- In five-player dungeons you lead, the follower then tries a route another bot in your group just walked.
- Next it checks for a safe route starting two to five yards to either side.
- Each route still needs to be safe to walk, including at shut doors and unsupported drops.
- Bots can use a nearby walkable surface to keep walking or stop in place when the floor check misses it.
- In dungeons and raids you lead, bots can cross up to 20 yards without floor and drop up to eight yards toward
  someone they follow, fight, heal or raise. The landing must be on that unit's level, with no shut doors, magma
  or exits in the way. A drop through the air needs clear sight. A fully walkable slope can pass where its edge blocks sight.
- The follower checks again after two seconds or when you move a yard, and whispers once after ten seconds without a way.
- With `TortoiseBots.Player.ReturnThroughPortal = 1` (off by default), living party bots that were moved to you outside can
  follow you back into the same five-player dungeon copy from beyond 40 yd. They wait for combat to end and use the portal
  that lands closest to you. Stay orders, other trips, guild orders and dungeon entry rules still apply.
- Standing beside an instance exit that takes whoever stands in it, you do not lose your bots: they keep their follow and formation spots outside it, and follow you out when you leave.
<span id="closed-doors"></span>

- In a five-player dungeon you lead, bots move a blocked formation or follow spot toward you, using your spot if needed.
- If separated by a shut door, bots take a clear route around it or wait and tell you once. You can use `.bot summon`.
- Bots resume following when the door opens.
- In Blackrock Depths, followers in your party use the open Giant Doors even while their invisible barrier is shut.
- A healer does not walk through a shut door to raise somebody. She takes a clear way if there is one.
- If there is none, she says once for each death that a shut door is in between, and goes when the door opens.
- Bots do not walk or chase through a shut door to reach an enemy. They take enemies they can reach instead.
- An enemy that comes through is fought, and a caster who can see and reach it from where it stands may cast.
- A shut door beside the route does not stop bots from keeping formation as you walk.
- Bots check the route to you when they leave a formation spot on another floor.
- Bots can swim along a clear route even when a nearby door is shut.
- A nearby shut door still allows the usual recovery for bots stranded off the dungeon route.
- <span id="places-beside-a-sleeping-pack"></span>In a dungeon, raid or the open world you lead, once you stand still (about a second), a bot does not take a formation place within a sleeping pack's aggro range plus 2 yd that the pack can see: it takes a clear place behind you (2 yd back, up to 10 yd, spread from the others, off walls and ledges, on its own ground, with a route that wakes no sleeper), else the side of you away from the pack, else stays where it is beside you while you stand and can keep drinking, eating or buffing; a walking player or a follower out of station reach keeps following. Bot-led runs, battlegrounds, stealthed bots and fights are unchanged; in the open world only packs at most 5 levels below the bot count, and not one whose range you are standing in yourself.
- A follower far behind on foot does **not** stop before a skipped pack: `AiPlayerbot.DungeonFollowHoldBeforePacks = 0`.
  Clear the pack or walk back for the stragglers.
- In a narrow corridor, let the party bunch up before the next pull; the engine has no special anti-aggro hold.

## Dead bots

1. Raise a dead bot where it lies with `.bot revive <Name>` or `.bot revive all`; add `here` to bring it to you. A party member, a healer or a spirit healer can also raise it.
2. If a commanded bot stays dead in a dungeon, it releases after 180 seconds and comes back at the instance entrance. You can release and walk back in too.
3. A dead lead bot does not end the run. The bots come back by themselves once the fight is over, and after 180 seconds with the lead bot still dead the run pauses (`.bot run resume` goes on).

- After you die in a five-player dungeon you lead, living bots stay inside and raise fallen party members where they
  safely can. After you release, walk back into the dungeon while the healer raises bots inside. A dead bot inside accepts
  a party member's resurrection at once while you are a ghost or on your way back, and releasing does not interrupt a cast
  that raises another party member.
- In a dungeon you lead, bots revived at the entrance walk back in short checked legs, even when the path search finds only part of the way.
- A shut door or a living hostile creature that could see and wake on the next leg makes the bot wait. The bot checks for enemies again within ten seconds.
- A bot can still follow its own living player inside the same copy. The wait before leaving ends when you return,
  spend ten minutes alive outside, leave the party, log out, enter another copy, or give a follow, summon or leave order.
- If a bot releases outside, it walks to the door and revives inside while you are a ghost or in the same copy. It waits at the entrance until you are alive inside and its first leg is clear.
- If the bot cannot reach a known door within five minutes, it uses that door to revive inside.
- With no door on the ghost's map, it can revive at a dungeon entrance after five minutes.
- Before reclaiming outdoors, bots check the routes and wander areas of enemies that move on their own or follow a leader.
- If you are more than 100 yards away when a bot reclaims outdoors, it waits in place and catches up as soon as the usual teleport checks pass, without the 10-second sight wait.
- If you are dead or a ghost, the bot waits where it revived and defends itself. The wait ends when it catches up, you are alive within 100 yards, you give an order, or 60 seconds pass.
- A healer can still walk to a dead party member along a route it has checked for enemies. It only reports a stall when it
  can move.
- During that wait, bots can also step out of harmful ground effects. Automatic walks to loot wait until the hold ends.
- Bots that reclaim underwater can refill their breath at the surface and keep waiting there. They can also escape magma.
- A bot that uses its soulstone or ankh on its own outdoors waits under the same rules.
- A waiting bot near the dungeon portal you used can still follow you through it when the entry checks pass.
- A dead bot can be revived by a player, a healer or a spirit healer. `.bot summon` on a dead bot says what helps; a released ghost farther than 60 yd (or a map) from you, with no enemy within 60 yd of you and not in a dungeon or raid, is brought to you and raised there by the same rules and wait as `.bot revive`.
- A **commanded** bot whose body lies in a dungeon with nothing raising it releases after `TortoiseBots.Slice.DeadBackstopSeconds` (180 seconds) and comes back at the instance entrance. The same goes for a bot of yours in your own party, even after you leave that copy, once nobody of the party is fighting and no boss encounter runs. A raise being cast on the bot holds the release until the cast lands, for at most 15 seconds longer.
- A GameMaster can raise a bot directly with `.tb revive`.
- Free bots (not commanded by you) handle their own death: they release, run back as a ghost and reclaim their body.
- When you lead the party, a healer with someone to raise skips automatic buff walks and can still buff allies in range.
  The healer checks the way before asking for mana. If the remaining walk fails to get at least 10 yards shorter for
  30 seconds, the healer says so once and keeps trying. A gap of more than 10 seconds between route checks restarts
  that timer. The healer names the dead party member. If the healer gets stuck on the way to your body in a dungeon,
  your message also reminds you that you can wait for a raise or release and come back in. The message about bots
  far behind gives summon advice only while you are alive.
- **A party led by a real player (five-man dungeon):** an out-of-combat healer walks to a dead member even far away (for you this holds up to 1500 yards; you first, then the nearest), never through a pack that would wake; it says in party chat when it is low on mana or cannot find a path to the body, once per death. A blocked path is checked again without walking when the body or the pack moves. For another fallen party member, the healer checks a still-blocked path again after 20 seconds. If a pack stops the walk, the healer waits 10 seconds unless an enemy in the way dies. A body close behind a wall counts as reached only when the healer can see it or a path of at most 12 yards leads to it; otherwise it tries a spot around the body that sees it. A body still down after 300 seconds releases whatever fights, unless a bot raiser whose present target is that body is coming nearer or casting its raise (a player merely nearby never cancels it). When you lie dead with nobody able to raise you, your bots still give you up to 60 seconds to release. A body it finds no way to does not hold the healer back: it follows you meanwhile. When no healer sets out to raise you, bots revived at the entrance wait there until you are alive and their first leg is clear (or you use `.bot summon`). Bots waiting at the entrance do not pull enemies. Outdoors (also in a raid group in the open world) a bot of yours never comes back at its body while an enemy there would wake on it: it walks its ghost to a free spot within reclaim range and revives there, and with none it waits as a ghost and says so in party chat (one line for all who wait). After five minutes of waiting it comes back to life at the body's graveyard, at no cost, when no enemy stands there; else it says the line once more. A bot that dies near a graveyard while your character is alive releases, unless a bot healer can raise it (it does not wait for you to). In your group outdoors a bot does not use its soulstone or ankh while an enemy is near, and may lose it by releasing. With `AiPlayerbot.PlayerGraveyardRevive = 1` (off by default), when you are alive and out of a fight at the graveyard and such a ghost has no free spot, it comes back at the spirit healer and goes on with you; that costs it 25 % durability on everything it wears and carries, and resurrection sickness only with `TortoiseBots.World.BotResurrectionSickness = 1`. Your `corpse run` order sends it back to its body, and `.bot revive` still raises it where you may use it.
- If a walk to raise someone is refused at launch, the healer waits two seconds or until either one moves two yards.
- After you release in a five-player dungeon you lead, bots get two seconds to release once the wipe is confirmed.
  They wait while a member is still fighting and give a fallen member up to 30 seconds from your release to use their
  own resurrection. A healer who already released at the entrance does not count as a raiser, and the release still
  starts when you are already back inside alive. If a surviving member at the bodies still holds the release or 15
  minutes pass, the usual individual waits apply. Bots revive at the entrance inside your copy, even if the dungeon's
  graveyard is outdoors.
- A bot already alive at the graveyard follows you into that copy within 60 seconds of your return. If it cannot enter,
  it tells you why once. Use `.bot summon` to bring it in. Logging out or entering another copy cancels the return.
- While you are dead and have not released in a five-player dungeon you lead, living bots in your instance follow the healer 5 to 10 yd behind on the way to raise you.
- Before the first leg, the healer gives the bots up to 60 seconds per death to come within 30 yd.
- Once the healer sets out, she keeps the same fallen member and takes the next safe leg when the previous one ends or
  breaks off.
- Both the healer and the bots following her check whether their route would wake a sleeping enemy, including around corners. An enemy out of waking range, on another floor outside that range, or with a wall blocking sight along the route does not stop the walk.
- If a safe path ends at least 30 yd closer to your body, the party walks it and the healer checks again from its end.
  A part that makes no headway for 30 seconds is read again. After three attempts without getting closer, the healer
  says she cannot reach you. Waiting for mana or for companions to catch up does not count against those attempts.
  A fight or your order to stay does not count either while she stays within 3 yd of that part: the 30 seconds then start
  anew. If she ends up farther off, the next part uses up an attempt, until she has come 30 yd nearer.
- The healer keeps using a place she found to cast from while the fallen party member's body stays within 1 yd of where
  she found it.
- If the healer has been searching for more than 20 seconds, she tells you once that she is still looking.
- If no way is found, the server logs the start, body and best path endpoint, the distance left, the path type, and why
  the places around the body were refused.
- If the healer's way is blocked, the bots gather beside her. The healer checks again within 15 seconds and names the nearest enemy blocking the way and its distance in the same party message, once per place.
- If the healer finds no path to you, she also checks again after 15 seconds and walks when she finds a safe way.
- If your path is blocked, the healer can take a clear path to another fallen member while living bots follow her.
- Your order ends the group walk for that death. After a follow order, the healer can resume raising alone
  after one minute if the path is clear.
- **Release inside a dungeon:** the bot comes back at the instance entrance. In Scarlet Monastery and Uldaman it comes back at the door nearest its body, so a wipe in the Library does not raise the party in the Graveyard wing. A party's bots all use the same door: the first bot to release fixes it, nearest the party leader's body, for that party and instance for that wipe (at most 90 seconds, and dropped as soon as a member is alive and out of combat for 10 seconds; a disband drops it too, while a member leaving or a new leader does not change it); other dungeons keep the instance's own entrance. City of Dalaran, the Drowned City, Blackmaw Hold, Alcaz Prison, Ruins of Lordaeron, the Shaper's Terrace, Krol'dok Stronghold and the Hall of Thanes name no entrance in the game's own data; a party you command releases there at the dungeon's own way-in landing.
- **Uldaman:** bots use the front entrance after a death if the Echomok Door is shut or missing in their copy.
- **Body in a dungeon, ghost outside:** the ghost walks to the door on its own map whose destination lies nearest its body and steps into the instance.
- **Five minutes in an instance without reaching the body:** the bot revives at the dungeon entrance (and is alive when it arrives, not a ghost).
- **Stopped corpse run:** a ghost that makes no headway toward its body for 60 seconds is moved a step toward it and keeps running. The spirit healer is used only after a long dead time (ten minutes with failed runs, twenty minutes always) or when little is lost (already resurrection-sick, badly damaged gear, or three failed runs in a row).
- The `corpse run` order (or a whisper) sends the dead bot's ghost back to its body now instead of waiting for its master to resurrect it.

In a run with a real player, the run says in your chat when the lead bot dies or the whole party of bots is dead, when it pauses by itself, and when it ends by itself, with what to type. A dead lead bot no longer ends your run: the bots first come back by themselves once the fight is over, and after 180 seconds with the lead bot still dead the run pauses (`.bot run resume` goes on).

## Loot

- Hired bots with looting disabled (`AiPlayerbot.HireLoot = 0`, the default) give up their Group Loot turn while in the corpse's map instance, even if they are dead or too far away to open it. Eligible group members can take ordinary items and then skin the corpse. Money and rolls follow the usual rules.
- Bots in your group take part in the group's loot rolls. They roll for gear they can use; a bot does not Need an item just to fill a bag.
- A bot checks every open roll at its next voting interval, including multiple items on the same corpse. It passes if it cannot identify an item.
- A bot's own walk to loot in a dungeon or raid never ends in or passes through the waking range of an idle pack nobody has pulled: it drops that corpse for itself and goes to the next one at once (a won-roll item it still has to fetch waits 20 seconds and is tried again while the corpse is there); a walk under way is re-checked once a second and stops when a patrol comes into the way. A player's, commander's or the run's own loot order keeps its walk, as does the open world.
- `AiPlayerbot.RollBadItemsWithPlayer = 0`: bots do not roll Need on items that only fill an empty gear slot while a player is in the group.
- A bot that wins a roll while its bags are full keeps the win: the item stays on the corpse or chest reserved for it, the bot throws out grey or white junk to free the slot (never green or better items, quest items, tools, ammo, reagents it uses, keys, bags or an order's stock), and comes back to loot it. If nothing may go, it tells its master the bags are full and retries while the corpse lasts. Bots left on their own (autonomous alts) throw nothing out.
- A GameMaster can inspect a bot's bags, equipment and recent rolls with `.tb bags`, `.tb snapshot` and `.tb lootlog`.
- Mages and warlocks can conjure food, water and healthstones. `.bot service <bot>` reports what a bot knows; `.bot service <bot> conjure <food|water|healthstone>` orders it. The addon's trade verb moves items between you and a bot.

<a id="run-leader"></a>
## The run leader

At a marked boss door, the lead bot gathers within 1.5 yd of the point and the other bots within 3.5 yd.
During every 30-second boss-door retry, the lead bot must gather within 1.5 yd and the other bots within 3.5 yd (in a raid within 10 yd) on the inside, including after a walk back from a wipe. A player only has to be inside and within 20 yd.
Once the lead is in place, followers standing too far away for 3 seconds are sent to the point one at a time.
If the boss is down, the door gather ends on the approach step or the boss step.

The run leader walks a stored dungeon plan with your party. Players use it with `.bot run` in the game chat:

```text
.bot run list
.bot run start [<plan>]
.bot run status
.bot run pause|resume|stop
```

- `.bot run start` binds your party first when you command no group yet. The tank is normally a bot. If the server enables the [player-tank guide](dungeon-run-leader.md#player-tank-guide), you can tank yourself while the run shows you the way.
- `.bot run start [<plan>] lead=player` lets you lead: you walk and the tank bot pulls near you. The player-led mode is on by default (`AiPlayerbot.DungeonRunPlayerLed`).
- GameMasters can also drive a bound bot party with `.tb run start <LeadBot> <plan>`; see [Commander](commands/commander.md#bot-led-dungeon-runs).
- Plans live in the world database (`ai_dungeon_plan`, `ai_dungeon_step_unit`). `.tb plan <plan> check <character>` (GameMaster) checks that every unit of a plan can be found in a fresh instance.
- The run pulls, fights, loots, opens doors and regroups. If a plan gets stuck at a step, use `.bot run status` to see why.
- When bots cannot use keys for your party, the run tells you who has the key at the start and waits at the locked door for a player to open it before continuing on its own.
- While the run waits at a shut door, you can order your bots to attack enemies on your side.

See [Dungeon run leader](dungeon-run-leader.md) for the full command set and route fields.

## Raids

No raid is proven by a live run; raid work comes after 1.0. Upper Blackrock Spire has no plan of ours.

Administrators can use the [raid checklist](../server/before-a-raid.md) to prepare a run on a test server.

- Generic raid behaviour runs: assist, tank assignment, healing, dispels, hazard avoidance and loot.
- **Universal raid survival is behind `AiPlayerbot.RaidReactions` (off by default).** With it on, every bot runs out with a bomb, flanks a dragon's breath, splits a stacked caster line, rotates off a Four Horsemen mark at three stacks and steps out of environmental hazards. Nothing is tied to one boss: a dragonkin target, a known bomb spell, the Four Horsemen marks and group distance are the data.
- **The rule engine runs on five-man and raid maps; the rows decide what a fight does.** The shared kinds (interrupt, kill-first, hold and gate holds, linked death, damage holds, freeze, flee, dispel ranking, tank swap, taunt-after, tank post, stand seats, use object, seek, spread, burn mana, ranged-only, anchor, heal reserve, protection potion and threat caps) are in the build. Deadmines, Uldaman, Zul'Farrak, Scholomance, Stratholme, Ragefire Chasm and Wailing Caverns ship interrupt, kill-first, stay-behind, avoid-cast and stand-seat rows. Naxxramas and the Temple of Ahn'Qiraj ship raid boss rows (`ai_boss_tactic`); the Ruins of Ahn'Qiraj, Molten Core, Blackwing Lair, Onyxia's Lair and Zul'Gurub have no boss rows yet. See [Boss tactics](boss-tactics.md).
- Two player orders do exist: `.bot raid tankface` steps the tank the boss is holding one pull away from the raid so the boss's front turns off it, and `.bot raid douse` uses the Eternal or Aqual Quintessence on a rune within 5 yards of the bot. `.bot raid status` reads back the raid work a bot runs. The automatic rune walk and douse triggers remain absent; see [Party Actions](commands/party-actions.md#raid-tactics).

## Dungeon guides

The [dungeon reference](dungeon-reference.md) lists all 34 five-player dungeon plans; a plan that has had a full run to its end also has a guide, which says whether that run counts as a proof:

<!-- BEGIN generated: dungeon-guides -->
- [Gnomeregan](dungeons/gnomeregan.md): five legs, 81 pulls and four bosses, with proof from an earlier route.
- [Uldaman](dungeons/uldaman.md): the fourteen legs, the 63 pulls and the bosses' tactic rows, proven at level 47.
- [Sunken Temple](dungeons/sunken-temple.md): the eight legs, 102 pull groups and six bosses, with proof from an earlier route at level 54.
- [Razorfen Downs](dungeons/razorfen-downs.md): the three legs, the 59 pulls and the three bosses, proven at level 40.
- [Razorfen Kraul](dungeons/razorfen-kraul.md): the nine legs, 124 pulls and six bosses, proven at level 30.
- [Zul'Farrak](dungeons/zulfarrak.md): the ten areas, seven bosses and the pyramid event, proven at level 48.
- [Dire Maul East](dungeons/dire-maul-east.md): the four legs, 95 pulls, four bosses and the Conservatory Door, with full-run and trial results.
- [Krol'dok Stronghold](dungeons/kroldok-stronghold.md): six legs, 67 pulls, six bosses and a detour around the locked gate.
- [Maraudon Orange](dungeons/maraudon-orange.md): the seven legs, 139 pulls and six bosses, proven at level 52.
- [Hall of Thanes](dungeons/hall-of-thanes.md): the five legs, 59 pulls, four bosses, the Magmatus Summoner stands and the way round by the north room, proven at level 16.
- [Maraudon Purple](dungeons/maraudon-purple.md): the six legs, 135 pulls and five bosses, run to the end at level 50.
- [Blackfathom Deeps](dungeons/blackfathom-deeps.md): the seven legs, 141 pulls, five bosses and the shrine event, with a full run of the earlier route at level 26.
- [Dire Maul West](dungeons/dire-maul-west.md): level 60, six parts, five bosses, run to the end at level 60.
- [Dire Maul North](dungeons/dire-maul-north.md): five legs and four boss steps, proven once at level 60.
- [Alcaz Prison](dungeons/alcaz-prison.md): the four legs, 36 pulls and five bosses at level 55, with a changed route not live-checked.
- [The Drowned City](dungeons/the-drowned-city.md): the five legs, 59 pulls and five bosses, run to the end at levels 40 and 60.
- [The Shaper's Terrace](dungeons/the-shapers-terrace.md): the six legs, 168 pulls and six boss steps, run to the end at level 60.
- [City of Dalaran Sewers](dungeons/city-of-dalaran-sewers.md): the eight legs, 34 pulls and eight bosses, proven at level 33.
- [Stratholme Live](dungeons/stratholme-live.md): three legs, 59 pulls and four boss steps, proven once at level 60.
- [Stratholme Undead](dungeons/stratholme-undead.md): six legs, 91 pulls and six boss steps at level 60, proven once.
- [Ragefire Chasm](dungeons/ragefire-chasm.md): the nine legs, 50 pulls and 4 boss steps, run to the end at level 16.
- [Wailing Caverns](dungeons/wailing-caverns.md): the 31 legs, 87 pulls and 7 boss steps, run to the end at level 20.
- [The Deadmines](dungeons/the-deadmines.md): the 15 legs, 122 pulls and 6 boss steps, run to the end at level 22.
- [Shadowfang Keep](dungeons/shadowfang-keep.md): the ten legs, 62 pulls and 8 boss steps, with full-run results.
- [The Stockade](dungeons/the-stockade.md): the five legs, 34 pulls and 5 boss steps, run to the end at level 28.
- [Scarlet Monastery: Graveyard](dungeons/scarlet-graveyard.md): the three legs, 37 pulls and 2 boss steps, run to the end at level 34.
- [Scarlet Monastery: Library](dungeons/scarlet-library.md): the three legs, 39 pulls and 2 boss steps, run to the end at level 35.
- [Scarlet Monastery: Cathedral](dungeons/scarlet-cathedral.md): the two legs, 53 pulls and the event hold, run to the end at level 40.
- [Scarlet Monastery: Armory](dungeons/scarlet-armory.md): the two legs, 35 pulls and 1 boss step, run to the end at level 40.
- [Ruins of Lordaeron](dungeons/ruins-of-lordaeron.md): the five legs, 141 pulls and 4 boss steps, run to the end at level 60.
- [Blackmaw Hold](dungeons/blackmaw-hold.md): the eight legs, 55 pulls and 8 boss steps, run to the end at level 60.
- [Blackrock Depths](dungeons/blackrock-depths.md): level 60, ten parts, eleven boss steps.
- [Lower Blackrock Spire](dungeons/lower-blackrock-spire.md): level 60, eight parts, 123 pulls and eight bosses, the two drops.
- [Scholomance](dungeons/scholomance.md): level 60, eleven parts, 129 pulls and eleven bosses, the side rooms.
<!-- END generated: dungeon-guides -->

## Turtle content

The [dungeon reference](dungeon-reference.md) is written for ForeverCore and lists the Forever plans and creature entries. Turtle raid guides and Turtle custom raids do not apply to ForeverCore.
