-- gnomeregan: map 90, 5 legs, 182 steps, 79 pull groups, 168 unit rows
-- Gnomeregan: the click rows for The Final Chamber 142207 before row 179 (leg 4 seq 4).
-- Generated for door-rows-1225: guarded on the plan counts and the moved rows; a second run changes nothing.

START TRANSACTION;
SET @g_gnom := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-627.18)) < 0.005 AND ABS(`y` - (695.97)) < 0.005 AND ABS(`z` - (-327)) < 0.005 AND ABS(`radius` - (16.4)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '6234,6212,6232' AND `comment` = 'pull group 2');
SET @g_gnom := @g_gnom = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-591.21)) < 0.005 AND ABS(`y` - (684.01)) < 0.005 AND ABS(`z` - (-326.98)) < 0.005 AND ABS(`radius` - (18.6)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '6232,6224,6234' AND `comment` = 'pull group 3') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 5 AND `kind` = 'boss' AND `entry` = 7800 AND ABS(`x` - (-531.324)) < 0.005 AND ABS(`y` - (670.159)) < 0.005 AND ABS(`z` - (-325.185)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 0 AND `entry` = 6232 AND ABS(`x` - (-591.665)) < 0.005 AND ABS(`y` - (689.392)) < 0.005 AND ABS(`z` - (-326.961)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 1 AND `entry` = 6224 AND ABS(`x` - (-592.591)) < 0.005 AND ABS(`y` - (684.311)) < 0.005 AND ABS(`z` - (-326.979)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 2 AND `entry` = 6224 AND ABS(`x` - (-588.535)) < 0.005 AND ABS(`y` - (691.862)) < 0.005 AND ABS(`z` - (-326.979)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 3 AND `entry` = 6234 AND ABS(`x` - (-593.833)) < 0.005 AND ABS(`y` - (679.447)) < 0.005 AND ABS(`z` - (-326.956)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 4 AND `entry` = 6224 AND ABS(`x` - (-589.443)) < 0.005 AND ABS(`y` - (686.069)) < 0.005 AND ABS(`z` - (-327.001)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 5 AND `entry` = 6224 AND ABS(`x` - (-590.225)) < 0.005 AND ABS(`y` - (681.49)) < 0.005 AND ABS(`z` - (-327.04)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 4 AND `idx` = 6 AND `entry` = 6224 AND ABS(`x` - (-592.17)) < 0.005 AND ABS(`y` - (675.474)) < 0.005 AND ABS(`z` - (-326.956)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` = 5 AND `idx` = 0 AND `entry` = 7800 AND ABS(`x` - (-531.324)) < 0.005 AND ABS(`y` - (670.159)) < 0.005 AND ABS(`z` - (-325.185)) < 0.005 AND `role` = 'boss' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan') = 180
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan') = 168
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `kind` = 'pull') = 79
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 0) = 39
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 0) = 36
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 1) = 45
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 1) = 64
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 2) = 38
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 2) = 14
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 3) = 52
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 3) = 41
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 4) = 6
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 4) = 13;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000 WHERE @g_gnom = 1 AND `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` BETWEEN 4 AND 5;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000 WHERE @g_gnom = 1 AND `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` BETWEEN 4 AND 5;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 998 WHERE @g_gnom = 1 AND `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` BETWEEN 1004 AND 1005;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 998 WHERE @g_gnom = 1 AND `plan` = 'gnomeregan' AND `leg` = 4 AND `seq` BETWEEN 1004 AND 1005;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'gnomeregan', 4, 4, 'open', 142207, -618.608, 691.118, -327.049, 0, 0, 0, 0, 0, '', 'open The Final Chamber 142207 before leg 4 seq 4 (pull group 3)' FROM DUAL WHERE @g_gnom = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'gnomeregan', 4, 5, 'wait_object', 142207, -618.608, 691.118, -327.049, 0, 0, 1, 0, 60, '', 'wait for object 142207 active after the click (The Final Chamber)' FROM DUAL WHERE @g_gnom = 1;
COMMIT;
