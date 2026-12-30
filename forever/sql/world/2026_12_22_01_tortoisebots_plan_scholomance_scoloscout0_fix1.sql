-- scholomance: map 289, 11 legs, 818 steps, 169 pull groups, 416 unit rows
-- Scholomance leg 0 (TBF #1265): the live fix 1 of run scholoscout0-1222-0935 as one migration. Never edit once applied.
-- All four rows are PROVED LIVE in scholoscout0-1222-0935 (run 2, started at step 59 with the packs alive, cleared
-- 59-91, 0 deaths, 0 pauses):
--  1. Leg 0 seq 59 (move), 61 (wait_clear) and 66 (move): the hall patroller stand moves from 258.133 135.467 110.073
--     to 260.5 140.0 109.9 (the seq 63 point). The old stand had no sight of the patroller 10487 (wall at y 137);
--     from 260.5 140 the run pulled the patroller alone, killed it and waited it out at seq 61.
--  2. Leg 0 seq 64 (pull 10469,10477,10498): flags 8192 -> 83894272 (stand pull, no walk, fight back) so group 26
--     fights back at the seq 62 rest point 261.115 119.406, not at the new stand; the run killed the four units there.
-- Guards compare the old values (ABS < 0.05); idempotent: a repeat run changes 0 rows. No step added, removed or
-- moved; counts stay 818 steps, 169 pull groups, 416 unit rows.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 260.500, `y` = 140.000, `z` = 109.900,
  `comment` = 'hall patroller first: its stand (scholoscout0 fix1: 260.5 140 sees the lane; 258.133 135.467 is blind behind the gate wall)'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 59 AND `kind` = 'move'
    AND ABS(`x` - 258.133) < 0.05 AND ABS(`y` - 135.467) < 0.05 AND ABS(`z` - 110.073) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = 260.500, `y` = 140.000, `z` = 109.900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 61 AND `kind` = 'wait_clear'
    AND ABS(`x` - 258.133) < 0.05 AND ABS(`y` - 135.467) < 0.05 AND ABS(`z` - 110.073) < 0.05;
UPDATE `ai_dungeon_step` SET `flags` = 83894272,
  `comment` = 'pull group 26 with the hall Adept: stand pull from seq 63, no walk, fought back at the seq 62 rest point 261.115 119.406'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 64 AND `kind` = 'pull'
    AND `flags` = 8192 AND `entries` = '10469,10477,10498'
    AND ABS(`x` - 232.440) < 0.05 AND ABS(`y` - 141.410) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = 260.500, `y` = 140.000, `z` = 109.900
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 66 AND `kind` = 'move'
    AND ABS(`x` - 258.133) < 0.05 AND ABS(`y` - 135.467) < 0.05 AND ABS(`z` - 110.073) < 0.05;
COMMIT;
