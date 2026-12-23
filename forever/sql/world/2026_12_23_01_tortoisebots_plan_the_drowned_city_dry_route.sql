-- the_drowned_city: map 2970, 5 legs, 159 steps, 60 pull groups, 216 unit rows
--
-- The Drowned City (TBF #1265): the flooded quarter is left out. On ForeverCore 0.1.43 its 18 creatures stand 36-63 yd
-- lower, deep under water; a live run played steps 0-58, set two of these pulls aside
-- as not reachable, dived for a third and looped on a fourth.
-- They are trash (no boss, door, key or dungeon script needs them). Leg 1 seq 37-43 go: the five pulls (seq 38, 39, 40,
-- 42, 43), the water move of seq 41 (flag 524288: it left the party swimming and seq 44 and 45 were then refused) and the
-- deck landing of seq 37 (it only led to the pulls; the mesh has no floor under it that the ramp reaches, so it cannot be
-- lowered). The party walks from the ramp point of seq 36 to seq 44 and 45 on ground (31.6 yd), then to pull group 28.
-- Seq 44-51 become 37-44, and pull group 30 (old seq 48, now 39) comes before groups 28 and 29 (now 40, 41): the way
-- passes it first. Follows 2026_12_22_01 (core 0.1.43 heights).
-- PROVEN LIVE on core 0.1.43: steps 50 to 66, four tries (two with the final order; party min 62 and 66 %), and the rest
-- of the plan in the full run of 12-22 (5 of 5 bosses, 1 death, 0 wipes). Var'Taka's pack joins early in every try.
-- The walk from seq 38 to group 30 is about 580 yd round through shallow water and the lower floor.
-- Guard: every UPDATE is keyed on the row's values after that file and on the new height of creature 48100079, so on a
-- core whose creatures still stand at the old height, and on a second run, no row matches. The rows to remove are first
-- moved to seq + 200; only those are deleted. One transaction.
START TRANSACTION;
-- the rows to remove: parked at seq + 200
UPDATE `ai_dungeon_step` SET `seq` = 237
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 37
    AND `kind` = 'move'
    AND ABS(`x` - (-13495.700)) < 0.05 AND ABS(`y` - (2633.300)) < 0.05 AND ABS(`z` - (0.050)) < 0.05
    AND `flags` = 0
    AND `entries` = ''
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `kind` = 'pull'
    AND ABS(`x` - (-13601.771)) < 0.05 AND ABS(`y` - (2623.900)) < 0.05 AND ABS(`z` - (-39.243)) < 0.05
    AND `flags` = 0
    AND `entries` = '250187,258799,268462,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 239
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 39
    AND `kind` = 'pull'
    AND ABS(`x` - (-13583.650)) < 0.05 AND ABS(`y` - (2649.030)) < 0.05 AND ABS(`z` - (-50.150)) < 0.05
    AND `flags` = 0
    AND `entries` = '250187'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 240
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 40
    AND `kind` = 'pull'
    AND ABS(`x` - (-13546.800)) < 0.05 AND ABS(`y` - (2625.200)) < 0.05 AND ABS(`z` - (-39.247)) < 0.05
    AND `flags` = 0
    AND `entries` = '250187,268462'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 241
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 41
    AND `kind` = 'move'
    AND ABS(`x` - (-13504.000)) < 0.05 AND ABS(`y` - (2649.600)) < 0.05 AND ABS(`z` - (0.050)) < 0.05
    AND `flags` = 524288
    AND `entries` = ''
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `kind` = 'pull'
    AND ABS(`x` - (-13523.700)) < 0.05 AND ABS(`y` - (2671.722)) < 0.05 AND ABS(`z` - (-47.134)) < 0.05
    AND `flags` = 524288
    AND `entries` = '250187,258799,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 243
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 43
    AND `kind` = 'pull'
    AND ABS(`x` - (-13500.000)) < 0.05 AND ABS(`y` - (2636.270)) < 0.05 AND ABS(`z` - (-47.430)) < 0.05
    AND `flags` = 0
    AND `entries` = '268462'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
-- their unit rows
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 0
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13603.400)) < 0.05 AND ABS(`y` - (2613.830)) < 0.05 AND ABS(`z` - (-43.650)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 1
    AND `entry` = 268462
    AND `role` = 'pack'
    AND ABS(`x` - (-13603.100)) < 0.05 AND ABS(`y` - (2613.920)) < 0.05 AND ABS(`z` - (-42.800)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 2
    AND `entry` = 258799
    AND `role` = 'pack'
    AND ABS(`x` - (-13596.400)) < 0.05 AND ABS(`y` - (2619.480)) < 0.05 AND ABS(`z` - (-35.620)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 3
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13595.300)) < 0.05 AND ABS(`y` - (2621.640)) < 0.05 AND ABS(`z` - (-38.810)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 4
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13599.900)) < 0.05 AND ABS(`y` - (2624.670)) < 0.05 AND ABS(`z` - (-35.580)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 5
    AND `entry` = 258799
    AND `role` = 'pack'
    AND ABS(`x` - (-13606.500)) < 0.05 AND ABS(`y` - (2635.060)) < 0.05 AND ABS(`z` - (-39.230)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 238
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 38
    AND `idx` = 6
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13607.800)) < 0.05 AND ABS(`y` - (2638.700)) < 0.05 AND ABS(`z` - (-39.010)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 239
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 39
    AND `idx` = 0
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13586.100)) < 0.05 AND ABS(`y` - (2647.420)) < 0.05 AND ABS(`z` - (-45.300)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 239
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 39
    AND `idx` = 1
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13581.200)) < 0.05 AND ABS(`y` - (2650.640)) < 0.05 AND ABS(`z` - (-55.000)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 240
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 40
    AND `idx` = 0
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13550.700)) < 0.05 AND ABS(`y` - (2623.820)) < 0.05 AND ABS(`z` - (-35.850)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 240
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 40
    AND `idx` = 1
    AND `entry` = 268462
    AND `role` = 'pack'
    AND ABS(`x` - (-13547.200)) < 0.05 AND ABS(`y` - (2623.930)) < 0.05 AND ABS(`z` - (-35.920)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 240
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 40
    AND `idx` = 2
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13542.500)) < 0.05 AND ABS(`y` - (2627.850)) < 0.05 AND ABS(`z` - (-45.970)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `idx` = 0
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13518.500)) < 0.05 AND ABS(`y` - (2667.010)) < 0.05 AND ABS(`z` - (-47.470)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `idx` = 1
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13530.300)) < 0.05 AND ABS(`y` - (2667.160)) < 0.05 AND ABS(`z` - (-50.550)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `idx` = 2
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13526.500)) < 0.05 AND ABS(`y` - (2670.470)) < 0.05 AND ABS(`z` - (-47.520)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `idx` = 3
    AND `entry` = 258799
    AND `role` = 'pack'
    AND ABS(`x` - (-13520.200)) < 0.05 AND ABS(`y` - (2676.290)) < 0.05 AND ABS(`z` - (-43.800)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 242
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 42
    AND `idx` = 4
    AND `entry` = 250187
    AND `role` = 'pack'
    AND ABS(`x` - (-13523.000)) < 0.05 AND ABS(`y` - (2677.680)) < 0.05 AND ABS(`z` - (-46.330)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 243
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 43
    AND `idx` = 0
    AND `entry` = 268462
    AND `role` = 'pack'
    AND ABS(`x` - (-13500.000)) < 0.05 AND ABS(`y` - (2636.270)) < 0.05 AND ABS(`z` - (-47.430)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
-- the rest of leg 1 closes the gap, pull group 30 (old seq 48) before groups 28 and 29
UPDATE `ai_dungeon_step` SET `seq` = 37
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 44
    AND `kind` = 'move'
    AND ABS(`x` - (-13469.070)) < 0.05 AND ABS(`y` - (2602.670)) < 0.05 AND ABS(`z` - (-7.420)) < 0.05
    AND `flags` = 0
    AND `entries` = ''
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 38
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 45
    AND `kind` = 'move'
    AND ABS(`x` - (-13463.900)) < 0.05 AND ABS(`y` - (2598.000)) < 0.05 AND ABS(`z` - (-7.680)) < 0.05
    AND `flags` = 0
    AND `entries` = ''
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `kind` = 'pull'
    AND ABS(`x` - (-13551.267)) < 0.05 AND ABS(`y` - (2792.383)) < 0.05 AND ABS(`z` - (-13.142)) < 0.05
    AND `flags` = 0
    AND `entries` = '258849,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 40
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 46
    AND `kind` = 'pull'
    AND ABS(`x` - (-13487.200)) < 0.05 AND ABS(`y` - (2755.983)) < 0.05 AND ABS(`z` - (-10.993)) < 0.05
    AND `flags` = 0
    AND `entries` = '258849'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 41
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 47
    AND `kind` = 'pull'
    AND ABS(`x` - (-13528.500)) < 0.05 AND ABS(`y` - (2752.875)) < 0.05 AND ABS(`z` - (-10.650)) < 0.05
    AND `flags` = 0
    AND `entries` = '258799,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 42
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 49
    AND `kind` = 'pull'
    AND ABS(`x` - (-13523.850)) < 0.05 AND ABS(`y` - (2824.335)) < 0.05 AND ABS(`z` - (-10.705)) < 0.05
    AND `flags` = 0
    AND `entries` = '258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 43
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 50
    AND `kind` = 'pull'
    AND ABS(`x` - (-13482.550)) < 0.05 AND ABS(`y` - (2823.975)) < 0.05 AND ABS(`z` - (-10.540)) < 0.05
    AND `flags` = 0
    AND `entries` = '258799,258804'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step` SET `seq` = 44
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 51
    AND `kind` = 'boss'
    AND `entry` = 258924
    AND ABS(`x` - (-13506.600)) < 0.05 AND ABS(`y` - (2787.710)) < 0.05 AND ABS(`z` - (-10.750)) < 0.05
    AND `flags` = 0
    AND `entries` = '260096'
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 40
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 46
    AND `idx` = 0
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13486.800)) < 0.05 AND ABS(`y` - (2750.980)) < 0.05 AND ABS(`z` - (-10.760)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 40
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 46
    AND `idx` = 1
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13492.700)) < 0.05 AND ABS(`y` - (2754.180)) < 0.05 AND ABS(`z` - (-10.940)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 40
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 46
    AND `idx` = 2
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13482.100)) < 0.05 AND ABS(`y` - (2762.790)) < 0.05 AND ABS(`z` - (-11.280)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 41
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 47
    AND `idx` = 0
    AND `entry` = 258799
    AND `role` = 'pack'
    AND ABS(`x` - (-13530.800)) < 0.05 AND ABS(`y` - (2750.730)) < 0.05 AND ABS(`z` - (-10.400)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 41
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 47
    AND `idx` = 1
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13526.200)) < 0.05 AND ABS(`y` - (2755.020)) < 0.05 AND ABS(`z` - (-10.900)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 0
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13561.400)) < 0.05 AND ABS(`y` - (2784.000)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 1
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13554.900)) < 0.05 AND ABS(`y` - (2784.950)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 2
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13544.800)) < 0.05 AND ABS(`y` - (2786.250)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 3
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13551.200)) < 0.05 AND ABS(`y` - (2788.710)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 4
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13557.300)) < 0.05 AND ABS(`y` - (2790.440)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 5
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13559.700)) < 0.05 AND ABS(`y` - (2792.530)) < 0.05 AND ABS(`z` - (-13.420)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 6
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13539.200)) < 0.05 AND ABS(`y` - (2793.530)) < 0.05 AND ABS(`z` - (-12.490)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 7
    AND `entry` = 258849
    AND `role` = 'pack'
    AND ABS(`x` - (-13547.400)) < 0.05 AND ABS(`y` - (2804.300)) < 0.05 AND ABS(`z` - (-12.920)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 39
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 48
    AND `idx` = 8
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13545.500)) < 0.05 AND ABS(`y` - (2806.740)) < 0.05 AND ABS(`z` - (-12.350)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 42
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 49
    AND `idx` = 0
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13519.600)) < 0.05 AND ABS(`y` - (2819.840)) < 0.05 AND ABS(`z` - (-10.520)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 42
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 49
    AND `idx` = 1
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13528.100)) < 0.05 AND ABS(`y` - (2828.830)) < 0.05 AND ABS(`z` - (-10.890)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 43
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 50
    AND `idx` = 0
    AND `entry` = 258799
    AND `role` = 'pack'
    AND ABS(`x` - (-13483.400)) < 0.05 AND ABS(`y` - (2821.170)) < 0.05 AND ABS(`z` - (-10.430)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 43
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 50
    AND `idx` = 1
    AND `entry` = 258804
    AND `role` = 'pack'
    AND ABS(`x` - (-13481.700)) < 0.05 AND ABS(`y` - (2826.780)) < 0.05 AND ABS(`z` - (-10.650)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 44
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 51
    AND `idx` = 0
    AND `entry` = 258924
    AND `role` = 'boss'
    AND ABS(`x` - (-13506.600)) < 0.05 AND ABS(`y` - (2787.710)) < 0.05 AND ABS(`z` - (-10.750)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 44
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 51
    AND `idx` = 1
    AND `entry` = 260096
    AND `role` = 'first'
    AND ABS(`x` - (-13516.700)) < 0.05 AND ABS(`y` - (2791.040)) < 0.05 AND ABS(`z` - (-10.750)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 44
  WHERE `plan` = 'the_drowned_city'
    AND `leg` = 1
    AND `seq` = 51
    AND `idx` = 2
    AND `entry` = 260096
    AND `role` = 'first'
    AND ABS(`x` - (-13502.500)) < 0.05 AND ABS(`y` - (2781.810)) < 0.05 AND ABS(`z` - (-10.750)) < 0.05
    AND EXISTS (SELECT 1 FROM `creature` WHERE `guid` = 48100079 AND `id` = 268462 AND ABS(`position_z` - (-47.430)) < 0.05);
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` >= 200;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` >= 200;
COMMIT;
