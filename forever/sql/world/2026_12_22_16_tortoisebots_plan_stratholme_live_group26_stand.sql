-- stratholme_live: map 329, 3 legs, 269 steps, 61 pull groups, 226 unit rows
-- Stratholme (live side) leg 0 seq 187 and 203 (TBF #1312, global steps 186 and 202 counted from 0): the stand of pull
-- group 26 (seq 188, and its second row seq 204) moves 1.2 yd from 3606 -3084 to 3604.8 -3084.05, straight toward the
-- standing 10420 20054137.
-- MEASURED on the committed spawn list: 20054137 was 29.26 yd from the old stand, over the 29 yd a stand pull's
-- 30 yd opener can use; it is 28.06 yd from the new one, 10418 26.2 yd and 10419 23.5 yd. A line-of-sight probe of
-- 2026-12-13 saw 10420 and 10419 from the old stand, and nothing of this group from a point 4.3 yd south-west of it,
-- so the move follows the line to 10420 that the probe saw. The standing 10418 20054067 of the west pair is 16.7 yd
-- from the new stand (17.5 yd from the old one).
-- NOT PROVEN LIVE.
-- Counts unchanged. A second run changes 0 rows. Never edit once applied.
-- Guard: each row is matched on its place, kind move and the old point.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3604.8, `y` = -3084.05,
    `comment` = 'fix3: pull stand W2 for group 26 FIRST (its 10419 20054086 stands 15.1 yd off the body-pull way); 28.1 yd from its 10420'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 187 AND `kind` = 'move'
    AND ABS(`x` - 3606.0) < 0.05 AND ABS(`y` - (-3084.0)) < 0.05;
UPDATE `ai_dungeon_step` SET `x` = 3604.8, `y` = -3084.05,
    `comment` = 'pull stand W2 for group 26, 23.5-28.1 yd from it; the west pair is dead'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 203 AND `kind` = 'move'
    AND ABS(`x` - 3606.0) < 0.05 AND ABS(`y` - (-3084.0)) < 0.05;
COMMIT;
