-- Lower Blackrock Spire pit B trial, map 229. Back up the two route tables before applying.
-- Apply only if fits is 1, then run .tb plan reload and check that it swapped the plan and refused zero units.
-- Use a fresh instance. Clear earlier packs with .tb run prekill <leader> lower_blackrock_spire before 112.
-- Gather at step 113's recorded stand (29.5, -524.1, -18.4).
-- Run .tb run start <leader> lower_blackrock_spire from step 112 until step 123.
-- The start is counted from 0. The stop is counted from 1 and stops before step 123.
-- Watch step 114 kill spawn 20043762 before step 117, then check that the C and D packs still clear.
-- Record any extra pull, pause, death or help from the run. Restore with the undo file and reload.
--
-- Step    | Finding                     | Real or not    | Why                            | Cure
-- 114     | Likely spawn 20043762       | Real target    | Only listed home within 2 yd  | Plain pull
-- 114     | Shot from B                 | Unconfirmed    | 20.85 yd is in range           | Allow approach
-- 114     | Shot lands, Grunt evades    | Possible       | No path back could reset it    | Fight closer
-- 117     | Passes a surviving Grunt   | Real if alive  | Line passes 6.23 yd from home  | Kill at 114
-- 118-121 | Survivor still close       | Real if alive  | C stand and next walk/rest     | Kill at 114
-- 122-125 | Fight and rest move away   | Real if alive  | D owns another Grunt            | Kill at 114
--
-- The two other 9259 homes are 14.2 and 30.1 yd from B's target. Steps 118 and 122 list them separately.
-- All three are stationary in spawns-map229.tsv. There is no map 229 formation file in the scout data.
-- The two nearby paths in paths-map229.tsv belong to 9260, so neither provides a route for a substitute Grunt.
-- Either patrol can be within 7 yd of the B target when a pull starts. Record whether it joins the approach.
-- Steps 103-109 descend to A. Step 110 shoots from (43.8, -527.4, -15.1), about 15 yd from stand B.
-- Steps 118 and 122 shoot at separate packs from C and D, about 28 and 28 yd from stand B.
-- None tests B's shot. The clearance pins record separation from other packs and patrol lanes, not sight.
-- The 20.85 yd shot is inside the offline tool's 28.5 yd default. The original shooter range and sight are unknown.
-- These are straight-line estimates. Step 118 starts 10.4 yd from B's Grunt and targets the next pack.
-- Steps 119-120 end at 8.8 yd and the move to step 121 passes within 6.1 yd.
-- Step 122 starts 7.5 yd away. Step 123 heads out to 19.7 yd, where steps 124-125 stay.
-- Step 305 (leg 2 seq 45) already has a plain pull for the same home, well after the nearby passes.
-- Three dispatched pulls with no drop in open targets can skip step 114 (DungeonRunPolicy.h:44645).
-- Three fights on one surviving target can also mark that unit unreachable (DungeonRunPolicy.h:29315).
-- The separate pull-skipped event records a passed, living hostile on clear, excluding respawns and later-owned units.
-- A deferred far patroller can also emit that event (DungeonRunPolicy.h:43047). Step 305 owns this same home later.
-- Friendly, unattackable and already evading units cannot be picked. A shot held before dispatch spends no attempt.
-- A wall blocking every shot fits a sight wait or fallback. A shot followed by failed return pathing or evade fits
-- repeated attempts in plain sight. The original pull log is needed to tell which happened.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
    QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
    `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
    IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire') = '535:1129230390650';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
    QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
    QUOTE(`role`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit` WHERE `plan` = 'lower_blackrock_spire') = '348:774358779876';
SELECT 'lower_blackrock_spire 1/7' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `flags` = 0, `param` = 0, `step_off_yd` = NULL
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 7 AND @fit = 1;
COMMIT;
