-- zulfarrak: the two stairs pauses of the third live run (TBF #953, a test server, 2026-12-06, plan of #934).
--
-- Leg 12 seq 11 (the stairs path): the move to (1889.094 1244.127 28.903) paused the run "off-mesh: the path ends
-- more than 5 yd from it". The point sits on the stairs' x and y but 4.73 yd above the mesh: the stairs' floor under that x
-- and y is z 24.18 (map 209's navmesh tiles, nearest-point read), and z 28.9 is reached 4.8 yd further up the ramp. The point
-- is moved up the stairs to (1888.750 1248.970 28.900): a navmesh floor at z 28.908 (0.01 yd off), the walk from the leg's
-- previous point (1892.3 1198.4 8.9) a complete route, and from it to the next point (1887 1274 42) a complete route.
--
-- Leg 12 seq 17 and leg 13 seq 0: the two holds that wait for the pyramid event's phase (instance data 1: 3 = wave
-- 1, 7 = wave 3; ForeverCore's classic_instance_zulfarrak only ever raises it, 8 = every troll dead) read it for an EXACT
-- value. The run came back to seq 17 after a wipe in wave 3 (data 7) and waited the row's 90 s for a 3 that never returns:
-- "event not done after 90 s (18 of 18 down)" with every unit of the event dead. Both rows now carry flag 2097152 (done when
-- the data reads the value or more), 2097160 with the data flag 8; the same applies to leg 13's wave 3 row, which a quick
-- win of wave 3 (data 8 at once) would have left waiting 600 s. Leg 15's hold (data 8, the last phase) stays exact.
--
-- Idempotent: three UPDATEs of the plan's own rows.
-- Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `x` = 1888.750, `y` = 1248.970, `z` = 28.900,
`comment` = 'path: on the stairs ramp at z 28.9 (the old point sat 4.7 yd above the mesh: off-mesh pause)'
WHERE `plan` = 'zulfarrak' AND `leg` = 12 AND `seq` = 11 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `flags` = 2097160,
`comment` = 'wait hold: the event''s mobs are fought on the spot until instance data 1 reads 3 or more (wave 1 or later: the script only raises it, a wipe sends the run back here after a later wave)'
WHERE `plan` = 'zulfarrak' AND `leg` = 12 AND `seq` = 17 AND `kind` = 'hold';

UPDATE `ai_dungeon_step` SET `flags` = 2097160,
`comment` = 'wait hold: the event''s mobs are fought on the spot until instance data 1 reads 7 or more (wave 3 or later: the script only raises it, wave 3 can be won before the run reads 7)'
WHERE `plan` = 'zulfarrak' AND `leg` = 13 AND `seq` = 0 AND `kind` = 'hold';
