-- Restore the original Blackfathom Deeps approach rows after the trial.
-- Check that fits is 1, then reload the plan and check for zero refused units.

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
  FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2) = '163:341986651768';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2) = '58:123323143991';
SELECT 'blackfathom_deeps murloc approach' AS `row`, @fit AS `fits`;

-- Use spare sequence numbers so the reordered rows do not share a key.
UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (46,48) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `x` = -453.867, `y` = 8.267, `z` = -47.778
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 45 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (44,45,46,48,49) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 45
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1044 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 49
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1045 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 44
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1046 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 46
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1048 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 48
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1049 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` IN (44,46,48) AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 45
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1044 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 44
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1046 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 46
  WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 1048 AND @fit = 1;
COMMIT;
