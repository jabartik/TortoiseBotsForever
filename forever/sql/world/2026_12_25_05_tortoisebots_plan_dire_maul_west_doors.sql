-- dire_maul_west: map 429, 6 legs, 467 steps, 89 pull groups, 238 unit rows
-- Dire Maul West: a stand before Door 177211 and its click rows right before the row 460 crossing; the door closes by itself.
-- Generated for door-rows-1225: guarded on the plan counts and the moved rows; a second run changes nothing.

START TRANSACTION;
SET @g_dmw := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 24 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (63.038)) < 0.005 AND ABS(`y` - (648.081)) < 0.005 AND ABS(`z` - (-24.518)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'approach path');
SET @g_dmw := @g_dmw = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 25 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (111.038)) < 0.005 AND ABS(`y` - (621.148)) < 0.005 AND ABS(`z` - (-26.955)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'approach path') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 29 AND `kind` = 'boss' AND `entry` = 11486 AND ABS(`x` - (132.626)) < 0.005 AND ABS(`y` - (625.913)) < 0.005 AND ABS(`z` - (-48.384)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 262144 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 29 AND `idx` = 0 AND `entry` = 11486 AND ABS(`x` - (132.626)) < 0.005 AND ABS(`y` - (625.913)) < 0.005 AND ABS(`z` - (-48.384)) < 0.005 AND `role` = 'boss' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west') = 464
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west') = 238
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `kind` = 'pull') = 89
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0) = 200
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 0) = 121
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 1) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 1) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 81
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 51
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 3) = 57
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3) = 25
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 4) = 95
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 4) = 40
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5) = 30
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 5) = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000 WHERE @g_dmw = 1 AND `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` BETWEEN 25 AND 29;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000 WHERE @g_dmw = 1 AND `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` BETWEEN 25 AND 29;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 997 WHERE @g_dmw = 1 AND `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` BETWEEN 1025 AND 1029;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 997 WHERE @g_dmw = 1 AND `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 1029;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'dire_maul_west', 5, 25, 'move', 0, 102.398, 625.996, -26.516, 0, 0, 0, 0, 0, '', 'stand 4.4 yd before Door 177211 on the near side, for the click and crossing' FROM DUAL WHERE @g_dmw = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'dire_maul_west', 5, 26, 'open', 177211, 106.086, 623.682, -26.2682, 0, 0, 0, 0, 0, '', 'open Door 177211 right before the crossing (the door closes by itself)' FROM DUAL WHERE @g_dmw = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'dire_maul_west', 5, 27, 'wait_object', 177211, 106.086, 623.682, -26.2682, 0, 0, 1, 0, 60, '', 'wait for object 177211 active right after the click' FROM DUAL WHERE @g_dmw = 1;
COMMIT;
