-- lower_blackrock_spire: map 229, 8 legs, 428 steps, 119 pull groups, 366 unit rows
-- Lower Blackrock Spire, the two fixes of run lbrsseg85-1222-0625 (TBF #1265) as one migration. Never edit once applied.
--  1. Leg 1 seq 0/1/4 (steps 100/101/104): the via move and the two rests move from 0 -448 -18.5 (held by 9261 guid
--     20043771 at 19.7 yd and War Master Voone 9237 guid 20045840 at 20.3 yd) to -2 -428 -18.7, clear of every DB
--     spawn by 24.7 yd, 8.8 yd from the camp stand 1 (seq 2). DESIGN, NOT LIVE-PROVED: the live run reached the point
--     by a GM party teleport, so whether the run's own hop from the Omokk hall to -2 -428 -18.7 is accepted must
--     still be shown. No seq shifts, no unit rows on these seqs.
--  2. Leg 5 seq 45/46/47 (steps 409/410/411, pull groups 19-21): the three packs stand on a separate navmesh island
--     over the scorpid pit that no path reaches, for any run. seq 45 becomes a rest, seq 46 and 47 become moves, all
--     at -90 -294 71.1 on the west platform (complete path to seq 48 and from group 18), and the 7 trash unit rows
--     (9583 x1, 9693 x2, 9716 x2, 9717 x2) are dropped; no boss. PROVED LIVE in lbrsseg85-1222-0625: a fresh run from
--     step 0 with every spawn alive keeps the drop, and the run then reached the plan end with all 7 bosses dead.
--     No seq shifts.
-- Counts: 428 steps unchanged, pull groups 122 -> 119 (leg 5 seq 45-47), unit rows 373 -> 366 (their seven).
START TRANSACTION;
-- 1) Leg 1 seq 0/1/4: the three rows from the old held point to the clear point. Expected ROW_COUNT: 1 each (repeat: 0).
SET @tb_lbrsseg85_s100 := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 0 AND `kind` = 'move' AND `comment` = 'via'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05);
UPDATE `ai_dungeon_step` SET `x` = -2.000, `y` = -428.000, `z` = -18.700,
  `comment` = 'fx-lbrsseg85-s100: via, clear spot; was 0 -448 -18.5, held by 9261 and Voone; design, not live-proved (GM teleport in the run)'
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 0 AND `kind` = 'move' AND `comment` = 'via'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05
    AND @tb_lbrsseg85_s100 = 1;

SET @tb_lbrsseg85_s101 := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 1 AND `kind` = 'rest'
    AND `comment` = 'rest to the full lines before the Firebrand camp (17 spawns, scout 66 wipes at steps 101 and 108)'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05);
UPDATE `ai_dungeon_step` SET `x` = -2.000, `y` = -428.000, `z` = -18.700
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 1 AND `kind` = 'rest'
    AND `comment` = 'rest to the full lines before the Firebrand camp (17 spawns, scout 66 wipes at steps 101 and 108)'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05
    AND @tb_lbrsseg85_s101 = 1;

SET @tb_lbrsseg85_s104 := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 4 AND `kind` = 'rest'
    AND `comment` = 'rest to the full lines before camp pull 2'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05);
UPDATE `ai_dungeon_step` SET `x` = -2.000, `y` = -428.000, `z` = -18.700
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 4 AND `kind` = 'rest'
    AND `comment` = 'rest to the full lines before camp pull 2'
    AND ABS(`x` - 0.000) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-18.500)) < 0.05
    AND @tb_lbrsseg85_s104 = 1;

-- 2) Leg 5 seq 45/46/47: drop the 7 unit rows of pull groups 19-21 and turn the pulls into rest/moves on the west
-- platform. Expected ROW_COUNT: unit DELETEs 2/3/2 (repeat: 0), step UPDATEs 1 each (repeat: 0).
SET @tb_lbrsseg85_s45_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 45);
SET @tb_lbrsseg85_s46_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 46);
SET @tb_lbrsseg85_s47_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 47);
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 45
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 46
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 47
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;

UPDATE `ai_dungeon_step` SET `kind` = 'rest', `x` = -90.000, `y` = -294.000, `z` = 71.100,
  `radius` = 0.000, `param` = 0, `flags` = 1048576, `entries` = '',
  `comment` = 'fx-lbrsseg85-s409: rest on the west platform; was pull group 19 (east island over the pit)'
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 45 AND `kind` = 'pull'
    AND `comment` = 'pull group 19' AND `entries` = '9583,9716'
    AND ABS(`x` - (-52.740)) < 0.05 AND ABS(`y` - (-344.340)) < 0.05
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = -90.000, `y` = -294.000, `z` = 71.100,
  `radius` = 0.000, `param` = 0, `flags` = 0, `entries` = '',
  `comment` = 'fx-lbrsseg85-s409: was pull group 20 (east island over the pit), skipped'
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 46 AND `kind` = 'pull'
    AND `comment` = 'pull group 20' AND `entries` = '9693,9716,9717'
    AND ABS(`x` - (-53.380)) < 0.05 AND ABS(`y` - (-315.580)) < 0.05
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = -90.000, `y` = -294.000, `z` = 71.100,
  `radius` = 0.000, `param` = 0, `flags` = 0, `entries` = '',
  `comment` = 'fx-lbrsseg85-s409: was pull group 21 (east island over the pit), skipped'
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 5 AND `seq` = 47 AND `kind` = 'pull'
    AND `comment` = 'pull group 21' AND `entries` = '9717,9693'
    AND ABS(`x` - (-47.000)) < 0.05 AND ABS(`y` - (-298.500)) < 0.05
    AND @tb_lbrsseg85_s45_units = 2 AND @tb_lbrsseg85_s46_units = 3 AND @tb_lbrsseg85_s47_units = 2;
COMMIT;
