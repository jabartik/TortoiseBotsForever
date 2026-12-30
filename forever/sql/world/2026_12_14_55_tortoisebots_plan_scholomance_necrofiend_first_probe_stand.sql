-- scholomance: map 289, 11 legs, 638 steps, 125 pull groups, 363 unit rows
--
-- The scholo-r4a run (level 60, step 20) pulled group 12 from the south doorway 261.900 64.900 110.030 and waited about
-- 30 min for "patrol pull: waiting for 11551/10489 ... of another patrol ... to walk off", then stalled without motion,
-- resumed and lost 8 members in about 2.5 min to the Necrofiend 20048794, the Risen Lackeys, the Necrolyte 10476 and a
-- Dark Summoner at 263-274 / 66-90 / 110. The wait never ends: a stand pull holds while another formation's patrol is
-- within the row's clearance of the lead bot or within kStandPullPathClearYd = 30 yd of the line the pull runs from the
-- pack to the lead bot (runtime/DungeonRunPolicy.h, otherPatrol), and the Necrofiend's lane 800487940 lies within 30 yd
-- 2D of that line from any stand near the doorway (98-99 % of the lane for every group 12 unit). While it lives, no
-- group 12 stand pull goes out. The Necrofiend goes first.
--
-- The scholo-r3a run (level 60, step 20) had the Necrofiend first from the doorway and never got a shot: a GM LOS probe
-- (scholo-probe-20) measured the doorway's control point 261.900 64.900 at los=0 to every target (the door frame cuts
-- all sight); six points inside it saw all ten targets and the pick is C2 261.000 67.000 on the floor. From the
-- committed tables C2 is 20.0-22.4 yd 3D from group 12, 24.6 yd from lane 800487940 at its nearest node-line and
-- 32.6 yd from its farthest node (the whole lane inside the 28.5 yd shot), 27.8 yd from the Necrofiend's spawn and
-- 44.5 yd from the Risen Guard loop 800487890; every group 12 to C2 line passes 33.1 yd or more 2D from that loop.
-- The Necrofiend's own pull line (spawn 247.555 91.343 -> C2) passes within 30 yd of about a third of the loop, a
-- bounded wait of at most two laps before the shot.
--
-- Leg 0 seq 27-30 now moves to C2 and pulls the Necrofiend, then moves to C2 again and pulls group 12; the two pull
-- rows and their unit rows keep every value but their seq and comment, and seq 31-32 (group 13 from the dead lane
-- guard's node) stay as they are. Counts unchanged.
--
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values and DELETE + INSERT of the unit rows of leg 0 seq
-- 28-30; never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 261.000, `y` = 67.000, `z` = 110.000,
`comment` = 'pull group 14 stand (GM probe scholo-probe-20 C2: in sight of the Necrofiend lane 800487940, 24.6-32.6 yd; the doorway 261.9 64.9 saw nothing, scholo-r4a step 20)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 27 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 247.550, `y` = 91.340, `z` = 110.060, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '11551',
`comment` = 'pull group 14, the Necrofiend 20048794 on lane 800487940: stand pull from seq 27 (first: while it lives, its lane holds every group 12 shot)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 28 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `x` = 261.000, `y` = 67.000, `z` = 110.000,
`comment` = 'pull group 12 stand (C2: 20.0-22.4 yd from group 12, in sight)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 29 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 278.330, `y` = 79.410, `z` = 109.960, `radius` = 5.000, `param` = 30, `flags` = 8192,
`entries` = '10476,11258,11582',
`comment` = 'pull group 12; stand pull from seq 29 (the Necrofiend dead)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 30 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` BETWEEN 28 AND 30;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 28, 0, 11551, 247.555, 91.343, 110.055, 'pack', ''),
('scholomance', 0, 30, 0, 10476, 277.33, 78.484, 109.982, 'pack', ''),
('scholomance', 0, 30, 1, 11258, 277.681, 80.837, 110.067, 'pack', ''),
('scholomance', 0, 30, 2, 11582, 279.979, 78.909, 109.842, 'pack', '');
COMMIT;
