-- hall_of_thanes: map 3065, 5 legs, 80 steps, 59 pull groups, 117 unit rows
-- The Iron Door 645392 stands in the hall of leg 0 and opens only with the Ancient Switch in the last room, so a run
-- from the entrance was refused at the first pull behind it. The party now goes down through the open Portcullis
-- 642858, pulls the north room first, climbs the east ramp through the open Portcullis 642026 and pulls the hall from
-- its east end. Pull and boss rows keep every column but seq; the two moves on the west ramp go (the shut Portcullis
-- 642027 stands on it) and four moves come in.
-- Guarded on every column of leg 0 and on the plan counts; a second run changes nothing.

START TRANSACTION;
SET @g_thanes := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'hall_of_thanes' AND `leg` = 0) = '24:53119528874'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'hall_of_thanes' AS `plan`, 0 AS `leg`, 0 AS `seq`, -95.62000274658203e0 AS `x`, -0.1599999964237213e0 AS `y`,
    510.94000244140625e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'hall_of_thanes', 0, 1, -57.31999969482422e0, -1.090000033378601e0, 500.20001220703125e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 2, -45.20000076293945e0, -13.069999694824219e0, 500.20001220703125e0, 10e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 3, -49.04999923706055e0, 14.869999885559082e0, 500.20001220703125e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 4, -12.5600004196167e0, 0.4399999976158142e0, 500.20001220703125e0,
    17.799999237060547e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 5, 27.809999465942383e0, -21.229999542236328e0, 500.20001220703125e0, 13.5e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 6, 51.02000045776367e0, -23.799999237060547e0, 500.20001220703125e0,
    15.800000190734863e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 7, 70.4000015258789e0, -26.25e0, 500.20001220703125e0, 10e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 8, 83.13999938964844e0, -25.219999313354492e0, 500.20001220703125e0,
    13.399999618530273e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 9, 74.18000030517578e0, -10.170000076293945e0, 500.20001220703125e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 10, 79.62000274658203e0, 9.649999618530273e0, 500.19000244140625e0,
    12.899999618530273e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 11, 67.45999908447266e0, 21.850000381469727e0, 500.19000244140625e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 12, 55.61000061035156e0, 28.049999237060547e0, 500.19000244140625e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 13, 27.860000610351562e0, 23.940000534057617e0, 500.1499938964844e0, 16e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 14, 34.4900016784668e0, 6.989999771118164e0, 500e0, 10e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 15, 26.5e0, 33e0, 500.20001220703125e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 16, 22e0, 64e0, 489.5e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 17, 26e0, 70.12000274658203e0, 489.5899963378906e0, 10e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 18, 47.66999816894531e0, 74.19999694824219e0, 489.5899963378906e0, 19.5e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 19, 84.62000274658203e0, 72.55999755859375e0, 489.5899963378906e0, 14e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 20, -12.350000381469727e0, 67.3499984741211e0, 489.4800109863281e0,
    13.699999809265137e0, NULL, NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 21, 61.08399963378906e0, 8.154000282287598e0, 501.593994140625e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 22, 26.4950008392334e0, -58.70600128173828e0, 488.97100830078125e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'hall_of_thanes', 0, 23, 81.74500274658203e0, -58.722999572753906e0, 488.97100830078125e0, 0e0, NULL,
    NULL, NULL
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01
  AND ABS(a.`radius` - e.`radius`) <= 0.01
  AND (ABS(a.`stand_leash_yd` - e.`stand_leash_yd`) <= 0.01
    OR (a.`stand_leash_yd` IS NULL AND e.`stand_leash_yd` IS NULL))
  AND (ABS(a.`step_off_yd` - e.`step_off_yd`) <= 0.01
    OR (a.`step_off_yd` IS NULL AND e.`step_off_yd` IS NULL))
  AND (ABS(a.`patrol_clear_yd` - e.`patrol_clear_yd`) <= 0.01
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 24;
SET @g_thanes := @g_thanes = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'hall_of_thanes' AND `leg` = 0) = '30:57801240181'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'hall_of_thanes' AS `plan`, 0 AS `leg`, 1 AS `seq`, 0 AS `idx`, -57.321998596191406e0 AS `x`,
    -1.090000033378601e0 AS `y`, 500.1969909667969e0 AS `z`
  UNION ALL SELECT 'hall_of_thanes', 0, 2, 0, -45.20000076293945e0, -13.071000099182129e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 3, 0, -49.04800033569336e0, 14.864999771118164e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 4, 0, -14.932999610900879e0, 7.519000053405762e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 4, 1, -15.107999801635742e0, -6.885000228881836e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 4, 2, -7.630000114440918e0, 0.6779999732971191e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 5, 0, 28.78700065612793e0, -17.90399932861328e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 5, 1, 26.82900047302246e0, -24.558000564575195e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 6, 0, 47.35900115966797e0, -19.363000869750977e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 6, 1, 54.676998138427734e0, -28.23900032043457e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 7, 0, 70.39600372314453e0, -26.2450008392334e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 8, 0, 82.33399963378906e0, -21.97599983215332e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 8, 1, 83.95099639892578e0, -28.45599937438965e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 9, 0, 74.1760025024414e0, -10.166000366210938e0, 500.1969909667969e0
  UNION ALL SELECT 'hall_of_thanes', 0, 10, 0, 77.74600219726562e0, 7.545000076293945e0, 500.18798828125e0
  UNION ALL SELECT 'hall_of_thanes', 0, 10, 1, 81.48500061035156e0, 11.756999969482422e0, 500.18798828125e0
  UNION ALL SELECT 'hall_of_thanes', 0, 11, 0, 67.45500183105469e0, 21.85099983215332e0, 500.18798828125e0
  UNION ALL SELECT 'hall_of_thanes', 0, 12, 0, 55.61199951171875e0, 28.04800033569336e0, 500.18798828125e0
  UNION ALL SELECT 'hall_of_thanes', 0, 13, 0, 33.63399887084961e0, 22.48900032043457e0, 500.135009765625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 13, 1, 22.079999923706055e0, 25.398000717163086e0, 500.1659851074219e0
  UNION ALL SELECT 'hall_of_thanes', 0, 14, 0, 34.48699951171875e0, 6.98799991607666e0, 500e0
  UNION ALL SELECT 'hall_of_thanes', 0, 17, 0, 26.003999710083008e0, 70.11499786376953e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 18, 0, 38.22700119018555e0, 73.93800354003906e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 18, 1, 47.74700164794922e0, 74.80699920654297e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 18, 2, 57.03300094604492e0, 73.86299896240234e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 19, 0, 81.68900299072266e0, 69.88899993896484e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 19, 1, 87.55699920654297e0, 75.22899627685547e0, 489.593994140625e0
  UNION ALL SELECT 'hall_of_thanes', 0, 20, 0, -10.418000221252441e0, 70.48699951171875e0, 489.4809875488281e0
  UNION ALL SELECT 'hall_of_thanes', 0, 20, 1, -14.289999961853027e0, 64.21199798583984e0, 489.4779968261719e0
  UNION ALL SELECT 'hall_of_thanes', 0, 21, 0, 61.08399963378906e0, 8.154000282287598e0, 501.593994140625e0
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 30;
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
