-- blackrock_depths: map 230, 10 legs, 951 steps, 253 pull groups, 959 unit rows
-- Blackrock Depths leg 2 seq 33 (step 473, TBF #1265): the 2026_12_22_00 brdseg470 migration turned the group 2 stand pull
-- into a move because the pack was dead in one paused run (brdseg470-1222-0622). In a fresh run the pack (spawns
-- 20047786-20047790) is alive and the party walks into it, so this migration puts back the step row and its five pack unit
-- rows exactly as they are at 644c7f6bb: kind pull, entries 8894,8893,8895, radius 10, param 15, flags 83894400, at
-- 669.12 136.16 -73.31, the original comment and unit rows. The second brdseg470 fix (leg 3 seq 5 at 712 0 -45.8) stays.
-- Guarded: only when leg 2 seq 33 is the brdseg470 move (its comment) and has 0 unit rows; the five rows are staged at
-- leg 255 and moved into leg 2 seq 33 only when the guard holds, then any leftover staging rows are deleted, so a second
-- run changes 0 rows and a plan that never had the brdseg470 migration is unchanged. Never edit once applied.
START TRANSACTION;
SET @tb_brdseg470_restore_ok := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'move'
    AND `comment` = 'fx-brdseg470-s473: group 2 dead at pause 473; was stand pull 8894,8893,8895 at 669.12 136.16');
SET @tb_brdseg470_restore_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33);
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `entry` = 0, `x` = 669.120, `y` = 136.160, `z` = -73.310,
  `radius` = 10.000, `item` = 0, `param` = 15, `flags` = 83894400, `timeout_s` = 0, `entries` = '8894,8893,8895',
  `comment` = 'pull group 2 (patrol formation 20047786, path 800477860) FIRST: NoWalk stand pull from 640.5 136, fought back at 636.7 122.3; way clearance 15',
  `door` = 0, `vendor` = 0, `vendor_item` = 0, `vendor_count` = 0, `object_state` = 0
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'move'
    AND `comment` = 'fx-brdseg470-s473: group 2 dead at pause 473; was stand pull 8894,8893,8895 at 669.12 136.16'
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
INSERT IGNORE INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 255, 0, 0, 8894, 666.015, 138.885, -73.314, 'pack', ''),
('blackrock_depths', 255, 0, 1, 8893, 668.086, 137.350, -73.314, 'pack', ''),
('blackrock_depths', 255, 0, 2, 8895, 668.276, 135.126, -73.314, 'pack', ''),
('blackrock_depths', 255, 0, 3, 8893, 670.624, 135.459, -73.314, 'pack', ''),
('blackrock_depths', 255, 0, 4, 8894, 672.606, 134.002, -73.314, 'pack', '');
UPDATE `ai_dungeon_step_unit` SET `leg` = 2, `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0 AND `idx` = 0
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
UPDATE `ai_dungeon_step_unit` SET `leg` = 2, `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0 AND `idx` = 1
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
UPDATE `ai_dungeon_step_unit` SET `leg` = 2, `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0 AND `idx` = 2
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
UPDATE `ai_dungeon_step_unit` SET `leg` = 2, `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0 AND `idx` = 3
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
UPDATE `ai_dungeon_step_unit` SET `leg` = 2, `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0 AND `idx` = 4
    AND @tb_brdseg470_restore_ok = 1 AND @tb_brdseg470_restore_units = 0;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 255 AND `seq` = 0;
COMMIT;
