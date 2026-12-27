-- alcaz_prison: map 2994, 4 legs, 91 steps, 36 pull groups, 81 unit rows
-- Alcaz Prison: the leader opens the cell doors and gates on the way (TBF #1319). Was 80 steps, 34 pull groups.
-- A walk or a charge that a shut door refuses does not take the leader up to the door, so each door gets a walk row in
-- front of it. Pull groups 4 and 5 are split: one unit of each stands in a shut cell and gets its own pull row. Leg 1
-- starts at Prison Gate 649552 and walks back through it. The other rows move up. Units stay 81.
-- Door rows (ai_dungeon_leg_need, mode 2): item 0 and pick 0 is a door with no lock, opened by hand. Maximum Security
-- Door 649547 needs item 263992 or Lockpicking 250 (lock 4295).
--
-- NOT PLAYED. Proof to repeat: leg 0 and leg 2 three times each, then one full run.
--
-- All or nothing: one content guard over every step, unit and leg need row of the plan (forever/tools/route_guard.py). A
-- second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @g_alcaz := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'alcaz_prison') = '80:153419286564'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'alcaz_prison' AS `plan`, 0 AS `leg`, 0 AS `seq`, -8796.7998046875e0 AS `x`, 2838.10009765625e0 AS `y`,
    29.899999618530273e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'alcaz_prison', 0, 1, -8796.2001953125e0, 2851.280029296875e0, 24.1299991607666e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 2, -8793.099609375e0, 2881.89990234375e0, 18.700000762939453e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 3, -8796.490234375e0, 2869.10009765625e0, 19.1299991607666e0, 16e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 4, -8796.5e0, 2869.10009765625e0, 19.200000762939453e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 5, -8797.740234375e0, 2903.719970703125e0, 18.690000534057617e0,
    12.300000190734863e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 6, -8796e0, 2943e0, 18.700000762939453e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 7, -8797e0, 2965.60009765625e0, 18.700000762939453e0, 20e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 8, -8796e0, 2943e0, 18.700000762939453e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 9, -8802.900390625e0, 2970e0, 17.399999618530273e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 10, -8826e0, 2964.60009765625e0, 18.690000534057617e0, 8.5e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 11, -8840e0, 2969.89990234375e0, 18.690000534057617e0, 5e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 12, -8803.5e0, 2974.10009765625e0, 17.600000381469727e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 13, -8797.8896484375e0, 2999.419921875e0, 18.690000534057617e0,
    18.299999237060547e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 14, -8789.2998046875e0, 2972.300048828125e0, 17.600000381469727e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 15, -8766.599609375e0, 2965.25e0, 18.690000534057617e0, 20.200000762939453e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 16, -8791.2001953125e0, 2955.699951171875e0, 17.600000381469727e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 17, -8794.169921875e0, 2921.080078125e0, 18.690000534057617e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 18, -8789.2099609375e0, 2890.22998046875e0, 18.690000534057617e0,
    10.199999809265137e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 19, -8774.630859375e0, 2888.787109375e0, 15.354999542236328e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 20, -8766.3203125e0, 2885.340087890625e0, 14.529999732971191e0, 17e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 21, -8760.01953125e0, 2888.251953125e0, 14.904999732971191e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 22, -8736.01953125e0, 2888.25e0, 14.539999961853027e0, 18.200000762939453e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 23, -8763.0703125e0, 2868.889892578125e0, 14.270000457763672e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 24, -8759.4296875e0, 2843.080078125e0, 13.279999732971191e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 25, -8773.4404296875e0, 2856e0, 13.279999732971191e0, 10e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 0, 26, -8754.208984375e0, 2849.462890625e0, 13.564000129699707e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 0, 27, -8772.9599609375e0, 2854.22998046875e0, 13.190999984741211e0, 20e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 0, -8764e0, 2869.89990234375e0, 14.699999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 1, -8822.419921875e0, 2890.300048828125e0, 14.529999732971191e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 1, 2, -8829.599609375e0, 2874.10009765625e0, 13.600000381469727e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 1, 3, -8831.8798828125e0, 2868.56005859375e0, 13.609999656677246e0,
    13.600000381469727e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 4, -8831.419921875e0, 2909.989990234375e0, 13.609999656677246e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 1, 5, -8835.91015625e0, 2890.7900390625e0, 14.600000381469727e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 1, 6, -8853.9599609375e0, 2906.949951171875e0, 13.600000381469727e0,
    14.300000190734863e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 7, -8848.91015625e0, 2869.830078125e0, 13.609999656677246e0, 16.600000381469727e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 8, -8861.7001953125e0, 2887.260009765625e0, 14.720000267028809e0,
    17.299999237060547e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 9, -8870.7001953125e0, 2889.10009765625e0, 14.699999809265137e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 1, 10, -8882.98046875e0, 2859.35009765625e0, 14.640000343322754e0, 13.5e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 11, -8885.8095703125e0, 2897.25e0, 13.670999526977539e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 1, 12, -8885.8095703125e0, 2921.25e0, 14.597000122070312e0, 45e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 0, -8885.099609375e0, 2903.5e0, 14.699999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 1, -8870.7001953125e0, 2889.10009765625e0, 14.699999809265137e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 2, -8818e0, 2889.10009765625e0, 14.699999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 3, -8768e0, 2892e0, 15.5e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 4, -8767.5e0, 2903.699951171875e0, 13.399999618530273e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 5, -8767.5e0, 2914.89990234375e0, 9.399999618530273e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 6, -8768e0, 2922.699951171875e0, 6.199999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 7, -8768e0, 2928.300048828125e0, 7.5e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 8, -8749.650390625e0, 2935.840087890625e0, 6.190000057220459e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 9, -8733.990234375e0, 2933.6201171875e0, 6.190000057220459e0,
    17.399999618530273e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 10, -8760.509765625e0, 2932.14208984375e0, 6.468999862670898e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 11, -8766.25e0, 2946e0, 6.190000057220459e0, 10e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 12, -8805.1904296875e0, 2945.419921875e0, 7.110000133514404e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 13, -8843.7626953125e0, 2947.3740234375e0, 6.464000225067139e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 14, -8838.2197265625e0, 2937.669921875e0, 6.190000057220459e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 15, -8842.0595703125e0, 2954.3701171875e0, 6.190000057220459e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 16, -8846.48046875e0, 2994.159912109375e0, 6.190000057220459e0, 10e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 17, -8842.3994140625e0, 2991.73291015625e0, 6.1529998779296875e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 18, -8841.06640625e0, 2973.3330078125e0, 6.1529998779296875e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 19, -8840.7998046875e0, 2970.133056640625e0, 6.686999797821045e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 20, -8823.4658203125e0, 2965.3330078125e0, 7.21999979019165e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 21, -8817.8662109375e0, 2960.26708984375e0, 5.88700008392334e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 22, -8808.7998046875e0, 2950.39990234375e0, 7.21999979019165e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 23, -8808.7998046875e0, 2947.73291015625e0, 7.21999979019165e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 24, -8810.7001953125e0, 2944e0, 7.199999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 25, -8807.9697265625e0, 2902.280029296875e0, 7.150000095367432e0, 16e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 26, -8808.0400390625e0, 2902.159912109375e0, 7.4039998054504395e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 27, -8808.0400390625e0, 2881.159912109375e0, 7.110000133514404e0, 13.5e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 28, -8808.37890625e0, 2931.158935546875e0, 7.366000175476074e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 29, -8808.4599609375e0, 2943.090087890625e0, 7.363999843597412e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 2, 30, -8808.4599609375e0, 2979.090087890625e0, 5.860000133514404e0, 10e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 2, 31, -8808.4697265625e0, 2971.14990234375e0, 5.860000133514404e0, 25e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 3, 0, -8808.4697265625e0, 2971.14990234375e0, 5.860000133514404e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 3, 1, -8823.5e0, 2967.199951171875e0, 7.199999809265137e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 3, 2, -8854.3095703125e0, 2966.8701171875e0, 7.110000133514404e0,
    13.100000381469727e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 3, 3, -8863.73828125e0, 2966.156005859375e0, 6.245999813079834e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 3, 4, -8881.740234375e0, 2966.159912109375e0, 5.849999904632568e0,
    15.600000381469727e0, NULL, NULL, NULL
  UNION ALL SELECT 'alcaz_prison', 3, 5, -8880.150390625e0, 2971.52001953125e0, 5.88700008392334e0, 0e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'alcaz_prison', 3, 6, -8901.150390625e0, 2971.52001953125e0, 5.800000190734863e0, 30e0, NULL, NULL,
    NULL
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
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 80;
SET @g_alcaz := @g_alcaz = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'alcaz_prison') = '81:158872974753'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'alcaz_prison' AS `plan`, 0 AS `leg`, 1 AS `seq`, 0 AS `idx`, -8796.2001953125e0 AS `x`,
    2851.280029296875e0 AS `y`, 24.125e0 AS `z`
  UNION ALL SELECT 'alcaz_prison', 0, 3, 0, -8798.16015625e0, 2863.4599609375e0, 19.55699920654297e0
  UNION ALL SELECT 'alcaz_prison', 0, 3, 1, -8794.8203125e0, 2874.75e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 5, 0, -8798.75e0, 2905.760009765625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 5, 1, -8796.73046875e0, 2901.679931640625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 7, 0, -8797e0, 2965.60009765625e0, 18.700000762939453e0
  UNION ALL SELECT 'alcaz_prison', 0, 10, 1, -8830.0595703125e0, 2970.800048828125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 10, 2, -8826.73046875e0, 2961.52001953125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 10, 3, -8825.16015625e0, 2964.179931640625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 10, 4, -8821.8203125e0, 2961.85009765625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 11, 0, -8839.9501953125e0, 2969.8798828125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 13, 0, -8794.91015625e0, 2999.969970703125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 13, 1, -8800.150390625e0, 2995.969970703125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 13, 2, -8801.5595703125e0, 2994.60009765625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 13, 3, -8794.9501953125e0, 3007.1298828125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 15, 0, -8756.7998046875e0, 2967.77001953125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 15, 1, -8765.6796875e0, 2962.570068359375e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 15, 2, -8769.3095703125e0, 2961.39990234375e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 15, 3, -8765.7099609375e0, 2970.25e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 15, 4, -8775.51953125e0, 2964.239990234375e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 17, 0, -8794.169921875e0, 2921.080078125e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 18, 0, -8789.080078125e0, 2890.340087890625e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 18, 1, -8789.349609375e0, 2890.1201171875e0, 18.694000244140625e0
  UNION ALL SELECT 'alcaz_prison', 0, 20, 0, -8773.2099609375e0, 2886.409912109375e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 20, 1, -8764.2001953125e0, 2886.159912109375e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 20, 2, -8761.5400390625e0, 2883.4599609375e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 22, 0, -8744.1201171875e0, 2888.2099609375e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 22, 1, -8734.2802734375e0, 2885.52001953125e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 22, 2, -8732.330078125e0, 2888.22998046875e0, 14.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 0, 22, 3, -8733.349609375e0, 2891.050048828125e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 23, 0, -8763.0703125e0, 2868.889892578125e0, 14.265999794006348e0
  UNION ALL SELECT 'alcaz_prison', 0, 24, 0, -8759.4296875e0, 2843.080078125e0, 13.277000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 25, 0, -8773.4404296875e0, 2856e0, 13.277000427246094e0
  UNION ALL SELECT 'alcaz_prison', 0, 27, 0, -8772.9599609375e0, 2854.22998046875e0, 13.190999984741211e0
  UNION ALL SELECT 'alcaz_prison', 1, 1, 0, -8822.419921875e0, 2890.300048828125e0, 14.527000427246094e0
  UNION ALL SELECT 'alcaz_prison', 1, 3, 0, -8830.26953125e0, 2865.429931640625e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 3, 1, -8833.5e0, 2871.699951171875e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 4, 0, -8831.419921875e0, 2909.989990234375e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 5, 0, -8835.91015625e0, 2890.7900390625e0, 14.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 1, 6, 0, -8851.25e0, 2908.2099609375e0, 13.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 1, 6, 1, -8854.009765625e0, 2908.989990234375e0, 13.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 1, 6, 2, -8856.6201171875e0, 2903.659912109375e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 7, 0, -8847.7900390625e0, 2874.64990234375e0, 13.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 1, 7, 1, -8846.9404296875e0, 2870.68994140625e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 7, 2, -8848.5302734375e0, 2869.659912109375e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 7, 3, -8852.3798828125e0, 2864.330078125e0, 13.609999656677246e0
  UNION ALL SELECT 'alcaz_prison', 1, 8, 0, -8854.4697265625e0, 2888.139892578125e0, 14.699999809265137e0
  UNION ALL SELECT 'alcaz_prison', 1, 8, 1, -8863.6201171875e0, 2888.860107421875e0, 14.626999855041504e0
  UNION ALL SELECT 'alcaz_prison', 1, 8, 2, -8860.41015625e0, 2886.679931640625e0, 14.651000022888184e0
  UNION ALL SELECT 'alcaz_prison', 1, 8, 3, -8868.2998046875e0, 2885.360107421875e0, 14.91100025177002e0
  UNION ALL SELECT 'alcaz_prison', 1, 10, 0, -8880.66015625e0, 2861.89990234375e0, 14.677000045776367e0
  UNION ALL SELECT 'alcaz_prison', 1, 10, 1, -8885.3095703125e0, 2856.81005859375e0, 14.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 1, 12, 0, -8885.8095703125e0, 2921.25e0, 14.597000122070312e0
  UNION ALL SELECT 'alcaz_prison', 2, 8, 0, -8749.650390625e0, 2935.840087890625e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 9, 0, -8737.4404296875e0, 2938.7099609375e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 9, 1, -8735.3095703125e0, 2936.300048828125e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 9, 2, -8736.419921875e0, 2927.31005859375e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 9, 3, -8726.7900390625e0, 2932.159912109375e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 11, 0, -8766.25e0, 2946e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 12, 0, -8805.1904296875e0, 2945.419921875e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 14, 0, -8838.2197265625e0, 2937.669921875e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 15, 0, -8842.0595703125e0, 2954.3701171875e0, 6.190999984741211e0
  UNION ALL SELECT 'alcaz_prison', 2, 16, 0, -8846.48046875e0, 2994.159912109375e0, 6.193999767303467e0
  UNION ALL SELECT 'alcaz_prison', 2, 25, 0, -8805.16015625e0, 2897.070068359375e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 25, 1, -8808.01953125e0, 2902.159912109375e0, 7.190999984741211e0
  UNION ALL SELECT 'alcaz_prison', 2, 25, 2, -8807.98046875e0, 2903.159912109375e0, 7.173999786376953e0
  UNION ALL SELECT 'alcaz_prison', 2, 25, 3, -8810.7099609375e0, 2906.739990234375e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 27, 0, -8804.6298828125e0, 2881.909912109375e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 27, 1, -8811.4501953125e0, 2880.409912109375e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 30, 0, -8808.4599609375e0, 2979.090087890625e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 31, 0, -8808.4697265625e0, 2971.14990234375e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 2, 31, 1, -8812.33984375e0, 2970.820068359375e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 2, 0, -8854.900390625e0, 2963.860107421875e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 2, 1, -8853.01953125e0, 2969.080078125e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 2, 2, -8855e0, 2967.659912109375e0, 7.110000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 4, 0, -8880.01953125e0, 2963.590087890625e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 4, 1, -8881.3603515625e0, 2965.81005859375e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 4, 2, -8882.2099609375e0, 2971.719970703125e0, 5.800000190734863e0
  UNION ALL SELECT 'alcaz_prison', 3, 4, 3, -8882.6904296875e0, 2968.75e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 4, 4, -8882.41015625e0, 2960.909912109375e0, 5.860000133514404e0
  UNION ALL SELECT 'alcaz_prison', 3, 6, 0, -8901.150390625e0, 2971.52001953125e0, 5.800000190734863e0
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 81;
SET @g_alcaz := @g_alcaz = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_leg_need` WHERE `plan` = 'alcaz_prison') = '0:0';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_26_10_tortoisebots_plan_alcaz_prison_doors.sql', 2994, @g_alcaz = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_alcaz = 0);
SELECT @g_alcaz AS guard_expect_1;

-- the rows move out of the way first (the key is plan, leg, seq)
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 11 AND 27;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 1 AND 12;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 12 AND 31;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 11 AND 27;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 1 AND 12;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 12 AND 31;

-- then to their new numbers
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 111 AND 113;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 114 AND 115;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 95 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 116 AND 121;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 94 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 122 AND 122;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 93 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 123 AND 127;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 101 AND 112;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 98 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 112 AND 115;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 116 AND 131;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 111 AND 113;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 114 AND 115;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 95 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 116 AND 121;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 94 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 122 AND 122;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 93 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 123 AND 127;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 101 AND 112;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 98 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 112 AND 115;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 116 AND 131;

-- changed rows
UPDATE `ai_dungeon_step` SET `x` = -8798.9, `y` = 2996.8, `radius` = 8, `entries` = '255995,255377' WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 14;
UPDATE `ai_dungeon_step` SET `x` = -8769.1, `y` = 2964.6, `radius` = 8 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18;
UPDATE `ai_dungeon_step` SET `radius` = 10 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 25;
UPDATE `ai_dungeon_step` SET `x` = -8763.4, `y` = 2866.5, `z` = 14.5 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` = 0;
UPDATE `ai_dungeon_step_unit` SET `seq` = 16, `idx` = 0 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 14 AND `idx` = 3;
UPDATE `ai_dungeon_step_unit` SET `seq` = 20 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 2;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 3;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 4;

