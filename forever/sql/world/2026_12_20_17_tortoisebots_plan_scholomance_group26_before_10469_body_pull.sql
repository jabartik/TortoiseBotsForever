-- scholomance: map 289, 11 legs, 672 steps, 131 pull groups, 384 unit rows
-- Scholomance leg 0 (TBF #1265, full run 2, 2026-12-20): the run passed steps 0-54 clean and paused at step 55, the 10469 body
-- pull: "body pull: 10477 0x..bb stands 13.9 yd from the way to the step-off point 246.6 138.7 109.7 (its reach 14.5)". The
-- 10477 is the group 26 spawn 20048776 (static, 232.765 140.263 109.724); the guard is reach + 3 = 17.5 yd. 10469 (20091333,
-- 235.725 141.804) stands 3.0 yd from it and 4.5 yd from the 10498 (231.218 143.303), so any step-off point that sees 10469
-- passes the pack, and the counted help (the tank pulled 10469 alone) drew 10477 and 10469 together and killed the tank and
-- the hunter. 10469 is part of the group 26 cluster: r13a2 step 48 engaged 10477, 10498, 10469 and 10477 together from the
-- group 26 stand 260.5 140.0 (the stand of seq 63-65 that the committed group 26 row used).
-- Fix (option a, group 26 first): leg 0 seq 54 becomes the move to that stand (it was the 258.133 135.467 hall patroller stand,
-- which the body pull of 10487 still gets at seq 59), and seq 55 becomes the plain stand pull of group 26 with 10469 back in it
-- ('10469,10477,10498', flags 8192, the pre-seq-48 row of 2026_12_19_05; its four unit rows: 10469, 10477, 10498, 10477).
-- The lone 10469 body pull goes with its unit row, and the old group 26 move and pull (seq 65-66, three unit rows) go: group 26
-- is dead before the 10487 body pull at seq 60, so its way scan finds no 10469 and no 10477 (the pack mop-up sends the tank
-- for a straggler). No seq moves: seq 54-55 are rewritten, seq 65-66 are deleted (free seqs count as no step).
-- Counts after this file: 672 steps, 131 pull groups, 384 unit rows (674 / 132 / 384 before). The rows are replaced by
-- delete and insert, so a replay on any chain that ran 2026_12_20_14 or later lands on the same rows. Never edit once applied.
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 55;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 54;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 55;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 65;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('scholomance', 0, 54, 'move', 0, 260.500, 140.000, 109.900, 0.000, 0, 0, 0, 0, '', 'group 26 stand (the group 24 stand; r13a2 step 48 engaged 10477, 10498, 10469, 10477 from it); 10469 stands 3 yd from the pack, so no body pull of it can keep 10477 out of its way (full run 2 step 55)'),
('scholomance', 0, 55, 'pull', 0, 232.440, 141.410, 109.720, 5.000, 0, 30, 8192, 0, '10469,10477,10498', 'pull group 26 first, with the hall Adept 10469 20091333 (3 yd from the pack): stand pull from seq 54; the 10487 body pull follows with both dead');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 55, 0, 10469, 235.725, 141.804, 109.728, 'pack', ''),
('scholomance', 0, 55, 1, 10477, 232.765, 140.263, 109.724, 'pack', ''),
('scholomance', 0, 55, 2, 10498, 231.218, 143.303, 109.723, 'pack', ''),
('scholomance', 0, 55, 3, 10477, 230.069, 140.256, 109.723, 'pack', '');
COMMIT;
