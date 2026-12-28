-- sunken_temple: map 109, 8 legs, 4357 steps, 100 pull groups, 343 unit rows
--
-- Leg 2 seq 237 (global step 1529) pulled group 7 (entries 5259,8318,5267) at -575.59 187.54 -69.4, a floor
-- 21.4 yd above the z -90.83 floor the party walks before the climb and 15.4 yd below the z -54.03 upper floor.
-- The nearest upper-floor route point, leg 2 seq 238 at -529.333 178.667 -54.03, is 49.54 yd (3D) from the pack
-- centre, beyond the 28.5 yd stand-pull range, and no upper-floor route point lies within 25 yd. The leg 2 goal
-- does not need this pack, so seq 237 becomes a move to that first upper-floor point and the pack stays out of
-- the route as an optional pack: no pull is left before or after the climb to defer and then skip as not cleared.
-- Its seven unit rows stay unchanged. One guarded UPDATE, safe to rerun.
START TRANSACTION;
UPDATE `ai_dungeon_step`
SET `kind` = 'move', `x` = -529.333, `y` = 178.667, `z` = -54.030, `radius` = 0.000, `entries` = '',
    `comment` = 'upper-floor move; optional pack 5259,8318,5267 left out (nearest upper-floor point 49.5 yd away)'
WHERE `plan` = 'sunken_temple' AND `leg` = 2 AND `seq` = 237 AND `kind` = 'pull'
  AND ABS(`x` - (-575.590)) < 0.01 AND ABS(`y` - 187.540) < 0.01 AND ABS(`z` - (-69.400)) < 0.01
  AND ABS(`radius` - 18.200) < 0.01 AND `entries` = '5259,8318,5267' AND `comment` = 'pull group 7';
COMMIT;
