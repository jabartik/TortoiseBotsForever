-- The Shaper's Terrace leg 1 (venomridge) tar-pit rows after the proven live dry points of 2026-12-19.
-- Live pauses at leg 1 seq 5, seq 9 and seq 11 all refused the lead's move as liquid; the party stood dry at
-- -5709.2 -1255.6 -6.4 and walked from there to -5729.3 -1262.9 -6.4.
-- seq 9's hop is the dry point -5709.2 -1255.6 -6.4 (walked live).
-- seq 5's pull of pack 261779 approached a liquid point, so it becomes a move to the same dry point and its 2 unit rows go.
-- seq 11 and seq 12's stand pull of pack 262684 is liquid, so both become moves to -5729.3 -1262.9 -6.4 and seq 12's
-- 3 unit rows go. Seq 10 and seq 13 keep the -5729.32 -1262.93 -5.4 hop; seq 14 (pull group 10) is unchanged.
-- Guards compare the old coordinates with ABS(x - v) < 0.05 (never =: the columns are FLOAT).
-- Idempotent: updates only match the old coordinates, and the unit deletes find nothing on a second run.
-- the_shapers_terrace: map 3001, 6 legs, 193 steps, 172 pull groups, 341 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 5;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 12;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = -5709.200, `y` = -1255.600, `z` = -6.400,
  `radius` = 0, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '',
  `comment` = 'via: skip pull group 4 (approach in liquid)'
 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 5 AND `kind` = 'pull'
   AND ABS(`x` - (-5721.730)) < 0.05 AND ABS(`y` - (-1323.160)) < 0.05 AND ABS(`z` - (-6.890)) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = -5709.200, `y` = -1255.600, `z` = -6.400,
  `comment` = 'via: round the tar pit (dry point)'
 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 9 AND `kind` = 'move'
   AND ABS(`x` - (-5720.530)) < 0.05 AND ABS(`y` - (-1266.130)) < 0.05 AND ABS(`z` - (-0.070)) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = -5729.300, `y` = -1262.900, `z` = -6.400,
  `comment` = 'via: skip stand (dry point)'
 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 11 AND `kind` = 'move'
   AND ABS(`x` - (-5734.000)) < 0.05 AND ABS(`y` - (-1284.000)) < 0.05 AND ABS(`z` - (-6.740)) < 0.05;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = -5729.300, `y` = -1262.900, `z` = -6.400,
  `radius` = 0, `item` = 0, `param` = 0, `flags` = 0, `timeout_s` = 0, `entries` = '',
  `comment` = 'via: skip stand pull (dry point)'
 WHERE `plan` = 'the_shapers_terrace' AND `leg` = 1 AND `seq` = 12 AND `kind` = 'pull'
   AND ABS(`x` - (-5739.510)) < 0.05 AND ABS(`y` - (-1305.540)) < 0.05 AND ABS(`z` - (-7.370)) < 0.05;
COMMIT;
