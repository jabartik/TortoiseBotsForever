-- blackrock_depths: map 230, 10 legs, 959 steps, 248 pull groups, 928 unit rows
-- Blackrock Depths: over the stone bridge instead of three teleports (TBF #1265).
-- Played live as brd-route-1224; UNPROVEN as one clean run. Not on top of any other live file.
-- WHY: steps 542 and 723 rose 26 yd by a teleport, 620 was a 26 yd drop. The Shadowforge Lock opens a bridge, and shuts the highway.
-- NOW: everything on and behind the highway first (Incendius, Fineous), then the lock, the bridge once, Angerforge, Argelmach, the bar.
-- New legs: 3 Lord Incendius, 4 Fineous Darkvire, 5 General Angerforge, 6 Golem Lord Argelmach, 7 Ambassador Flamelash.
-- After it: 959 steps, 928 unit rows, 248 pulls. Lock step 642, gate wait 647, bridge 648 to 651.
-- One leg_need row: Shadowforge Key 11000 or Lockpicking 250 at the lock.
-- Guard on the old rows and plan counts: a second apply changes nothing. After: .tb plan reload, then a FRESH instance. Never replan a run past step 541 onto it.
START TRANSACTION;
SET @rows_brdroute := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths');
SET @rows_brdroute := @rows_brdroute = 958
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths')=928
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=3)=55
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=4)=58
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=5)=65
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=6)=17
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7)=105
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths' AND `leg`=3)=75
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths' AND `leg`=4)=43
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths' AND `leg`=5)=88
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths' AND `leg`=6)=30
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan`='blackrock_depths' AND `leg`=7)=46
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=3 AND `seq`=0 AND `kind`='move' AND ABS(`x` - (686.517)) < 0.005 AND ABS(`y` - (137.067)) < 0.005 AND ABS(`z` - (-72.871)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=3 AND `seq`=34 AND `kind`='pull' AND ABS(`x` - (739.45)) < 0.005 AND ABS(`y` - (-57.81)) < 0.005 AND `entries`='8895,8892,8894,8893,8921')=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=3 AND `seq`=35 AND `kind`='move' AND ABS(`x` - (742.9)) < 0.005 AND ABS(`y` - (-85.3)) < 0.005 AND ABS(`z` - (-45.7)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=3 AND `seq`=54 AND `kind`='boss' AND `entry`=9033 AND ABS(`x` - (652.39)) < 0.005 AND ABS(`y` - (21.374)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=4 AND `seq`=0 AND `kind`='move' AND ABS(`x` - (676)) < 0.005 AND ABS(`y` - (30)) < 0.005 AND ABS(`z` - (-59)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=4 AND `seq`=57 AND `kind`='boss' AND `entry`=8983 AND `entries`='8906,8907' AND ABS(`x` - (846.801)) < 0.005 AND ABS(`y` - (16.281)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=5 AND `seq`=0 AND `kind`='move' AND ABS(`x` - (746.7)) < 0.005 AND ABS(`y` - (-128)) < 0.005 AND ABS(`z` - (-72.3)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=5 AND `seq`=64 AND `kind`='boss' AND `entry`=9017 AND ABS(`x` - (893.546)) < 0.005 AND ABS(`y` - (-267.056)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=6 AND `seq`=0 AND `kind`='move' AND ABS(`x` - (906.133)) < 0.005 AND ABS(`y` - (-278.933)) < 0.005 AND ABS(`z` - (-71.798)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=6 AND `seq`=16 AND `kind`='boss' AND `entry`=9056 AND `entries`='8897,8905' AND ABS(`x` - (963.267)) < 0.005 AND ABS(`y` - (-343.735)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=0 AND `kind`='move' AND ABS(`x` - (927.841)) < 0.005 AND ABS(`y` - (-308.451)) < 0.005 AND ABS(`z` - (-71.669)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=20 AND `kind`='move' AND ABS(`x` - (700.5)) < 0.005 AND ABS(`y` - (-126.4)) < 0.005 AND ABS(`z` - (-45.7)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=21 AND `kind`='move' AND ABS(`x` - (757.6)) < 0.005 AND ABS(`y` - (-62.4)) < 0.005 AND ABS(`z` - (-44.9)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=22 AND `kind`='move' AND ABS(`x` - (756.8)) < 0.005 AND ABS(`y` - (-66.4)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=23 AND `kind`='move' AND ABS(`x` - (746.667)) < 0.005 AND ABS(`y` - (-21.333)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=24 AND `kind`='move' AND ABS(`x` - (721.333)) < 0.005 AND ABS(`y` - (16)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=25 AND `kind`='move' AND ABS(`x` - (755.467)) < 0.005 AND ABS(`y` - (16.533)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=26 AND `kind`='move' AND ABS(`x` - (789.565)) < 0.005 AND ABS(`y` - (-20.036)) < 0.005)=1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan`='blackrock_depths' AND `leg`=7 AND `seq`=104 AND `kind`='boss' AND `entry`=9156 AND ABS(`x` - (1009.75)) < 0.005 AND ABS(`y` - (-239.017)) < 0.005)=1;
SET @legs_ok := IF((SELECT COUNT(*) FROM `ai_dungeon_leg` WHERE `plan`='blackrock_depths' AND ((`leg`=3 AND `name`='general_angerforge') OR (`leg`=4 AND `name`='golem_lord_argelmach') OR (`leg`=5 AND `name`='lord_incendius') OR (`leg`=6 AND `name`='fineous_darkvire')))=4,1,0);
SET @need_ok := IF((SELECT COUNT(*) FROM `ai_dungeon_leg_need` WHERE `plan`='blackrock_depths')=0,1,0);
SELECT @rows_brdroute AS guard_expect_1;
DELETE FROM `ai_dungeon_step` WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=3 AND `seq`=35;
DELETE FROM `ai_dungeon_step` WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=7 AND `seq` BETWEEN 21 AND 25;
UPDATE `ai_dungeon_step` SET `leg`=`leg`+100 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg` BETWEEN 3 AND 7;
UPDATE `ai_dungeon_step_unit` SET `leg`=`leg`+100 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg` BETWEEN 3 AND 7;
UPDATE `ai_dungeon_step` SET `leg`=3, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=103 AND `seq` BETWEEN 0 AND 34;
UPDATE `ai_dungeon_step` SET `leg`=3, `seq`=`seq`+35 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=105 AND `seq` BETWEEN 0 AND 64;
UPDATE `ai_dungeon_step` SET `leg`=4, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=106 AND `seq` BETWEEN 0 AND 16;
UPDATE `ai_dungeon_step` SET `leg`=5, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 0 AND 16;
UPDATE `ai_dungeon_step` SET `leg`=5, `seq`=`seq`+2 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 17 AND 20;
UPDATE `ai_dungeon_step` SET `leg`=5, `seq`=`seq`-8 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=103 AND `seq` BETWEEN 36 AND 54;
UPDATE `ai_dungeon_step` SET `leg`=6, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=104 AND `seq` BETWEEN 0 AND 57;
UPDATE `ai_dungeon_step` SET `leg`=7, `seq`=`seq`-26 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 26 AND 104;
UPDATE `ai_dungeon_step_unit` SET `leg`=3, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=103 AND `seq` BETWEEN 0 AND 34;
UPDATE `ai_dungeon_step_unit` SET `leg`=3, `seq`=`seq`+35 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=105 AND `seq` BETWEEN 0 AND 64;
UPDATE `ai_dungeon_step_unit` SET `leg`=4, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=106 AND `seq` BETWEEN 0 AND 16;
UPDATE `ai_dungeon_step_unit` SET `leg`=5, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 0 AND 16;
UPDATE `ai_dungeon_step_unit` SET `leg`=5, `seq`=`seq`+2 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 17 AND 20;
UPDATE `ai_dungeon_step_unit` SET `leg`=5, `seq`=`seq`-8 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=103 AND `seq` BETWEEN 36 AND 54;
UPDATE `ai_dungeon_step_unit` SET `leg`=6, `seq`=`seq`+0 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=104 AND `seq` BETWEEN 0 AND 57;
UPDATE `ai_dungeon_step_unit` SET `leg`=7, `seq`=`seq`-26 WHERE @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=107 AND `seq` BETWEEN 26 AND 104;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,17,'move',0,613,-52,-60,0,0,0,64,0,'','brd-route: stand at the Shadowforge Lock; the highway is finished, the lock shuts it' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,18,'open',161460,615.614,-49.782,-60.056,0,11000,0,0,0,'','brd-route: Shadowforge Lock, Shadowforge Key 11000 or Lockpicking 250; opens the bridge gate 161516 after 20 to 32 s' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,23,'wait_object',161516,702.108,-125.745,-45.712,0,0,1,0,90,'','brd-route: wait until the bridge gate is open' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,24,'move',0,700.5,-126.4,-45.7,0,0,0,64,0,'','brd-route: west end of the bridge, exact launch' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,25,'move_hop_exact',0,711,-116.2,-45.9,0,0,0,0,0,'','brd-route: onto the bridge, 15 yd, floor all the way; the walk map breaks at the gate' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,26,'move',0,735,-93,-45.9,0,0,0,64,0,'','brd-route: over the bridge, exact launch' FROM DUAL WHERE @rows_brdroute=1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`) SELECT 'blackrock_depths',5,27,'move_hop_exact',0,744.5,-83.5,-45.8,0,0,0,0,0,'','brd-route: off the bridge onto the upper floor, 13 yd; the walk map breaks at the end' FROM DUAL WHERE @rows_brdroute=1;
UPDATE `ai_dungeon_leg` SET `name`='lord_incendius' WHERE @legs_ok=1 AND @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=3;
UPDATE `ai_dungeon_leg` SET `name`='fineous_darkvire' WHERE @legs_ok=1 AND @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=4;
UPDATE `ai_dungeon_leg` SET `name`='general_angerforge' WHERE @legs_ok=1 AND @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=5;
UPDATE `ai_dungeon_leg` SET `name`='golem_lord_argelmach' WHERE @legs_ok=1 AND @rows_brdroute=1 AND `plan`='blackrock_depths' AND `leg`=6;
INSERT INTO `ai_dungeon_leg_need` (`plan`,`leg`,`item`,`mode`,`pick`,`object`,`name`,`how`,`comment`) SELECT 'blackrock_depths',5,11000,2,250,161460,'Shadowforge Key','Dark Iron Legacy quest','brd-route: the Shadowforge Lock opens the bridge to General Angerforge' FROM DUAL WHERE @rows_brdroute=1 AND @need_ok=1;
COMMIT;
