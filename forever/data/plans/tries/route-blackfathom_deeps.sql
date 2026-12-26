-- Blackfathom Deeps trial, map 48. Back up this plan's step and unit rows.
-- Apply and check that fits is 1. Use .tb plan reload and check for zero refused units.
-- In a fresh instance with a level-26 party, run .tb run prekill <leader> blackfathom_deeps before 153.
-- Gather at step 152 at (-471.733, 8.8, -47.778).
-- Run .tb run start <leader> blackfathom_deeps from step 153 until step 160.
-- The start counts from 0. The stop counts from 1 and stops before that row.
-- At 153 record whether either of the next two murloc groups joins the near pair.
-- At 155 and 157 watch whether the targets come to the two stands.
-- The target at 155 starts 26.8 yd from its stand. The two at 157 start 18.1 and 24.8 yd from theirs.
-- Watch where the runners flee and confirm the boss group stays alive for step 271.
-- Record extra pulls, pauses, deaths or help. A passing short run leaves the boss group alive
-- and finishes with zero deaths, pauses or help. Then try all 394 steps in a fresh instance.
-- Restore the original rows with the undo file and reload after testing.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS
  SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`,
  `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS
  SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
  'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`,
  QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2) = '163:339512996300';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2) = '58:122904428884';
SELECT 'blackfathom_deeps murloc approach' AS `row`, @fit AS `fits`;

-- Use spare sequence numbers so the reordered rows do not share a key.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (44,45,46,48,49) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 46
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1044 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 44
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1045 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 48
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1046 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 49
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1048 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 45
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1049 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (44,45,46) AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 46
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1044 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 44
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1045 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 48
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1046 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 8192
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (46,48) AND @fit = 1;
-- The first stand is one tenth of the way from the old seq 50 to seq 51.
UPDATE `ai_dungeon_step` SET `x` = -459.2264, `y` = 7.2, `z` = -47.5647
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 45 AND @fit = 1;
COMMIT;
