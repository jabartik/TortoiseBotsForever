-- hall_of_thanes: map 3065, 5 legs, 80 steps, 59 pull groups, 117 unit rows
-- The Iron Door 645392 stands in the hall of leg 0 and opens only with the Ancient Switch in the last room, so a run
-- from the entrance was refused at the first pull behind it. The party now goes down through the open Portcullis
-- 642858, pulls the north room first, climbs the east ramp through the open Portcullis 642026 and pulls the hall from
-- its east end. Pull and boss rows keep every column but seq; the two moves on the west ramp go (the shut Portcullis
-- 642027 stands on it) and four moves come in.
-- Guarded on every column of leg 0 and on the plan counts; a second run changes nothing.

START TRANSACTION;
SET @g_thanes := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
  `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 +
  0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'hall_of_thanes' AND `leg` = 0) =
  '24:50542229344';
SET @g_thanes := @g_thanes = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'hall_of_thanes' AND `leg` = 0) = '30:65746950691';
SET @g_thanes := @g_thanes = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'hall_of_thanes') = 78
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'hall_of_thanes') = 117;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_09_tortoisebots_plan_hall_of_thanes_north_way.sql', 3065, @g_thanes = 0
  FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_thanes = 0);
SELECT @g_thanes AS guard_expect_1;

UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` BETWEEN 5 AND 23;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` BETWEEN 5 AND 23;

DELETE FROM `ai_dungeon_step` WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` IN (115, 116);

UPDATE `ai_dungeon_step` SET `seq` = 7 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 120;
UPDATE `ai_dungeon_step` SET `seq` = 8 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 117;
UPDATE `ai_dungeon_step` SET `seq` = 9 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 118;
UPDATE `ai_dungeon_step` SET `seq` = 10 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 119;
UPDATE `ai_dungeon_step` SET `seq` = 13 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 111;
UPDATE `ai_dungeon_step` SET `seq` = 14 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 110;
UPDATE `ai_dungeon_step` SET `seq` = 15 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 109;
UPDATE `ai_dungeon_step` SET `seq` = 16 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 108;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 107;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 106;
UPDATE `ai_dungeon_step` SET `seq` = 19 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 105;
UPDATE `ai_dungeon_step` SET `seq` = 20 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 114;
UPDATE `ai_dungeon_step` SET `seq` = 21 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 113;
UPDATE `ai_dungeon_step` SET `seq` = 22 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 112;
UPDATE `ai_dungeon_step` SET `seq` = 23 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 121;
UPDATE `ai_dungeon_step` SET `seq` = 24 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 122;
UPDATE `ai_dungeon_step` SET `seq` = 25 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 123;

UPDATE `ai_dungeon_step_unit` SET `seq` = 7 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 120;
UPDATE `ai_dungeon_step_unit` SET `seq` = 8 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 117;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 118;
UPDATE `ai_dungeon_step_unit` SET `seq` = 10 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 119;
UPDATE `ai_dungeon_step_unit` SET `seq` = 13 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 111;
UPDATE `ai_dungeon_step_unit` SET `seq` = 14 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 110;
UPDATE `ai_dungeon_step_unit` SET `seq` = 15 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 109;
UPDATE `ai_dungeon_step_unit` SET `seq` = 16 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 108;
UPDATE `ai_dungeon_step_unit` SET `seq` = 17 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 107;
UPDATE `ai_dungeon_step_unit` SET `seq` = 18 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 106;
UPDATE `ai_dungeon_step_unit` SET `seq` = 19 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 105;
UPDATE `ai_dungeon_step_unit` SET `seq` = 20 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 114;
UPDATE `ai_dungeon_step_unit` SET `seq` = 21 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 113;
UPDATE `ai_dungeon_step_unit` SET `seq` = 22 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 112;
UPDATE `ai_dungeon_step_unit` SET `seq` = 23 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 121;
UPDATE `ai_dungeon_step_unit` SET `seq` = 24 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 122;
UPDATE `ai_dungeon_step_unit` SET `seq` = 25 WHERE @g_thanes = 1 AND `plan` = 'hall_of_thanes' AND `leg` = 0 AND `seq` = 123;

INSERT INTO `ai_dungeon_step`
(`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`)
SELECT 'hall_of_thanes', 0, 5, 'move', 0, -14.1, 15.2, 500.2, 0, 0, 0, 0, 0, '',
  'before the open Portcullis 642858: the way round to Faldrim'
FROM DUAL WHERE @g_thanes = 1;

INSERT INTO `ai_dungeon_step`
(`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`)
SELECT 'hall_of_thanes', 0, 6, 'move', 0, -12, 52, 489.5, 0, 0, 0, 0, 0, '',
  'foot of the stairs: the party gathers on the north-room floor'
FROM DUAL WHERE @g_thanes = 1;

INSERT INTO `ai_dungeon_step`
(`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`)
SELECT 'hall_of_thanes', 0, 11, 'move', 0, 81.8, 64, 489.5, 0, 0, 0, 0, 0, '',
  'before the open Portcullis 642026, foot of the east ramp'
FROM DUAL WHERE @g_thanes = 1;

INSERT INTO `ai_dungeon_step`
(`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`item`,`param`,`flags`,`timeout_s`,`entries`,`comment`)
SELECT 'hall_of_thanes', 0, 12, 'move', 0, 82, 33, 500.2, 0, 0, 0, 0, 0, '',
  'head of the east ramp, off the pit (x 32-78): the party gathers before the hall pulls'
FROM DUAL WHERE @g_thanes = 1;

COMMIT;
