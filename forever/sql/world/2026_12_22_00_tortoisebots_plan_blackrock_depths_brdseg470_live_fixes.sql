-- blackrock_depths: map 230, 10 legs, 951 steps, 252 pull groups, 954 unit rows
-- Blackrock Depths, the two live fixes of run brdseg470-1222-0622 (TBF #1265) as one migration. Never edit once applied.
--  1. Leg 2 seq 33 (step 473): the group 2 stand pull (entries 8894,8893,8895) is committed as a move to the party's
--     group 2 fight point 636.74 122.29 -73.8, with radius, param, flags and entries cleared, and its five unit rows
--     dropped. The pack was dead at the pause (5 kills); the old run record held one unit 8895 0x14 alive and the pull
--     waited 300 s behind patrols. PROVED LIVE in brdseg470-1222-0622 (the party then cleared 476, 479, boss 9016 at
--     481, and 483-486, 0 wipes, 0 deaths inside the run). Both writes are gated on the same preimage (the step row and
--     its five pack unit rows) through session variables, so any mismatch changes nothing. No seq shifts.
--  2. Leg 3 seq 5 (step 487): the group 3 approach move goes from 715 -14 -45.6 to 712 0 -45.8 (comment updated). The
--     upper floor is not joined to the party's floor on the navmesh, so a GM party teleport up to this point is still
--     needed and is NOT a row in the plan; the row part the run then walked through is committed here. PROVED LIVE in
--     brdseg470-1222-0622 (after the GM party teleport to 712 0 -44.6, rows 487-499 cleared, boss 9033 at 500 dead,
--     0 deaths, 0 pauses).
-- Counts: 951 steps unchanged, pull groups 253 -> 252 (leg 2 seq 33), unit rows 959 -> 954 (its five).
START TRANSACTION;
SET @tb_brdseg470_s473 := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'pull'
    AND `entries` = '8894,8893,8895' AND ABS(`radius` - 10.000) < 0.05 AND `param` = 15 AND `flags` = 83894400
    AND ABS(`x` - 669.120) < 0.05 AND ABS(`y` - 136.160) < 0.05);
SET @tb_brdseg470_s473_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33 AND `role` = 'pack');
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 636.740, `y` = 122.290, `z` = -73.800,
  `radius` = 0.000, `param` = 0, `flags` = 0, `entries` = '',
  `comment` = 'fx-brdseg470-s473: group 2 dead at pause 473; was stand pull 8894,8893,8895 at 669.12 136.16'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33 AND `kind` = 'pull'
    AND `entries` = '8894,8893,8895' AND ABS(`radius` - 10.000) < 0.05 AND `param` = 15 AND `flags` = 83894400
    AND ABS(`x` - 669.120) < 0.05 AND ABS(`y` - 136.160) < 0.05
    AND @tb_brdseg470_s473 = 1 AND @tb_brdseg470_s473_units = 5;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 33
    AND @tb_brdseg470_s473 = 1 AND @tb_brdseg470_s473_units = 5;
UPDATE `ai_dungeon_step` SET `x` = 712.000, `y` = 0.000, `z` = -45.800,
  `comment` = 'fx-brdseg470-s487: pull group 3 approach; was 715 -14 -45.6, held by the leg 4 east pack (upper floor needs a GM party teleport; not a row)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` = 5 AND `kind` = 'move'
    AND `comment` = 'pull group 3 approach'
    AND ABS(`x` - 715.000) < 0.05 AND ABS(`y` - (-14.000)) < 0.05 AND ABS(`z` - (-45.600)) < 0.05;
COMMIT;
