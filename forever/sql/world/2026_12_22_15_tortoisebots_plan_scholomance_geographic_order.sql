-- scholomance: map 289, 11 legs, 451 steps, 130 pull groups, 338 unit rows
-- Scholomance in the geographic order (TBF #1265). NOT PLAYED LIVE in this order.
-- Boss order: Jandice, Rattlegore, Vectus, Ras, Malicia, Ravenian, Polkelt, Illucia, Theolen, Barov, Gandling. Creatures come
-- back after 7200 s; the old order walked back through cleared halls and met them again. Every kept row and unit row moves to
-- its new (leg, seq) with its values; the walks that only led back go. Inside a kept stretch nothing changes.
-- New legs (old leg:seq): 0 jandice 0:0-91, 4:44, 4:47-89; 1 rattlegore 5:0-39; 2 vectus 6:0, three new rows, 0:92-119,
-- 6:45-46, 2:8-13, 6:47-85; 3 ras 7:0-19; 4 malicia 8:0-8, 8:55-56, 0:121-129; 5 ravenian 1:0-6, 1:82-90; 6 polkelt 2:0-4,
-- 2:92-185; 7 illucia 3:0-9, 3:91-100; 8 theolen 4:0-3, 8:57-68; 9 barov 9:0-1, 9:30-31; 10 gandling 10:0.
-- Dropped pulls (every other old pull is in the new plan):
--   2:19-24  ghoul room pulls by entry, no unit rows; the ghoul room rows stay, only the second walk past it goes.
--   2:39, 2:42, 2:45, 2:49, 3:35, 6:22  their spawns are pulled by 0:10, 0:17, 0:20, 0:24 (kept).
--   2:57, 2:61, 2:65, 3:37, 3:40, 3:43, 3:46, 3:49, 3:52, 8:29  south first halls (two patrollers and their groups): only the
--     walk back passed them; no stand of the new order on their floor is within 34 yd, so they stay alive.
--   6:21, 6:23, 6:24  west first halls, the same: 34 yd or more from the new way on their floor, alive.
--   4:43, 4:46  Necrofiends 20048469 and 20091420: the ghoul room rows 0:103 and 0:111 pull them.
--   6:1  its one unit (10469) is pulled by 0:88.
--   9:15, 9:16  three ghouls 10495 in Theolen's room, pulled after Theolen: they guard nothing after him. They stand on the way
--     in, so the walk to Theolen meets them, as it does in the old order.
-- The move 6:44 (196.8 106.7) goes too: it is no part of the way from the ghoul room, and the walk from it passes the rear
-- centre of that room, which the next room design leaves alive. The ghoul room itself (old 0:92-119) is vectus leg seq 4-31.
-- New rows: the hall Necrofiend 20091327 (back after 1800 s) is pulled again before the ghoul room (vectus leg seq 1-3). Its
-- pull row owns a spawn jandice leg 0 pulled, so it acts only with TortoiseBots.Run.RepullSharedSpawns = 1; with 0 it is skipped
-- not-cleared. The key also turns the other rows of that shape into ordinary pulls (done at once when the pack is dead).
-- The Students 20048951/952/956 are now met from the ghoul room side: their rest moves to 174 70 and their stand to 165 74,
-- both walked points; sight from there is NOT CHECKED, the six rows are UNPROVEN.
-- Doors: no row of this plan opens one.
-- Counts: 846 -> 451 steps, 159 -> 130 pull groups, 383 -> 338 unit rows.
-- All or nothing: the new rows go in at legs 100-110, every move is guarded on the old layout (@sco_ok and the row count), and the last
-- two statements remove whatever stayed at 100-110. A second run changes nothing. One transaction; never edit once applied.
START TRANSACTION;
SET @sco_ok := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 90 AND `kind` = 'boss' AND `entry` = 10507);
SET @sco_rows := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance');
SET @sco_ok := @sco_ok = 1
  AND @sco_rows = 846
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0) = 130
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0) = 129
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 1) = 91
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 1) = 90
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 2) = 186
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 2) = 185
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 3) = 101
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 3) = 100
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 4) = 90
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 4) = 89
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 5) = 40
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 5) = 39
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 6) = 86
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 6) = 85
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 7) = 20
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 7) = 19
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 8) = 69
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 8) = 68
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 9) = 32
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 9) = 31
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 10) = 1
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 10) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 129 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 90 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 185 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 100 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 89 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 16 AND `kind` = 'sneak') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 37 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` = 39 AND `kind` = 'sneak') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 85 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 7 AND `seq` = 19 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 68 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` = 31 AND `kind` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 10 AND `seq` = 0 AND `kind` = 'boss') = 1;
-- the new rows, parked at leg 102 (the vectus leg)
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 102, 1, 'rest', 0, 205.000, 143.000, 109.750, 0.000, 0, 0, 1048576, 0, '', 'rest to the full lines before the hall Necrofiend is pulled again; NOT PLAYED'),
('scholomance', 102, 2, 'move', 0, 205.000, 143.000, 109.750, 0.000, 0, 0, 0, 0, '', 'stand for the hall Necrofiend re-pull (the hall stand of the ghoul room fights); NOT PLAYED'),
('scholomance', 102, 3, 'pull', 0, 203.980, 134.359, 109.795, 5.000, 0, 12, 16785408, 300, '11551', 'pull the hall Necrofiend 20091327 again (back after 1800 s, lap 114 yd, 9 yd from the fight point); needs TortoiseBots.Run.RepullSharedSpawns = 1; NOT PLAYED')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 102, 3, 0, 11551, 219.244, 134.258, 109.723, 'pack', '')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
-- dropped rows (walks that only led back, and the pulls listed above)
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` IN (120) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` IN (7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` IN (39, 42, 45, 49, 57, 61, 65) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` IN (5, 6, 7, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` IN (35, 40, 43, 46, 49, 52) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` IN (10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` IN (43, 46) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` IN (4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 45, 46) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` IN (1, 21, 22, 23, 24) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` IN (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` IN (29) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` IN (9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` IN (15, 16) AND @sco_ok = 1 AND @sco_rows = 846;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` IN (2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29) AND @sco_ok = 1 AND @sco_rows = 846;
-- kept rows: to legs 100-110 (new leg + 100) at their new seq, unit rows first
UPDATE `ai_dungeon_step_unit` SET `leg` = 100 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` IN (2, 4, 6, 8, 10, 13, 17, 20, 24, 27, 30, 33, 36, 39, 41, 43, 46, 48, 50, 52, 54, 56, 60, 64, 67, 69, 71, 73, 76, 79, 81, 83, 85, 88, 91) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 101 WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` IN (5, 8, 13, 19, 22, 25, 28, 31, 34, 37) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 103 WHERE `plan` = 'scholomance' AND `leg` = 7 AND `seq` IN (16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 109 WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` IN (1) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 93 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 47 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 94 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 48 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 97 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 51 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 98 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 100 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 54 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 101 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 55 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 102 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 56 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 103 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 57 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 106 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 60 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 109 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 63 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 112 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 66 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 115 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 69 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 118 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 72 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 121 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 75 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 124 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 78 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 127 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 81 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 130 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 84 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 133 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 87 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 100, `seq` = 135 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 89 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 7 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 95 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 103 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 106 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 21 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 109 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 23 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 111 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 25 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 113 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 27 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 115 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 29 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 117 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 31 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 119 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 36 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 10 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 39 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 13 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 42 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 49 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 45 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 48 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 55 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 51 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 58 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 54 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 61 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 57 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 60 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 67 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 63 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 70 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 66 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 73 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 69 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 76 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 72 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 79 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 75 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 82 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 102, `seq` = 78 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 85 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 104, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 124 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 104, `seq` = 16 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 126 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 104, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 128 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 104, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 129 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 105, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 88 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 105, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 89 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 105, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 90 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 102 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 105 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 21 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 108 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 24 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 111 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 27 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 114 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 30 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 117 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 33 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 120 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 36 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 123 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 39 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 126 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 42 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 129 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 45 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 132 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 48 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 135 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 51 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 138 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 57 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 144 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 60 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 147 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 63 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 150 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 66 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 153 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 69 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 156 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 72 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 159 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 75 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 162 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 79 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 166 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 82 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 169 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 85 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 172 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 88 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 175 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 91 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 178 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 95 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 182 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 106, `seq` = 98 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 185 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 107, `seq` = 17 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 98 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 107, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 107, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 100 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 108, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 67 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 108, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 68 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 109, `seq` = 3 WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` = 31 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` IN (0, 1, 2, 3, 4, 5, 6) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` IN (0, 1, 2, 3, 4) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` IN (0, 1, 2, 3) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 101 WHERE `plan` = 'scholomance' AND `leg` = 5 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` IN (0) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 103 WHERE `plan` = 'scholomance' AND `leg` = 7 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 109 WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` IN (0, 1) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 110 WHERE `plan` = 'scholomance' AND `leg` = 10 AND `seq` IN (0) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 92 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 44 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 93 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 47 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 94 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 48 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 95 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 49 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 96 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 50 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 97 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 51 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 98 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 52 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 99 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 53 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 100 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 54 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 101 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 55 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 102 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 56 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 103 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 57 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 104 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 58 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 105 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 59 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 106 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 60 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 107 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 61 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 108 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 62 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 109 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 63 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 110 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 64 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 111 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 65 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 112 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 66 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 113 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 67 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 114 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 68 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 115 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 69 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 116 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 70 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 117 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 71 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 118 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 72 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 119 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 73 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 120 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 74 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 121 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 75 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 122 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 76 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 123 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 77 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 124 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 78 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 125 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 79 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 126 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 80 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 127 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 81 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 128 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 82 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 129 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 83 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 130 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 84 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 131 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 85 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 132 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 86 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 133 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 87 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 134 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 88 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 100, `seq` = 135 WHERE `plan` = 'scholomance' AND `leg` = 4 AND `seq` = 89 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 4 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 92 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 5 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 93 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 6 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 94 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 7 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 95 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 8 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 96 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 9 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 97 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 100 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 101 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 102 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 103 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 16 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 104 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 17 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 105 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 106 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 107 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 20 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 108 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 21 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 109 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 22 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 110 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 23 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 111 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 24 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 112 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 25 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 113 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 26 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 114 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 27 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 115 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 28 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 116 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 29 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 117 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 30 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 118 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 31 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 119 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 32 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 45 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 33 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 46 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 34 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 8 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 35 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 9 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 36 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 10 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 37 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 11 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 38 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 12 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 39 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 13 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 40 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 47 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 41 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 48 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 42 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 49 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 43 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 50 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 44 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 51 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 45 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 52 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 46 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 53 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 47 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 54 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 48 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 55 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 49 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 56 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 50 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 57 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 51 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 58 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 52 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 59 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 53 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 60 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 54 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 61 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 55 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 62 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 56 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 63 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 57 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 64 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 58 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 65 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 59 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 66 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 60 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 67 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 61 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 68 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 62 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 69 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 63 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 70 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 64 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 71 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 65 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 72 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 66 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 73 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 67 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 74 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 68 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 75 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 69 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 76 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 70 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 77 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 71 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 78 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 72 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 79 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 73 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 80 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 74 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 81 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 75 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 82 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 76 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 83 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 77 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 84 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 102, `seq` = 78 WHERE `plan` = 'scholomance' AND `leg` = 6 AND `seq` = 85 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 9 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 55 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 56 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 121 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 122 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 123 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 124 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 125 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 16 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 126 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 17 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 127 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 128 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 104, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 129 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 7 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 82 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 8 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 83 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 9 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 84 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 85 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 86 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 87 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 88 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 89 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 105, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 90 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 5 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 92 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 6 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 93 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 7 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 94 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 8 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 95 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 9 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 96 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 97 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 98 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 100 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 101 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 102 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 16 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 103 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 17 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 104 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 105 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 106 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 20 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 107 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 21 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 108 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 22 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 109 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 23 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 110 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 24 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 111 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 25 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 112 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 26 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 113 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 27 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 114 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 28 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 115 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 29 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 116 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 30 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 117 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 31 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 118 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 32 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 119 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 33 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 120 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 34 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 121 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 35 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 122 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 36 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 123 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 37 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 124 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 38 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 125 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 39 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 126 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 40 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 127 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 41 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 128 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 42 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 129 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 43 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 130 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 44 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 131 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 45 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 132 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 46 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 133 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 47 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 134 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 48 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 135 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 49 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 136 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 50 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 137 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 51 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 138 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 52 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 139 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 53 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 140 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 54 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 141 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 55 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 142 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 56 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 143 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 57 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 144 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 58 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 145 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 59 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 146 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 60 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 147 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 61 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 148 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 62 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 149 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 63 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 150 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 64 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 151 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 65 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 152 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 66 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 153 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 67 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 154 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 68 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 155 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 69 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 156 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 70 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 157 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 71 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 158 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 72 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 159 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 73 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 160 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 74 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 161 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 75 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 162 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 76 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 163 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 77 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 164 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 78 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 165 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 79 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 166 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 80 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 167 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 81 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 168 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 82 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 169 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 83 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 170 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 84 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 171 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 85 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 172 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 86 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 173 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 87 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 174 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 88 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 175 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 89 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 176 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 90 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 177 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 91 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 178 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 92 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 179 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 93 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 180 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 94 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 181 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 95 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 182 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 96 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 183 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 97 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 184 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 106, `seq` = 98 WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 185 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 91 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 92 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 93 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 94 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 95 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 96 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 16 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 97 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 17 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 98 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 18 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 99 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 107, `seq` = 19 WHERE `plan` = 'scholomance' AND `leg` = 3 AND `seq` = 100 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 4 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 57 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 5 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 58 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 6 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 59 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 7 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 60 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 8 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 61 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 9 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 62 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 10 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 63 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 11 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 64 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 12 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 65 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 13 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 66 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 14 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 67 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 108, `seq` = 15 WHERE `plan` = 'scholomance' AND `leg` = 8 AND `seq` = 68 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 109, `seq` = 2 WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` = 30 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 109, `seq` = 3 WHERE `plan` = 'scholomance' AND `leg` = 9 AND `seq` = 31 AND @sco_ok = 1 AND @sco_rows = 846;
-- the Students from the ghoul room side: new rest and stand, the pulls keep their values (comments only)
UPDATE `ai_dungeon_step` SET `x` = 174.000, `y` = 70.000, `z` = 104.850, `comment` = 'rest to the full lines before the Students, met from the ghoul room side, and their fight point (the row before the stand); NOT PLAYED, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 34 AND `kind` = 'rest' AND ABS(`x` - (149.333)) < 0.05 AND ABS(`y` - (42.667)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `x` = 165.000, `y` = 74.000, `z` = 102.960, `comment` = 'Students stand, ghoul room side (21.6-25.8 yd from the trio, a walked point); sight not checked, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 35 AND `kind` = 'move' AND ABS(`x` - (139.158)) < 0.05 AND ABS(`y` - (56.505)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `comment` = 'pull Students 18a: 20048951 + 20048952 first, two at a time; stand pull from the stand above, fought back at 174 70; NOT PLAYED from this side, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 36 AND `kind` = 'pull' AND ABS(`x` - (143.671)) < 0.05 AND ABS(`y` - (66.644)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `x` = 174.000, `y` = 70.000, `z` = 104.850, `comment` = 'rest to the full lines before the third Student; NOT PLAYED, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 37 AND `kind` = 'rest' AND ABS(`x` - (149.333)) < 0.05 AND ABS(`y` - (42.667)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `x` = 165.000, `y` = 74.000, `z` = 102.960, `comment` = 'Students stand (same as the stand above); sight not checked, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 38 AND `kind` = 'move' AND ABS(`x` - (139.158)) < 0.05 AND ABS(`y` - (56.505)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `comment` = 'pull Student 20048956 (18b) alone; stand pull from the stand above, fought back at 174 70; NOT PLAYED from this side, UNPROVEN' WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` = 39 AND `kind` = 'pull' AND ABS(`x` - (139.847)) < 0.05 AND ABS(`y` - (68.564)) < 0.05 AND @sco_ok = 1 AND @sco_rows = 846;
-- legs 100-110 to 0-10
UPDATE `ai_dungeon_step_unit` SET `leg` = 0 WHERE `plan` = 'scholomance' AND `leg` = 100 AND `seq` IN (2, 4, 6, 8, 10, 13, 17, 20, 24, 27, 30, 33, 36, 39, 41, 43, 46, 48, 50, 52, 54, 56, 60, 64, 67, 69, 71, 73, 76, 79, 81, 83, 85, 88, 91, 93, 94, 97, 98, 100, 101, 102, 103, 106, 109, 112, 115, 118, 121, 124, 127, 130, 133, 135) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 0 WHERE `plan` = 'scholomance' AND `leg` = 100 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 1 WHERE `plan` = 'scholomance' AND `leg` = 101 AND `seq` IN (5, 8, 13, 19, 22, 25, 28, 31, 34, 37) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 1 WHERE `plan` = 'scholomance' AND `leg` = 101 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 2 WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` IN (3, 7, 11, 15, 18, 21, 23, 25, 27, 29, 31, 36, 39, 42, 45, 48, 51, 54, 57, 60, 63, 66, 69, 72, 75, 78) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 2 WHERE `plan` = 'scholomance' AND `leg` = 102 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 3 WHERE `plan` = 'scholomance' AND `leg` = 103 AND `seq` IN (16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 3 WHERE `plan` = 'scholomance' AND `leg` = 103 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 4 WHERE `plan` = 'scholomance' AND `leg` = 104 AND `seq` IN (14, 16, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 4 WHERE `plan` = 'scholomance' AND `leg` = 104 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 5 WHERE `plan` = 'scholomance' AND `leg` = 105 AND `seq` IN (13, 14, 15) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 5 WHERE `plan` = 'scholomance' AND `leg` = 105 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 6 WHERE `plan` = 'scholomance' AND `leg` = 106 AND `seq` IN (12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45, 48, 51, 57, 60, 63, 66, 69, 72, 75, 79, 82, 85, 88, 91, 95, 98) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 6 WHERE `plan` = 'scholomance' AND `leg` = 106 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 7 WHERE `plan` = 'scholomance' AND `leg` = 107 AND `seq` IN (17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 7 WHERE `plan` = 'scholomance' AND `leg` = 107 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 8 WHERE `plan` = 'scholomance' AND `leg` = 108 AND `seq` IN (14, 15) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 8 WHERE `plan` = 'scholomance' AND `leg` = 108 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step_unit` SET `leg` = 9 WHERE `plan` = 'scholomance' AND `leg` = 109 AND `seq` IN (1, 3) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 9 WHERE `plan` = 'scholomance' AND `leg` = 109 AND `seq` IN (0, 1, 2, 3) AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_step` SET `leg` = 10 WHERE `plan` = 'scholomance' AND `leg` = 110 AND `seq` IN (0) AND @sco_ok = 1 AND @sco_rows = 846;
-- leg names in the new order
UPDATE `ai_dungeon_leg` SET `name` = 'jandice_barov', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 0 AND `name` = 'instructor_malicia' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'rattlegore', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 1 AND `name` = 'the_ravenian' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'vectus', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 2 AND `name` = 'lorekeeper_polkelt' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'ras_frostwhisper', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 3 AND `name` = 'lady_illucia_barov' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'instructor_malicia', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 4 AND `name` = 'jandice_barov' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'the_ravenian', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 5 AND `name` = 'rattlegore' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'lorekeeper_polkelt', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 6 AND `name` = 'vectus' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'lady_illucia_barov', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 7 AND `name` = 'ras_frostwhisper' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'doctor_theolen_krastinov', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 8 AND `name` = 'doctor_theolen_krastinov' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'lord_alexei_barov', `comment` = '' WHERE `plan` = 'scholomance' AND `leg` = 9 AND `name` = 'lord_alexei_barov' AND @sco_ok = 1 AND @sco_rows = 846;
UPDATE `ai_dungeon_leg` SET `name` = 'darkmaster_gandling', `comment` = 'Six chamber bosses summon the final boss' WHERE `plan` = 'scholomance' AND `leg` = 10 AND `name` = 'darkmaster_gandling' AND @sco_ok = 1 AND @sco_rows = 846;
-- what is still parked (the guard failed, or a second run) goes
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` IN (100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110);
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` IN (100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110);
COMMIT;
