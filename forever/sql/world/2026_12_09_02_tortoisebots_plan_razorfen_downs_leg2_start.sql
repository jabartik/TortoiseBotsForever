-- razorfen_downs: the first move of leg 2 (Amnennar's leg) and two of its pull stands are on the navmesh (TBF #1056, the rfd-2
-- live run, a test server, 2026-12-08).
--
-- The run finished leg 1 (Glutton dead, no stall at step 94) and stopped at step 212, leg 2 seq 0: "stall:partial: 9 partial
-- routes toward 2301.9 933.7 25.6 without closing in 5.0 yd", three times, the whole party standing together near
-- (2334 978 28). The point (2301.880 933.651 25.604) is not on the walkable mesh of map 129 (ForeverCore v16 tiles, offline
-- probe): the mesh around it is the floor 40 yd higher (z 61 to 76, the upper hall's ramp), and the nearest mesh point to the
-- row is (2301.9 933.7 68.1), 42.5 yd above it. The walk from the party's spot to it is a partial path that ends on that ramp
-- at (2322.98 932.77 42.4), 27 yd from the point, so every route loops. The ground floor next to the point is on the mesh
-- only from x 2310 east (z 27 to 29).
--
-- The move is now (2318.620 950.370 27.560), a point of the ground floor mesh (0.0 yd off it), the nearest ground floor
-- point to the old one that keeps 24 yd from the next pack that is not pulled first (group 4, leg 2 seq 50: spawns 20087282 and
-- 20087276 of 7344; the first try, (2321.76 942.99 29.1), stood 17.9 yd from them, inside a level 38 mob's 20 yd aggro reach). It
-- is 14 yd from group 1's pack, which the next row pulls (the pull of group 1 stands at (2323.28 969.02 26.74); the party's own
-- spot at the stall, (2334 978 28), is 14 yd from that pack as well). Every hop is a complete path: leg 1's boss spot (2468.71
-- 1006.83 23.76) to it (207 yd), the party's spot at the stall (2334 978 28) to it (32 yd), it to the pull of group 1 (19 yd) and
-- to leg 2 seq 2 (2341.066 950.667 29.693, 23 yd). The leg's other rows, pull and boss rows included, are unchanged;
-- forever/data/razorfen-downs-mesh-points.tsv lists every move row of the plan with its mesh distance.
--
-- Leg 2 seq 77 (pull group 7, the patrol 7353) and seq 97 (pull group 9, the patrol 7343) stood 10.4 yd off the mesh: the plan
-- took their z from the patrol spawn (seq 77: the spawn's own point is 60 yd north, y 993.458, on the upper floor; seq 97: the
-- spawn row says z 25.913, its waypoint path and the mesh say 35.9 to 36.3). The stand's x and y are kept, they are where the
-- patrol passes (seq 77: 2.5 yd from its path's last leg, a patrol of 5 yd radius reaches it; seq 97: its path starts on it),
-- and z is read from the mesh: seq 77 z 42.730 (was 53.160, the floor 10.4 yd above), seq 97 z 36.290 (was 25.910, the floor
-- 10.4 yd under it, 0.0 yd off it now). The units of both rows are unchanged, so every unit the pull owns is where it was, and no
-- other spawn is closer to the stands in the plane than before (in 3D, seq 97's stand now stands 12 yd from the only 7354 spawn,
-- 12.5 yd in the plane before; the plan's own pull of it is leg 2 seq 140).
--
-- Idempotent: three UPDATEs of the plan's own rows.
-- Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `x` = 2318.620, `y` = 950.370, `z` = 27.560,
`comment` = 'to: on the ground floor mesh (the old point 2301.88 933.65 25.6 was 42 yd under the upper hall ramp: partial paths, stall)'
WHERE `plan` = 'razorfen_downs' AND `leg` = 2 AND `seq` = 0 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 2392.460, `y` = 933.460, `z` = 42.730,
`comment` = 'pull group 7: stand on the mesh at the patrol path''s last leg (z was 53.16, 10.4 yd above the floor)'
WHERE `plan` = 'razorfen_downs' AND `leg` = 2 AND `seq` = 77 AND `kind` = 'pull';

UPDATE `ai_dungeon_step` SET `x` = 2443.190, `y` = 954.090, `z` = 36.290,
`comment` = 'pull group 9: stand on the mesh where the patrol path starts (z was 25.91, 10.4 yd under the floor)'
WHERE `plan` = 'razorfen_downs' AND `leg` = 2 AND `seq` = 97 AND `kind` = 'pull';
