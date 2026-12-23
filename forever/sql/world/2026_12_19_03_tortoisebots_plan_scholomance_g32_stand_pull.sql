-- Scholomance leg 0 (global step = seq - 2): pull group 31 first, then group 32 from the new sight stand.
-- Swaps seq 68 (group 32) and seq 70 (group 31) through free seq 900; seq 69 becomes the group 32 stand
-- 189.300 128.100 109.750. The hall Adept pull at seq 66 and every count stay unchanged.
-- Guards compare coordinates with ABS(x - v) < 0.05, never =, on the live chain rows (abc). Idempotent: on the
-- AFTER state no guard matches. One transaction; no row added or removed.
START TRANSACTION;
-- group 32 (seq 68) -> 900: its three unit rows, then the step
UPDATE `ai_dungeon_step_unit` SET `seq` = 900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 0 AND `entry` = 10469
    AND ABS(`x` - 184.448) < 0.05 AND ABS(`y` - 116.570) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 1 AND `entry` = 10477
    AND ABS(`x` - 181.724) < 0.05 AND ABS(`y` - 115.292) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `idx` = 2 AND `entry` = 10498
    AND ABS(`x` - 183.815) < 0.05 AND ABS(`y` - 113.239) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step` SET `seq` = 900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND `kind` = 'pull'
    AND `entries` = '10469,10477,10498' AND `flags` = 8320
    AND ABS(`x` - 183.330) < 0.05 AND ABS(`y` - 115.030) < 0.05;
-- group 31 (seq 70) -> 68: its four unit rows, then the step
UPDATE `ai_dungeon_step_unit` SET `seq` = 68
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 0 AND `entry` = 10477
    AND ABS(`x` - 175.234) < 0.05 AND ABS(`y` - 136.705) < 0.05 AND ABS(`z` - 109.637) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 68
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 1 AND `entry` = 10487
    AND ABS(`x` - 173.160) < 0.05 AND ABS(`y` - 127.189) < 0.05 AND ABS(`z` - 109.709) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 68
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 2 AND `entry` = 10498
    AND ABS(`x` - 170.960) < 0.05 AND ABS(`y` - 132.657) < 0.05 AND ABS(`z` - 109.667) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 68
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `idx` = 3 AND `entry` = 10469
    AND ABS(`x` - 171.380) < 0.05 AND ABS(`y` - 136.536) < 0.05 AND ABS(`z` - 109.638) < 0.05;
UPDATE `ai_dungeon_step` SET `seq` = 68,
  `comment` = 'pull group 31 first (stand pull from seq 67; group 32 next: its body/step-off way runs within 18.5 yd of the Protector)'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 70 AND `kind` = 'pull'
    AND `entries` = '10477,10487,10498,10469' AND `flags` = 8320
    AND ABS(`x` - 172.770) < 0.05 AND ABS(`y` - 132.880) < 0.05;
-- group 32 (seq 900) -> 70
UPDATE `ai_dungeon_step_unit` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 900 AND `idx` = 0 AND `entry` = 10469
    AND ABS(`x` - 184.448) < 0.05 AND ABS(`y` - 116.570) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 900 AND `idx` = 1 AND `entry` = 10477
    AND ABS(`x` - 181.724) < 0.05 AND ABS(`y` - 115.292) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step_unit` SET `seq` = 70
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 900 AND `idx` = 2 AND `entry` = 10498
    AND ABS(`x` - 183.815) < 0.05 AND ABS(`y` - 113.239) < 0.05 AND ABS(`z` - 109.723) < 0.05;
UPDATE `ai_dungeon_step` SET `seq` = 70,
  `comment` = 'pull group 32 (group 31 dead; stand pull from seq 69, the sight point r18a/r18b opened from; clearance 15 yd)'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 900 AND `kind` = 'pull'
    AND `entries` = '10469,10477,10498' AND `flags` = 8320
    AND ABS(`x` - 183.330) < 0.05 AND ABS(`y` - 115.030) < 0.05;
-- seq 69: the group 32 stand (old stand 199.305 129.775 -> sight point 189.300 128.100 109.750)
UPDATE `ai_dungeon_step` SET `x` = 189.300, `y` = 128.100, `z` = 109.750,
  `comment` = 'group 32 stand: r18b first sight point (10498), 0.9 yd from r18a (10477); 12.5-15.9 yd from group 32; group 31 dead'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 69 AND `kind` = 'move'
    AND ABS(`x` - 199.305) < 0.05 AND ABS(`y` - 129.775) < 0.05;
COMMIT;
