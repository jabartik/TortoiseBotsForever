-- the_drowned_city: map 2970, 5 legs, 166 steps, 65 pull groups, 234 unit rows
-- The Drowned City (TBF #1265) on ForeverCore 0.1.43 (f065b0df79): core SQL 2026_12_13_32 moved 18 flooded-quarter
-- spawns (guids 48100025..48100079) 36-63 yd down from their guessed outdoor heights (z 0.05..13.24) to the underwater
-- floor (-35.58..-55.00), x and y unchanged; the five leg 1 pulls that kill them (seq 38, 39, 40, 42, 43) were still
-- centred at the old height, so they no longer select the packs. Core SQL 2026_12_12_39 also moved the six Undying
-- Offerings 263899 down and deleted the standing spawn 48100007 of the Primeval Elemental (the instance script summons it at
-- -13486.77 2586.12 -47.19); the plan has no 263886/263899 row (group 27 is bypassed at seq 45) and no row within 15 yd
-- of either Primeval spot.
-- This file sets the z of the five pull points to the pack centroid of the new floors (x and y unchanged) and the z of
-- the 18 unit rows to the new position_z of their spawns; step order, entries, radii, flags and all other rows are unchanged.
-- The stands are offline guesses (design, not live-proved): no navmesh walk or live run has checked them on 0.1.43.
-- Guard: every UPDATE is keyed on the old row values and carries EXISTS (SELECT 1 FROM `creature` WHERE guid = ... AND
-- id = ... AND ABS(position_z - <new z>) < 0.05), so on a core whose creature rows still stand at the old height the
-- file changes nothing (one plan works on both cores), and a second run matches no row (idempotent). One transaction.
START TRANSACTION;
-- unit rows: on the moved spawns of seq 38, 39, 40, 42, 43
UPDATE `ai_dungeon_step_unit` SET `z` = -43.650
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 0 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13603.400)) < 0.05 AND ABS(`y` - 2613.830) < 0.05 AND ABS(`z` - 0.310) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100027 AND `id` = 250187 AND ABS(`position_z` - (-43.650)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -42.800
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 1 AND `entry` = 268462 AND `role` = 'pack'
    AND ABS(`x` - (-13603.100)) < 0.05 AND ABS(`y` - 2613.920) < 0.05 AND ABS(`z` - 0.300) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100028 AND `id` = 268462 AND ABS(`position_z` - (-42.800)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -35.620
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 2 AND `entry` = 258799 AND `role` = 'pack'
    AND ABS(`x` - (-13596.400)) < 0.05 AND ABS(`y` - 2619.480) < 0.05 AND ABS(`z` - 4.150) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100031 AND `id` = 258799 AND ABS(`position_z` - (-35.620)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -38.810
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 3 AND `entry` = 258804 AND `role` = 'pack'
    AND ABS(`x` - (-13595.300)) < 0.05 AND ABS(`y` - 2621.640) < 0.05 AND ABS(`z` - 5.820) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100032 AND `id` = 258804 AND ABS(`position_z` - (-38.810)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -35.580
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 4 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13599.900)) < 0.05 AND ABS(`y` - 2624.670) < 0.05 AND ABS(`z` - 7.170) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100030 AND `id` = 250187 AND ABS(`position_z` - (-35.580)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -39.230
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 5 AND `entry` = 258799 AND `role` = 'pack'
    AND ABS(`x` - (-13606.500)) < 0.05 AND ABS(`y` - 2635.060) < 0.05 AND ABS(`z` - 12.120) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100026 AND `id` = 258799 AND ABS(`position_z` - (-39.230)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -39.010
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `idx` = 6 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13607.800)) < 0.05 AND ABS(`y` - 2638.700) < 0.05 AND ABS(`z` - 13.240) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100025 AND `id` = 250187 AND ABS(`position_z` - (-39.010)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -45.300
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 39 AND `idx` = 0 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13586.100)) < 0.05 AND ABS(`y` - 2647.420) < 0.05 AND ABS(`z` - 8.320) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100035 AND `id` = 250187 AND ABS(`position_z` - (-45.300)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -55.000
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 39 AND `idx` = 1 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13581.200)) < 0.05 AND ABS(`y` - 2650.640) < 0.05 AND ABS(`z` - 7.520) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100038 AND `id` = 250187 AND ABS(`position_z` - (-55.000)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -35.850
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 40 AND `idx` = 0 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13550.700)) < 0.05 AND ABS(`y` - 2623.820) < 0.05 AND ABS(`z` - 0.050) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100053 AND `id` = 250187 AND ABS(`position_z` - (-35.850)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -35.920
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 40 AND `idx` = 1 AND `entry` = 268462 AND `role` = 'pack'
    AND ABS(`x` - (-13547.200)) < 0.05 AND ABS(`y` - 2623.930) < 0.05 AND ABS(`z` - 0.050) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100055 AND `id` = 268462 AND ABS(`position_z` - (-35.920)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -45.970
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 40 AND `idx` = 2 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13542.500)) < 0.05 AND ABS(`y` - 2627.850) < 0.05 AND ABS(`z` - 0.050) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100058 AND `id` = 250187 AND ABS(`position_z` - (-45.970)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -47.470
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `idx` = 0 AND `entry` = 258804 AND `role` = 'pack'
    AND ABS(`x` - (-13518.500)) < 0.05 AND ABS(`y` - 2667.010) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100070 AND `id` = 258804 AND ABS(`position_z` - (-47.470)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -50.550
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `idx` = 1 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13530.300)) < 0.05 AND ABS(`y` - 2667.160) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100063 AND `id` = 250187 AND ABS(`position_z` - (-50.550)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -47.520
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `idx` = 2 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13526.500)) < 0.05 AND ABS(`y` - 2670.470) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100065 AND `id` = 250187 AND ABS(`position_z` - (-47.520)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -43.800
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `idx` = 3 AND `entry` = 258799 AND `role` = 'pack'
    AND ABS(`x` - (-13520.200)) < 0.05 AND ABS(`y` - 2676.290) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100068 AND `id` = 258799 AND ABS(`position_z` - (-43.800)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -46.330
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `idx` = 4 AND `entry` = 250187 AND `role` = 'pack'
    AND ABS(`x` - (-13523.000)) < 0.05 AND ABS(`y` - 2677.680) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100067 AND `id` = 250187 AND ABS(`position_z` - (-46.330)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `z` = -47.430
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 43 AND `idx` = 0 AND `entry` = 268462 AND `role` = 'pack'
    AND ABS(`x` - (-13500.000)) < 0.05 AND ABS(`y` - 2636.270) < 0.05 AND ABS(`z` - 0.390) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
-- pull rows: new z = centroid of the new pack floors, x/y unchanged (design, not live-proved)
UPDATE `ai_dungeon_step` SET `z` = -39.243
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 38 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`radius` - 18.000) < 0.05
    AND ABS(`x` - (-13601.771)) < 0.05 AND ABS(`y` - 2623.900) < 0.05 AND ABS(`z` - 6.159) < 0.05
    AND `flags` = 0 AND `entries` = '250187,258799,268462,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100025 AND `id` = 250187 AND ABS(`position_z` - (-39.010)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100026 AND `id` = 258799 AND ABS(`position_z` - (-39.230)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100027 AND `id` = 250187 AND ABS(`position_z` - (-43.650)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100028 AND `id` = 268462 AND ABS(`position_z` - (-42.800)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100030 AND `id` = 250187 AND ABS(`position_z` - (-35.580)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100031 AND `id` = 258799 AND ABS(`position_z` - (-35.620)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100032 AND `id` = 258804 AND ABS(`position_z` - (-38.810)) < 0.05);
UPDATE `ai_dungeon_step` SET `z` = -50.150
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 39 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`radius` - 10.000) < 0.05
    AND ABS(`x` - (-13583.650)) < 0.05 AND ABS(`y` - 2649.030) < 0.05 AND ABS(`z` - 7.920) < 0.05
    AND `flags` = 0 AND `entries` = '250187'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100035 AND `id` = 250187 AND ABS(`position_z` - (-45.300)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100038 AND `id` = 250187 AND ABS(`position_z` - (-55.000)) < 0.05);
UPDATE `ai_dungeon_step` SET `z` = -39.247
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 40 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`radius` - 10.000) < 0.05
    AND ABS(`x` - (-13546.800)) < 0.05 AND ABS(`y` - 2625.200) < 0.05 AND ABS(`z` - 0.050) < 0.05
    AND `flags` = 0 AND `entries` = '250187,268462'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100053 AND `id` = 250187 AND ABS(`position_z` - (-35.850)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100055 AND `id` = 268462 AND ABS(`position_z` - (-35.920)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100058 AND `id` = 250187 AND ABS(`position_z` - (-45.970)) < 0.05);
UPDATE `ai_dungeon_step` SET `z` = -47.134
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 42 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`radius` - 10.000) < 0.05
    AND ABS(`x` - (-13523.700)) < 0.05 AND ABS(`y` - 2671.722) < 0.05 AND ABS(`z` - 0.180) < 0.05
    AND `flags` = 524288 AND `entries` = '250187,258799,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100063 AND `id` = 250187 AND ABS(`position_z` - (-50.550)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100065 AND `id` = 250187 AND ABS(`position_z` - (-47.520)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100067 AND `id` = 250187 AND ABS(`position_z` - (-46.330)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100068 AND `id` = 258799 AND ABS(`position_z` - (-43.800)) < 0.05)
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100070 AND `id` = 258804 AND ABS(`position_z` - (-47.470)) < 0.05);
UPDATE `ai_dungeon_step` SET `z` = -47.430
  WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 43 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`radius` - 10.000) < 0.05
    AND ABS(`x` - (-13500.000)) < 0.05 AND ABS(`y` - 2636.270) < 0.05 AND ABS(`z` - 0.390) < 0.05
    AND `flags` = 0 AND `entries` = '268462'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
COMMIT;