-- new rows
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 11, 'move', 0, -8828.6, 2966.2, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650882' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 15, 'move', 0, -8796.7, 2998.1, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650881' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 16, 'pull', 0, -8794.95, 3007.13, 18.69, 5, 0, 0, 0, 0, '255309', 'pull group 4: the one in the cell' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 19, 'move', 0, -8764.9, 2966.1, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650880' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 20, 'pull', 0, -8756.8, 2967.77, 18.69, 5, 0, 0, 0, 0, '255995', 'pull group 5: the one in the cell' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 27, 'move', 0, -8751.2, 2888.1, 14.5, 0, 0, 0, 0, 0, '', 'before Prison Gate 649551' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 29, 'move', 0, -8763.4, 2875.8, 14.5, 0, 0, 0, 0, 0, '', 'before Prison Gate 649552' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 1, 1, 'move', 0, -8763.4, 2875.8, 14.5, 0, 0, 0, 0, 0, '', 'back through Prison Gate 649552' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 12, 'move', 0, -8780, 2932.4, 6.2, 0, 0, 0, 0, 0, '', 'before Maximum Security Door 649547' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 13, 'move', 0, -8802, 2932.4, 6.2, 0, 0, 0, 0, 0, '', 'through Maximum Security Door 649547' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 18, 'move', 0, -8841.7, 2986.7, 6.2, 0, 0, 0, 0, 0, '', 'before Cell Door 652329' FROM DUAL WHERE @g_alcaz = 1;

-- the doors, one row a leg; leg 2 has the door with a lock as well
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 0, 0, 2, 0, 650882, '', ' | doors: 650881, 650880, 649551, 649552', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 1, 0, 2, 0, 649552, '', '', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 2, 0, 2, 0, 652329, '', '', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 2, 263992, 2, 250, 649547, 'Maximum Security Door key', '', 'lock 4295' FROM DUAL WHERE @g_alcaz = 1;
COMMIT;
