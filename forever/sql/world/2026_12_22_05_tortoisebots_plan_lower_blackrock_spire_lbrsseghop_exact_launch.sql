-- lower_blackrock_spire: map 229, 8 legs, 428 steps, 119 pull groups, 364 unit rows
-- Lower Blackrock Spire: the second exact hop launch point (TBF #1265, run lbrsseghop-1222-1143, 2026-12-22).
-- DESIGN, LIVE CHECK PENDING: checked offline on the box's map 229 tiles (mmap_probe / VMAP), not live-proved.
--  Leg 0 seq 75 (step 76, the exact launch of the seq 76 move_hop_exact): the point -38.77 -486.71 30.17 with
--  flags 0 stopped the lead 1.9 yd short twice (scout 66 / full run 1) and again in lbrsseghop-1222-1143 (the lead
--  stood at -37.3 -487.6 29.4, the seq 74 pull point), so ExactLaunchBroken paused the hop. It becomes the seq 74
--  point -37.276 -487.625 29.403 with flags 64 (exact move): navmesh snap 0.58 yd, the seq 74 walk is one polygon,
--  free floor radius 4.66 yd (old point 3.90 yd), and the straight hop line to -37.99 -466.73 30.72 has VMAP floor
--  under it all the way (every 2 yd: 29.40 29.49 29.58 29.67 29.76 29.86 29.95 30.05 30.16 30.28 30.40; end 30.45;
--  the old line's floor was 29.44 .. 30.33, end 30.45). No seq shift; seq 76 and its unit rows are unchanged.
-- Counts unchanged: 428 steps, 119 pull groups, 364 unit rows.
START TRANSACTION;
SET @tb_lbrs76_s75 := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 75 AND `kind` = 'move'
    AND `flags` = 0
    AND ABS(`x` - (-38.770)) < 0.05 AND ABS(`y` - (-486.710)) < 0.05 AND ABS(`z` - 30.170) < 0.05);
UPDATE `ai_dungeon_step` SET `x` = -37.276, `y` = -487.625, `z` = 29.403, `flags` = 64,
  `comment` = 'DESIGN, LIVE CHECK PENDING: lane south end exact launch at the seq 74 point, 0.03 yd from the live lead pause -37.3 -487.6 29.4; was -38.77 -486.71 30.17 flags 0 (1.9 yd short)'
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 75 AND `kind` = 'move'
    AND `flags` = 0
    AND ABS(`x` - (-38.770)) < 0.05 AND ABS(`y` - (-486.710)) < 0.05 AND ABS(`z` - 30.170) < 0.05
    AND @tb_lbrs76_s75 = 1;
COMMIT;
