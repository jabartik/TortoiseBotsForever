-- Blackrock Depths hub trial, map 230. Back up the plan rows and use a fresh instance for each run.
-- Apply to the shipped 965-step route and use .tb plan reload when fits is 1.
-- Use brd-hub-undo.sql and reload to return to the shipped route.
-- Clear through leg 1 seq 117 for setup. Gather at (546.667, -106.133, -61.131). Leave the hub groups alive.
-- Start with .tb run start <leader> blackrock_depths from step 194 until step 204.
-- Start counts from 0. Until counts from 1 and stops before its row. For the shipped comparison, use until step 203.
-- Kill groups 24 and 23 first (steps 195 and 196). Step 197 is the rest and step 198 pulls group 22.
-- Include groups 19 and 20 at steps 200 and 202. Keep the party on the route and let the tank pick targets.
-- For every fight, record kills, the lowest health of any member, and healer mana at the start and its lowest reading.
-- Record the spawn IDs of extra kills and any group that joins before its pull.
-- Count the trial as better than shipped if all three runs have at most 8 kills per fight and nobody falls below 30%.
-- The rest uses the usual full-rest target of 95% health and mana. Record a timeout or a fight during the rest.

-- The shipped order is 24, 23, 22. The two fights before group 22 had 11 and 5 kills. Group 22 had 14 kills,
-- tank health fell to 16%, and healer mana ran out. The sight search found no usable hiding point within 15 yd.
-- Offline estimates below use the pinned map 230 spawns and paths, plan_pull_reach.py, plan_runners.py and
-- plan_blind_stands.py. There is no map 230 formation export or local sight check. The recorded patrol paths can
-- pass through the area. A path's distance does not say where the patroller was when the party fought.
-- Distances are in yards, to the group 22 pull point and to the straight final approach from the group 23 point.
-- A moving patrol's distances are to its path. Other distances are to spawn homes. Runner means flees for help.
-- Shipped owner | Spawn | Entry | Pull point | Approach | Movement
-- Group 24 | 20090704 | 8891 | 45.5 | 31.5 | runner, already cleared
-- Group 24 | 20090708 | 8891 | 51.6 | 35.2 | runner, already cleared
-- Group 24 | 20090908 | 8909 | 53.4 | 34.8 | stands, already cleared
-- Group 24 | 20090910 | 8909 | 47.8 | 30.5 | stands, already cleared
-- Group 23 | 20047816 | 8891 | 26.4 | 2.6 | runner, already cleared
-- Group 23 | 20047821 | 8892 | 24.7 | 1.1 | runner, wanders with no recorded range, already cleared
-- Group 23 | 20090859 | 8891 | 25.4 | 3.2 | runner, already cleared
-- Group 23 | 20090864 | 8891 | 28.0 | 1.9 | runner, already cleared
-- Group 23 | 20091040 | 8891 | 29.5 | 2.8 | runner, already cleared
-- Group 22 | 20045906 | 8909 | 6.1 | 6.1 | stands
-- Group 22 | 20045907 | 8909 | 2.7 | 1.0 | stands
-- Group 22 | 20047819 | 8891 | 5.9 | 5.7 | runner
-- Group 22 | 20090872 | 8892 | 3.5 | 3.5 | runner
-- Group 19 | 20045899 | 8892 | 34.4 | 32.9 | runner
-- Group 19 | 20047814 | 8892 | 36.3 | 34.3 | runner
-- Group 19 | 20090863 | 8892 | 41.8 | 40.3 | runner
-- Group 20 | 20047822 | 8892 | 43.6 | 43.6 | runner
-- Group 20 | 20090709 | 8891 | 37.8 | 37.8 | runner
-- Group 20 | 20090914 | 8892 | 43.0 | 43.0 | runner
-- Group 20 | 20090919 | 8892 | 41.9 | 41.9 | runner
-- Leg 1 seq 159 | 20090917 | 8921 | 10.8 | 0.9 | path 800909170
-- Leg 1 seq 226 | 20047837 | 8891 | 31.4 | 31.4 | runner, other floor
-- Leg 1 seq 226 | 20090720 | 8891 | 30.6 | 30.6 | runner, other floor
-- Leg 1 seq 226 | 20090876 | 8891 | 30.6 | 30.6 | runner, other floor
-- Leg 1 seq 280 | 20090653 | 8895 | 38.8 | 38.8 | stands
-- Leg 1 seq 280 | 20090654 | 8893 | 35.2 | 35.2 | stands
-- Leg 1 seq 280 | 20090655 | 8893 | 36.6 | 36.6 | stands
-- Leg 1 seq 280 | 20090656 | 8893 | 39.3 | 39.3 | stands
-- Leg 1 seq 280 | 20090657 | 8894 | 34.8 | 34.8 | runner
-- Leg 1 seq 305 | 20047899 | 9025 | 7.9 | 0.5 | path 800478990
-- Leg 1 seq 345 | 20090867 | 8921 | 10.2 | 7.2 | path 800908670
-- No assigned row | 20047627 | 9678 | 38.3 | 13.7 | stands, marked as a possible add on the way in
-- The runner report puts group 19 within 28.9 yd of a group 22 unit and group 20 within 18.4 yd of group 19.
-- It also marks group 20 and the pack at leg 1 seq 280 as possible destinations from group 22's homes, at
-- 31.8 and 30.5 yd. The kill count cannot identify adds.
-- Each of the five other orders adds a runner hit between groups 22, 23 and 24.
-- The group 23 point is within shot range of group 22, but a living patrol lane passes 8.1 yd from it.
-- Farther back, the cleared group 24 point is 10.8 yd from a living lane and 45.3 yd from the closest group 22 unit.
-- The preceding walk point, leg 1 seq 118, is 3.2 yd from a living lane. No checked point supports a safer fight.
-- Keep the pull locations and order. Rest where the party finishes group 23, with no extra walk.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000
    + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
    'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 1) = '395:871105760649';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 1) = '245:512156060153';
SELECT @fit AS `fits`;

-- Shift through unused sequence numbers so neither table hits an existing primary key.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 121 AND 394 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 121 AND 394 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 10121 AND 10394 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` BETWEEN 10121 AND 10394 AND @fit = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `flags`, `comment`)
  SELECT 'blackrock_depths', 1, 121, 'rest', 1048576, 'full rest before group 22'
  FROM DUAL WHERE @fit = 1;
COMMIT;
