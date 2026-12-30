-- blackrock_depths: map 230, 10 legs, 973 steps, 258 pull groups, 970 unit rows
-- Blackrock Depths leg 7 seq 9 (global step 708, TBF #1265): the pull of group 46 loses its flags (16785408 -> 0), so it
-- is a plain pull and the tank walks up to it. The old stand point (720.5, -104) has no line of sight to the patrol the
-- pull is for: a line-of-sight check from that point sees none of the patrol path points (20.8 to 61.7 yd), while a plain
-- approach point near (708, -101) sees all of them.
-- WORKED LIVE 3 of 3 on 2026-12-22 (run brdgroup46, started at step 707 and stopped at step 711 each time): the pack
-- was fought and cleared with 0 deaths, 0 wipes, 0 pauses, the tank alive. These were three short segment runs of this
-- one row, not a full dungeon run.
-- Counts unchanged: 973 steps, 258 pull groups, 970 unit rows. A second run changes 0 rows (the flags are already 0).
-- Never edit once applied.
-- Guard: the row is matched on its place (leg 7 seq 9, kind pull), its point (695.89, -93.97) and the old flags value.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'blackrock_depths' AND `leg` = 7 AND `seq` = 9 AND `kind` = 'pull' AND `flags` = 16785408
    AND ABS(`x` - 695.89) < 0.05 AND ABS(`y` - (-93.97)) < 0.05;
COMMIT;
