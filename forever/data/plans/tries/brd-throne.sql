-- Blackrock Depths throne approach trial, map 230. Back up the plan rows and use a fresh instance per segment.
-- Apply and reload with .tb plan reload when fits is 1. A fit of 0 leaves the rows as found.
-- Can run alone or with route-blackrock_depths.sql and brd-group11.sql. Apply and undo in any order.
-- This trial checks steps and units in legs 8 and 9.
-- Use .tb run start <leader> blackrock_depths from step A until step B. From counts from 0.
-- Until counts from 1 and stops before its row.
-- Use earlier rows for setup so the prior groups are cleared and the door is open before the new stand.
-- Record lowest party health, healer mana at first contact, and the spawn IDs of any extra kills.
-- 8/36: from step 829 until step 832 alone, or from step 840 until step 843 with all three.
--   Gather at (1171.293, -410.462, -99.006). Watch all three 8911 and incoming damage.
-- 8/136: from step 928 until step 933 alone, or from step 939 until step 944 with all three.
--   Gather at (1386.667, -704, -92.065). Keep both groups alive at the start.
--   Watch the door, the shot and where group 60 fights. Count six from group 60 and five from group 61.
--   Check that group 61 stays out until its own pull. Record blocked shots or any tank step off the stand.
-- 9/8: from step 955 until step 958 alone, or from step 966 until step 969 with all three.
--   Gather at (1395, -772, -92.6). Watch the shot uphill and all five units returning.
-- 9/10: from step 957 until step 960 alone, or from step 968 until step 971 with all three.
--   Gather at (1398, -788, -91.8). Watch for a fleeing unit and keep 9019 and 8929 idle.
-- Use brd-throne-undo.sql and reload after the trial.

-- Step  | Finding             | Real or not      | Why                              | Cure
-- 8/36  | Three 8911          | Isolated fight   | Other homes are 75.9+ yd away    | Keep the row
-- 8/136 | Group 60 spillover  | Waking possible  | 18.1 yd from pull 60 to unit 61  | Pull 60 from 8/133
-- 9/8   | Five units          | Existing stand   | First target is 23.6 yd away     | Keep the stand
-- 9/10  | Five units          | Existing stand   | First target is 25.5 yd away     | Keep the stand
-- Group 60 stands below group 61 at (1403.32, -727.54, -91.9). Their nearest homes are 14.4 yd apart,
-- beyond the 10 yd assist check. Moving toward group 61 in the fight at 8/135 can wake it before group 60
-- clears. Five plus four fits surviving group 60 units, but the kill count alone cannot identify them.
-- From the played 8/133 point, group 61 is at least 45.7 yd away.
-- The checked spawn and path files show no nearby walker. The runner report has no hit at the four low rows.
-- It flags a possible runner from 8/135 to the single unit at 9/2, and only possible destinations from 9/10.
-- No planned rest nearby. Healer mana and line of sight in those fights are unknown.
-- Existing stand provenance: 2026_12_22_02_tortoisebots_plan_blackrock_depths_brd47_merged_plan.sql:2542-2546.
-- The earlier boss clearances of 47 and 60 yd are preserved. The new stand is farther from both boss homes.
-- Three group 60 homes are beyond 28.5 yd from the stand. Check that the first shot draws them or that a short
-- step gives a shot. Sight still needs a live check. A blocked shot should pause the trial before a plain pull.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` IN (8,9)) = '171:374670101363';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'blackrock_depths' AND `leg` IN (8,9)) = '259:580876089946';
SELECT @fit AS `fits`;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 135 AND 152 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 10135 AND 10152 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 135 AND 152 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 10135 AND 10152 AND @fit = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 8, 135, 'move', 1386.667, -704.0, -92.065, 64, 'stand for group 60'
  FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 16785408
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 136 AND @fit = 1;
COMMIT;
