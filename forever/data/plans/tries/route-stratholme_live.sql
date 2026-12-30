-- Courtyard trial for stratholme_live. Back up the plan's step and unit rows first.
-- A fit of 1 applies the trial. A fit of 0 leaves the rows as found. Reload with .tb plan reload.
-- Use a fresh instance with a full level-60 party. Clear through step 237 and gather at its point on the ramp.
-- Use .tb run start <leader> stratholme_live from step 238 until step 248.
-- From counts from 0. Until counts from 1 and stops before that row. The trial plays steps 238 through 246.
-- If earlier rows moved, start at leg 2 sequence 21 and stop before sequence 30. Check the step numbers after reload.
-- Watch the ramp pull and the first courtyard pull for enemies joining before the first trial rest.
-- Record the health and mana at each pull and which additional enemies join.
-- Pass with zero deaths, zero pauses and no outside help or rest ending below its targets.
-- Apply the undo and reload after the trial.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
  1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`,
  `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 2) = '43:90503188428';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 2) = '20:51148442660';
SELECT 'stratholme_live courtyard' AS `segment`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `rest_hp_pct` = 95, `rest_mana_pct` = 95
  WHERE `plan` = 'stratholme_live' AND `leg` = 2 AND `seq` IN (26, 27, 28) AND @fit = 1;
COMMIT;
