# Underwater follow report

## Why the bot stayed at the ledge

The supplied Blackfathom Deeps trace places the bot at `(-452.0, 272.27, -54.21)`, over a floor at `-56.09`.
The player is about 72 yards away at `(-411.8, 330.7, -70.4)`. The direct query gave two points, zero end
gap, no sight and a `nopath` result.

1. The free-move check measures the bot's distance from its follow reference. Outside the range, it fires the
   follow trigger. The engine logs this trigger as the source and the action result separately.
   `FreeMoveValues.cpp:30,69,89,122`, `RangeTriggers.h:958`, `FollowMasterStrategy.cpp:29`, `Engine.cpp:782`.
2. The path type rejects the two-point answer despite the matching endpoint. Ordinary follow tries a checked
   straight swim. The reported blocked line prevents that route and long-distance follow can fall back to a path
   search. Travel graph retries can change a graph leg's depth, with no record of where the player turned.
   `SwimPathPolicy.h:86`, `WorldPosition.cpp:1833,1869`, `MovementActions.cpp:4900,4954,5177,5201`,
   `TravelNode.cpp:2257,2346,2354,2419`.
3. The dungeon rescue skips steps up and down in deep water. Depth is measured from the surface to the floor.
   Its first swim aims at the formation slot or the player. On failed attempts it tries shorter legs toward the
   player. Each leg needs clear sight, swimmable samples and a safe route. These attempts sample rays from the
   same position and do not search around the bend. The final walk tests the full slot or player position against
   the door, formation and movement checks. The destination is logged before the walk result. Failed attempts are
   paced and eventually backed off. The trace gives the direct path and sight result. Identifying the first
   refusal for each rescue destination requires its coordinates, liquid, sight and path results.
   `FollowActions.cpp:701,720,729,738,749,772,777`, `MovementActions.cpp:4954`, `DungeonFollowStallPolicy.h:171`.
4. The ordinary lead trail mixes in the follower's positions and uses horizontal spacing. The walking trail
   and its catch-up exclude a swimming leader. These rules leave the old rescue without an underwater trail.
   `PlayerbotAI.cpp:1514,1535,1668,1752`, `FollowTrailPolicy.h:158`.

## Round three

- `FollowActions.cpp:92,116` runs the existing stand, follow and rescue path first. The replay counts both
  follow and rescue in a tick with no clear swim.
- `FollowActions.cpp:314` and `PlayerSwimFollowPolicy.h:39` wait for five seconds of failed follow and reset when
  usual movement resumes. The table tests the boundary, reset and timer wrap. The replay covers a success
  interrupting the count.
- `FollowActions.cpp:343` tries the direct line at the usual leg cap and then searches from the bot's current
  position. Reaching a point leaves earlier points behind. `MovementActions.cpp:4954` checks sight low and at body
  height. The replay covers the ledge, a blocked first point and a clear long leg.
- `PlayerbotAI.cpp:1550` records the trail in dungeons outside raids with a real player leading.
  `FollowActions.cpp:97,314` and `MovementActions.cpp:4865,4984` allow the next order at the breath landing.
  The replay covers breath, land, combat, stay, the open world and a bot-led run.
- The former 20-second wait and trail teleport were removed. The existing dungeon rescue and owner catch-up
  are available under their existing rules.

## Trace still needed for repeated surfacing

Match the bot and player's positions, liquid status and depth, breath timer and refill, and the action and spline ID
for each ascent and descent. Include the movement destination, path type, endpoint gap and refusal if available.
Look for repeated follow orders replacing an ascent before refill, or repeated ascents cutting off follow after a
refill. Measure the distance to the player at each transition. The supplied duration and swim distance alone
cannot distinguish these cases. `MovementActions.cpp:2964,2985,3008,3021,3048`.

## Validation and provenance

The round-three wiring check failed first because the swim ran inside the usual follow path and passed after moving
it behind that path. The build-server replay errors for the conflicting role declaration, missing role lookup and
unknown role type were fixture errors. The replay now supplies eligibility through its trail fake and needs no
duplicate role types. The laptop refused the native replay compiler invocation. The native policy table, native
replay and live behavior remain unverified here. The local merge was blocked by read-only Git metadata. This
change uses the project's own movement checks and trail policy. The only live evidence is the supplied trace.
