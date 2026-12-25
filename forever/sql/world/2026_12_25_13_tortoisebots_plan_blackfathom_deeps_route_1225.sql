-- blackfathom_deeps: map 48, 7 legs, 394 steps, 142 pull groups, 196 unit rows
-- Blackfathom Deeps route as it passed a full run on 25 December 2026 on core 0.1.44: 394 of 394 steps, 0 deaths,
-- 0 wipes, 0 pauses, 0 helps. New to the committed rows: 10 move rows (leg 2 seq 83-92) walk round the pools before the pull
-- at -342,10, which the lead bot had crossed straight through the air; and the two approach rows before the shut Portal of
-- Aku'mai 21117 (leg 5 seq 32 and 33) stop 8-9 yd earlier, so no member's formation place lies past the portal.
-- Guard: the committed plan (384 steps, 196 unit rows). A second apply changes nothing; only this plan is touched.

START TRANSACTION;
SET @g_bfdroute := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps');
SET @g_bfdroute := @g_bfdroute = 384
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackfathom_deeps') = 196
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 82 AND `kind` = 'pull' AND ABS(`x` - (-422.53)) < 0.005 AND ABS(`y` - (109.43)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 83 AND `kind` = 'pull' AND ABS(`x` - (-342.43)) < 0.005 AND ABS(`y` - (9.77)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 32 AND `kind` = 'move' AND ABS(`x` - (-814.133)) < 0.005 AND ABS(`y` - (-197.6)) < 0.005) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 33 AND `kind` = 'move' AND ABS(`x` - (-821.867)) < 0.005 AND ABS(`y` - (-197.6)) < 0.005) = 1;
SELECT @g_bfdroute AS guard_expect_1;
-- the later rows of leg 2 move down by 10, in two passes so no key is taken twice
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 83 AND 999;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 990 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 1083 AND 1999;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 83 AND 999;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 990 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 1083 AND 1999;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,83,'move',0,-457,104,-55.8,0,0,'','walk round the pools on the mesh (1/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,84,'move',0,-433,100,-55.8,0,0,'','walk round the pools on the mesh (2/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,85,'move',0,-412,114,-55.8,0,0,'','walk round the pools on the mesh (3/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,86,'move',0,-399,138,-55.8,0,0,'','walk round the pools on the mesh (4/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,87,'move',0,-375.5,137.9,-52.0,0,0,'','walk round the pools on the mesh (5/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,88,'move',0,-354.1,113.6,-51.0,0,0,'','walk round the pools on the mesh (6/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,89,'move',0,-350.4,92,-45.1,0,0,'','walk round the pools on the mesh (7/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,90,'move',0,-358.9,64,-57.9,0,0,'','walk round the pools on the mesh (8/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,91,'move',0,-362,44,-57.9,0,0,'','walk round the pools on the mesh (9/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,92,'move',0,-354,24,-57.8,0,0,'','walk round the pools on the mesh (10/10)' FROM DUAL WHERE @g_bfdroute = 1;
UPDATE `ai_dungeon_step` SET `y` = -190 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 32 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `y` = -189 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 33 AND `kind` = 'move';
COMMIT;
