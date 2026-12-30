-- blackrock_depths: map 230, 10 legs, 951 steps, 252 pull groups, 954 unit rows
-- Blackrock Depths, the three proved live row fixes of runs brdscout330-1222-0916 and brd-full47-1222-0709 (TBF #1265)
-- as one migration. Never edit once applied.
--  1. Leg 1 seq 303 (step 377): the move 585.333 -106.667 -45.398 sits on a broken stair edge with no navmesh route from
--     seq 302. It moves to the stair foot 585.333 -107.667 -45.773 (0 of 3969 jittered starts fail). PROVED LIVE in
--     brdscout330-1222-0916 (fix1): after the replan the scout walked on to step 470 with 0 wipes.
--  2. Leg 1 seq 329 (step 403): the upward-pass move 585.6 -103.467 -45.398 stops on the same stair edge. It moves to the
--     stair top 589.6 -104 -43.798 (the same point as seq 330; 0 of 4851 starts fail from seq 328). PROVED LIVE in
--     brdscout330-1222-0916 (fix1): passed in run 2, 0 deaths, 0 wipes.
--  3. Leg 1 seq 243 (step 321; seq 247 in the run's live-shaped plan): the group 8 stand move 620 -30 -73.3 is off the
--     navmesh. It moves to 623 -30 -73.87. PROVED LIVE in brd-full47-1222-0709 (fix1): run 47 passed it and reached
--     step 476 with 0 deaths.
-- All three are move rows guarded on their old point; no step is added, moved or removed, no unit row changes.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 585.333, `y` = -107.667, `z` = -45.773,
  `comment` = 'approach path (stair foot: no navmesh route from the 585.6 -103.467 stair edge; brdscout330-1222-0916 fix1, step 377)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 303 AND `kind` = 'move'
    AND ABS(`x` - 585.333) < 0.05 AND ABS(`y` - (-106.667)) < 0.05 AND ABS(`z` - (-45.398)) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = 589.600, `y` = -104.000, `z` = -43.798,
  `comment` = 'stair top (no stop on the 585.6 -103.467 stair edge; same point as seq 330; brdscout330-1222-0916 fix1, step 403)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 329 AND `kind` = 'move'
    AND ABS(`x` - 585.600) < 0.05 AND ABS(`y` - (-103.467)) < 0.05 AND ABS(`z` - (-45.398)) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = 623.000, `y` = -30.000, `z` = -73.870,
  `comment` = 'stand for group 8 pull 8921: moved to 623 -30 -73.87 from the off-mesh 620 -30 -73.3 (brd-full47-1222-0709 fix1, step 321)'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 243 AND `kind` = 'move'
    AND ABS(`x` - 620.000) < 0.05 AND ABS(`y` - (-30.000)) < 0.05 AND ABS(`z` - (-73.300)) < 0.05;
COMMIT;
