-- TortoiseBotsForever: Zul'Farrak, a pull of its own for the camp north of the altar, and one full rest (#1265)
-- 287 -> 291 steps, 133 -> 137 unit rows. Apply after 2026_12_23_03.
--
-- Part 1, the camp (leg 9: rest, move to the stand, stand pull of spawns 20081590, 592, 594, 595), exactly the rows as
-- played. The camp belonged to no row and had joined a neighbouring fight.
-- PROVEN (live segments, core 0.1.43, level 48): steps 101-115 of the 290-step plan, two of two tries, no death and no
-- wipe; only the four joined the camp pull (lowest party health 79 % and 75 %). Reached once more in a full run from
-- step 0: no death at the camp (one 5649 joined, lowest 48 %); that run was stopped there, so it is no full proof.
--
-- Part 2, leg 8 seq 15, a full rest after the pull at seq 14.
-- NOT PROVEN: not played. In that full run the tank and the healer died at step 99 (party lowest 2 %), when a second
-- pack (8095 and three 7246) arrived about 10 s after the pull group; no rest stood between that pull and the next
-- row. This rest cannot stop a pack that arrives during the fight, it only fills the party before the next pull.
-- Guards: a gate per part on the old row, and each moved row's own values; a second run changes nothing. One
-- transaction; never edit once applied.
START TRANSACTION;
-- leg 9: the camp north of the altar (spawns 20081590, 20081592, 20081594, 20081595), after the pull at seq 5
SET @a := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 6 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1682.000)) < 0.05 AND ABS(`y` - (1226.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND `flags` = 0 AND `entries` = '');
UPDATE `ai_dungeon_step` SET `seq` = 16
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 13 AND `kind` = 'boss' AND `entry` = 7273 AND ABS(`x` - (1702.580)) < 0.05 AND ABS(`y` - (1224.190)) < 0.05 AND ABS(`z` - (8.880)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 15
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 12 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1690.667)) < 0.05 AND ABS(`y` - (1199.733)) < 0.05 AND ABS(`z` - (9.433)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 14
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 11 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1706.000)) < 0.05 AND ABS(`y` - (1206.000)) < 0.05 AND ABS(`z` - (9.150)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 13
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 10 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1714.380)) < 0.05 AND ABS(`y` - (1218.580)) < 0.05 AND ABS(`z` - (8.960)) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 12
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 9 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1706.760)) < 0.05 AND ABS(`y` - (1248.030)) < 0.05 AND ABS(`z` - (9.880)) < 0.05 AND `flags` = 0 AND `entries` = '5650,7246' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 11
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 8 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1699.810)) < 0.05 AND ABS(`y` - (1233.840)) < 0.05 AND ABS(`z` - (8.960)) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 10
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 7 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1666.970)) < 0.05 AND ABS(`y` - (1233.600)) < 0.05 AND ABS(`z` - (9.410)) < 0.05 AND `flags` = 0 AND `entries` = '5649' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 9
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 6 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1682.000)) < 0.05 AND ABS(`y` - (1226.000)) < 0.05 AND ABS(`z` - (9.200)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 13
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 10 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1714.380)) < 0.05 AND ABS(`y` - (1218.580)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 12
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 9 AND `idx` = 0 AND `entry` = 7246 AND ABS(`x` - (1713.240)) < 0.05 AND ABS(`y` - (1247.760)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 11
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 8 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1699.810)) < 0.05 AND ABS(`y` - (1233.840)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 10
  WHERE `plan` = 'zulfarrak' AND `leg` = 9 AND `seq` = 7 AND `idx` = 0 AND `entry` = 5649 AND ABS(`x` - (1666.970)) < 0.05 AND ABS(`y` - (1233.600)) < 0.05 AND @a = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('zulfarrak', 9, 6, 'rest', 0, 1652.060, 1219.910, 9.670, 0, 0, 0, 1048576, 0, '', 'full rest before the camp'),
('zulfarrak', 9, 7, 'move', 0, 1640.000, 1250.000, 21.800, 0, 0, 0, 0, 0, '', 'stand for the camp (up the slope, sees all four)'),
('zulfarrak', 9, 8, 'pull', 0, 1665.400, 1258.100, 10.400, 15, 0, 0, 8192, 0, '5650,7246', 'the camp no row owned, stand pull from seq 7')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('zulfarrak', 9, 8, 0, 5650, 1666.950, 1259.230, 10.468, 'pack', ''),
('zulfarrak', 9, 8, 1, 7246, 1662.280, 1257.150, 10.483, 'pack', ''),
('zulfarrak', 9, 8, 2, 7246, 1665.810, 1254.070, 10.087, 'pack', ''),
('zulfarrak', 9, 8, 3, 7246, 1665.860, 1260.720, 10.563, 'pack', '')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
-- leg 8: a full rest after the pull at seq 14, before the Hydromancer's row (NOT PROVEN)
SET @b := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 8 AND `seq` = 15 AND `kind` = 'boss' AND `entry` = 7795 AND ABS(`x` - (1650.400)) < 0.05 AND ABS(`y` - (1161.400)) < 0.05 AND ABS(`z` - (9.900)) < 0.05 AND `flags` = 0 AND `entries` = '');
UPDATE `ai_dungeon_step` SET `seq` = 16
  WHERE `plan` = 'zulfarrak' AND `leg` = 8 AND `seq` = 15 AND `kind` = 'boss' AND `entry` = 7795 AND ABS(`x` - (1650.400)) < 0.05 AND ABS(`y` - (1161.400)) < 0.05 AND ABS(`z` - (9.900)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @b = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('zulfarrak', 8, 15, 'rest', 0, 1715.480, 1186.180, 10.020, 0, 0, 0, 1048576, 0, '', 'full rest after the pull before the Hydromancer row')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
