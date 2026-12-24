-- Locked doors the plans did not name for the run's door hold (TBF #1265).
--
-- The leg's door hold reads ai_dungeon_leg_need mode 2 (Door): object, key item, Lockpicking skill, item name and
-- where a player gets it. Every plan had no such row after its migration, so the bots walked through every locked
-- door and a real player without the key was left behind. This file adds one Door row per locked door on the first
-- leg whose route crosses it (one row per leg and key: the table's key is (plan, leg, item), and the run reads one
-- door per leg). Not for blackrock_depths or scholomance: those plans are being changed by others.
--
-- The guards check the exact door-crossing step rows and plan step counts of the six plans; any other layout, or a
-- second run, changes nothing. Only ai_dungeon_leg_need rows are inserted; no step, unit, leg or plan row changes.
START TRANSACTION;
SET @g_locked_doors := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_north' AND `leg` = 2 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (384.28)) < 0.05 AND ABS(`y` - (391.12)) < 0.05 AND ABS(`z` - (-0.97)) < 0.05);
SET @g_locked_doors := @g_locked_doors = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_north') = 195
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_north' AND `leg` = 3 AND `seq` = 18 AND `kind` = 'move' AND ABS(`x` - (495.467)) < 0.05 AND ABS(`y` - (487.2)) < 0.05 AND ABS(`z` - (30.438)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 101 AND `kind` = 'pull' AND ABS(`x` - (53.42)) < 0.05 AND ABS(`y` - (508.31)) < 0.05 AND ABS(`z` - (-23.3)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west') = 464
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 25 AND `kind` = 'move' AND ABS(`x` - (111.038)) < 0.05 AND ABS(`y` - (621.148)) < 0.05 AND ABS(`z` - (-26.955)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scarlet_armory' AND `leg` = 1 AND `seq` = 45 AND `kind` = 'move' AND ABS(`x` - (1938.933)) < 0.05 AND ABS(`y` - (-429.6)) < 0.05 AND ABS(`z` - (17.095)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scarlet_armory') = 75
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scarlet_cathedral' AND `leg` = 0 AND `seq` = 26 AND `kind` = 'move' AND ABS(`x` - (1074.51)) < 0.05 AND ABS(`y` - (1395.81)) < 0.05 AND ABS(`z` - (30.313)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'scarlet_cathedral') = 99
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 160 AND `kind` = 'move' AND ABS(`x` - (3641)) < 0.05 AND ABS(`y` - (-3144)) < 0.05 AND ABS(`z` - (136.211)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 162 AND `kind` = 'move' AND ABS(`x` - (3651.671)) < 0.05 AND ABS(`y` - (-3116.822)) < 0.05 AND ABS(`z` - (134.94)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live') = 254
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 2 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (3544.267)) < 0.05 AND ABS(`y` - (-3068.266)) < 0.05 AND ABS(`z` - (135.74)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'move' AND ABS(`x` - (3570)) < 0.05 AND ABS(`y` - (-3446)) < 0.05 AND ABS(`z` - (137.14)) < 0.05) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead') = 361
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `seq` = 82 AND `kind` = 'move' AND ABS(`x` - (3726.945)) < 0.05 AND ABS(`y` - (-3598.121)) < 0.05 AND ABS(`z` - (142.674)) < 0.05) = 1;
SELECT @g_locked_doors AS guard_expect_1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'dire_maul_north', 2, 18266, 2, 0, 177219, 'Gordok Courtyard Door Key', 'Dire Maul: Fengus''s Chest (100 %)', 'Courtyard Door 177219: leg 2 seq 0 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'dire_maul_north' AND `leg` = 2 AND `item` = 18266);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'dire_maul_north', 3, 18268, 2, 200, 177217, 'Gordok Inner Door Key', 'Dire Maul: Guard Mol''dar (100 %)', 'Gordok Inner Door 177217: leg 3 seq 18 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'dire_maul_north' AND `leg` = 3 AND `item` = 18268);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'dire_maul_west', 0, 18249, 2, 300, 177221, 'Crescent Key', 'Dire Maul East: Pusillin (100 %)', 'Door 177221: leg 0 seq 101 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `item` = 18249);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'dire_maul_west', 5, 18249, 2, 300, 179550, 'Crescent Key', 'Dire Maul East: Pusillin (100 %)', 'Door 179550: leg 5 seq 25 walk line passes it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `item` = 18249);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'scarlet_armory', 1, 7146, 2, 175, 101854, 'The Scarlet Key', 'Scarlet Monastery Library chest (Arcanist Doan)', 'Herod''s Door 101854: leg 1 seq 45 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'scarlet_armory' AND `leg` = 1 AND `item` = 7146);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'scarlet_cathedral', 0, 7146, 2, 175, 104591, 'The Scarlet Key', 'Scarlet Monastery Library chest (Arcanist Doan)', 'Chapel Door 104591: leg 0 seq 26 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'scarlet_cathedral' AND `leg` = 0 AND `item` = 7146);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'stratholme_live', 0, 7146, 2, 175, 175967, 'The Scarlet Key', 'Scarlet Monastery Library chest (Arcanist Doan)', 'The Bastion Door 175967: leg 0 seq 162 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `item` = 7146);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'stratholme_live', 2, 7146, 2, 175, 176194, 'The Scarlet Key', 'Scarlet Monastery Library chest (Arcanist Doan)', 'Hall of the High Command 176194: leg 2 seq 14 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'stratholme_live' AND `leg` = 2 AND `item` = 7146);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'stratholme_undead', 0, 12382, 2, 300, 175352, 'Key to the City', 'Stratholme: Magistrate Barthilas (100 %)', 'King''s Square Gate 175352: leg 0 seq 55 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `item` = 12382);
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'stratholme_undead', 1, 12382, 2, 300, 175357, 'Key to the City', 'Stratholme: Magistrate Barthilas (100 %)', 'Gauntlet Gate 175357: leg 1 seq 82 crosses it' FROM DUAL
  WHERE @g_locked_doors = 1 AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_leg_need` WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `item` = 12382);
COMMIT;
