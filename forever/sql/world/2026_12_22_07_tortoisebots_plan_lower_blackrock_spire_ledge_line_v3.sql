-- lower_blackrock_spire: map 229, 8 legs, 428 steps, 119 pull groups, 364 unit rows
-- Lower Blackrock Spire leg 0 seq 53-58 (steps 53-58, the bridge fights of group 19; TBF #1265, ledge hold v3): one ledge line
-- 16 -577 37 -592 on all six rows. Never edit once applied.
--  Today only the pull rows seq 55 and 58 hold the line 16 -576 29 -589 (from 2026_12_22_04). The new line runs along the
--  east edge of the sag (the near side is the east deck: fight point seq 53/56 +11.8 yd, stand seq 54 +6.9 yd, stand seq 57
--  +4.0 yd; the bridge's link east end +2.1 yd, its west end -13.5 yd). It goes on seq 53 (move), 54 (move), 56 (rest) and 57
--  (move, exact walk) as well: the loader and LedgeHoldOfMember read the `ledge` column of any row kind, and the hold reads
--  the current row, so it also holds a fight that starts while the party stands on those rows, not only the one of a pull row's
--  armed leash. Seq 59-61 (the hop west across the bridge) get none: they cross it on purpose.
--  Only the `ledge` column of seq 53, 54, 55, 56, 57 and 58 changes; no step, no unit row, no other column.
--  DESIGN, live check pending: the segment (steps 52-58, start at 50, two fresh copies) is for the run with TortoiseBots.Run.LedgeHold = 1.
-- Counts: 428 steps, 119 pull groups and 364 unit rows unchanged.
START TRANSACTION;

-- Seq 53 (move, the fight point of the seq 55 stand pull), 54 (move, the firing stand), 56 (rest, the regroup point) and
-- 57 (move, the exact walk to the second stand). Expected ROW_COUNT: 1 each (repeat: 0).
UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 53 AND `kind` = 'move' AND `flags` = 0
  AND ABS(`x` - 37.367) < 0.02 AND ABS(`y` - (-577.73)) < 0.02
  AND `ledge` IS NULL;

UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 54 AND `kind` = 'move' AND `flags` = 0
  AND ABS(`x` - 33.4) < 0.02 AND ABS(`y` - (-580.9)) < 0.02
  AND `ledge` IS NULL;

UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 56 AND `kind` = 'rest' AND `flags` = 0
  AND ABS(`x` - 37.367) < 0.02 AND ABS(`y` - (-577.73)) < 0.02
  AND `ledge` IS NULL;

UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 57 AND `kind` = 'move' AND `flags` = 64
  AND ABS(`x` - 21.5) < 0.02 AND ABS(`y` - (-576.0)) < 0.02
  AND `ledge` IS NULL;

-- Seq 55 and 58 (the pull rows): the old line 16 -576 29 -589 becomes the new one. Expected ROW_COUNT: 1 each (repeat: 0).
UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'pull' AND `entries` = '9097'
  AND `flags` = 83894272
  AND ABS(`x` - 3.47) < 0.02 AND ABS(`y` - (-585.27)) < 0.02
  AND `ledge` = '16 -576 29 -589';

UPDATE `ai_dungeon_step` SET `ledge` = '16 -577 37 -592'
WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 58 AND `kind` = 'pull' AND `entries` = '9098'
  AND `flags` = 83894272
  AND ABS(`x` - (-4.3)) < 0.02 AND ABS(`y` - (-582.4)) < 0.02
  AND `ledge` = '16 -576 29 -589';

COMMIT;
