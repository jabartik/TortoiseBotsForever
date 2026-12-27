# Underwater follow report

## A. Why the bot stayed at the ledge

The supplied Blackfathom Deeps trace places the bot at `(-452.0, 272.27, -54.21)`, above a floor at `-56.09`. The player is
about 72 yards away at `(-411.8, 330.7, -70.4)`. The direct query returned `nopath` with two points, zero end gap and no sight.

1. The free-move rule compares the bot's distance from the formation reference with the follow range. Being outside that range
   fires the `follow` action. The engine prints the trigger as `src=` and prints the move failure separately. Both the ordinary
   follow swim and its rescue can issue a move from outside the range.
   `FreeMoveValues.cpp:30`, `:69`, `:99`, `:131`, `RangeTriggers.h:960`, `FollowMasterStrategy.cpp:29`, `Engine.cpp:783`.
2. The path type rejects that two-point answer even though its endpoint matches. Underwater shortcuts need an allowed type and
   a line in water and in sight. The ordinary swim approach then tries a straight leg checked for water, floor, sight and hazards.
   If that fails, the long-distance follow returns to a path search. Travel graph retries can move the ends of a graph leg to the
   surface. Those retries have no record of the player's route around the ledge.
   `SwimPathPolicy.h:86`, `WorldPosition.cpp:1833`, `:1869`, `MovementActions.cpp:4922`, `:4949`, `:4952`, `:5175`,
   `:5199`, `TravelNode.cpp:2257`, `:2346`, `:2354`, `:2419`.
3. The dungeon stall rescue first considers steps up or down if the water column is shallow. Deep water skips both steps,
   based on surface-to-floor depth rather than how far off the floor the bot's feet are. Its first swim target is the formation
   spot or the player's position if the slot is unusable or too close to the bot. Retries shorten the ray toward the player.
   Every ray still needs a safe endpoint, clear sight and swimmable samples. A shorter ray stays on the same side of the bend
   and cannot supply a route around it. The final fallback asks for a path to the full formation spot or player position,
   with the door and formation checks first. Logging that spot happens before the path attempt. It records a destination
   even when no spline starts. Failed walks are paced and eventually backed off. The supplied trace proves the direct line
   failed. It lacks the water level, candidate sight, liquid and path results needed to assign the first refusal to each
   shorter ray or formation spot.
   `BotSwimPolicy.h:41`, `FollowActions.cpp:724`, `:738`, `:764`, `:773`, `:784`, `:807`, `SwimPathPolicy.h:135`,
   `MovementActions.cpp:4952`, `:3990`, `DungeonFollowStallPolicy.h:58`.
4. The existing lead trail mixes in the follower's positions and uses horizontal spacing. The owner's walking trail and the
   opt-in catch-up both exclude a swimming player through the carried check. A rescue from outside the instance requires
   a different map. None provides the recorded underwater landing needed here.
   `PlayerbotAI.cpp:1514`, `:1535`, `:1668`, `:1752`, `:5039`, `FollowTrailPolicy.h:158`.

## Decisions and checks

| Decision | Implementation | Check |
| --- | --- | --- |
| 1. Swim straight or along the player's way | `FollowActions.cpp:308` tries a direct line at body height after a failed path query, then joins the nearest clear point and advances in order. `PlayerbotAI.cpp:1550` and `PlayerSwimFollowPolicy.h:56` record up to 40 wet points, spaced at least five yards in 3D. The trail clears at a leader, map or instance change, a detected teleport, a large position jump or a return to land. | The policy table covers direct and trail choices and a broken segment. The follow replay uses both supplied positions, the wet floor and a blocked line, then checks two ordered swim legs. |
| 2. Keep the free-move trigger | `FollowActions.cpp:348` uses checked swim legs that do not consult the free-move range. `MovementActions.cpp:4952` checks sight, the water and hazards. The established swim-line length cap still applies. | The source test checks the action wiring and absence of a free-move check. |
| 3. Rescue after 20 seconds | `PlayerSwimFollowPolicy.h:103` keeps the wait across failed attempts. `FollowActions.cpp:386` gives the existing catch-up teleport the player's latest recorded point in the same dungeon copy. The rescue needs evidence the swimmers shared the water and a safe landing. Closed doors and the optional hold before packs take priority. `PlayerbotAI.cpp:1798` shares the existing teleport and pet handling. | The table and replay cover just before and at the deadline, plus the recorded landing. |
| 4. Breath and follow | The source shows that follow yields to the breath action and that breath moves vertically from the bot's position. This can repeat, but the reported distance and time cannot tell whether it did. No breath policy change. | See the trace requirements below. `FollowActions.cpp:92`, `MovementActions.cpp:2891`, `:2962`, `:3046`, `BotSwimPolicy.h:161`. |
| 5. Scope | The new action branch requires both in water, both out of combat, a player target and permission to move. Stay orders and bot-led plans use the existing behavior. The change adds no setting. `FollowActions.cpp:308`, `:559`, `PlayerbotAI.cpp:1550`. | The policy table covers land, combat, stay, bot-led runs and a normal path. |

## B. Trace needed

Record the bot and player's positions and liquid status, the breath timer and surfacing flag, and the action that launched or
replaced each spline. Include spline ID, destination, path type, endpoint gap and movement refusal. Match the `BreathWatchDue`
and `BreathWatchSurface` events against `surface for breath`, `settle swim`, and follow or reach. A loop needs repeated evidence
that follow sent the bot down before a full refill or that a refill handed it back to follow and the same ascent cut off progress
again. Measure the distance to the player at each transition. `SliceBossTactics.cpp:3151`, `:3207`, `MovementActions.cpp:2918`,
`:2985`, `:3008`, `:3021`, `:3048`.

## Validation and provenance

- The Python follow wiring test failed on the missing fallback before the edit and passed afterward. The replay also stopped
  before compilation on the missing hook. The native table and the replay assertions still need to run on the build server.
  `tools/test_player_swim_follow_policy.cpp:15`, `tools/test_water_follow_replay.py:341`, `:389`.
- Focused Python wiring checks, the OKF and command documentation checks, and `git diff --check` passed. C++ builds and live testing
  remain open. The runtime evidence in this report comes from the supplied observation.
- The change uses local swim checks, trail coordinates and the existing owner catch-up teleport. No donor code was imported.
