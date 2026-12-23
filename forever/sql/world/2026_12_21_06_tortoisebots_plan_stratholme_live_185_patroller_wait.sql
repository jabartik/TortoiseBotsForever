-- stratholme_live leg 0 seq 185 (TBF #1265): the hall patroller 20054066 (entry 10418) never came into shot from S4
-- (the stand S4 only sees a short stretch of its path 800540660, no 2.25 s ahead window for Run.StandPullShotLosAhead).
-- Seq 184 moves the party to the midpoint of S4 and S5, 3604.5 -3105.5 134.2 (22.3 yd from lane 800540660, 23.2 yd from
-- lane 800540830, 27.4 yd or more from the living hall packs). Seq 185 pulls the patroller at the midpoint of path nodes
-- 19 and 20, 3589.99 -3087.315 135.832 radius 3, flags 83894400 (stand pull, no-walk, fight-back, way clearance 12),
-- entries 10418; the fight-back remains at the 3620.2 -3079.3 rest point. Only the two rows change: seq, entries, kinds and
-- every unit row stay. Guarded on the old values (a repeat run, or a plan already carrying this change, matches nothing);
-- one transaction; never edit once applied.
-- stratholme_live: map 329, 3 legs, 262 steps, 59 pull groups, 222 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3604.500, `y` = -3105.500, `z` = 134.200, `comment` = 'pull stand mid-S4/S5 for hall patroller 20054066 (10418): sight to path 800540660 nodes 19-20' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 184 AND `kind` = 'move' AND `entries` = '' AND ABS(`x` - 3603.000) < 0.05 AND ABS(`y` - -3107.000) < 0.05 AND ABS(`z` - 134.200) < 0.05 AND ABS(`radius` - 0.000) < 0.05 AND `flags` = 0;
UPDATE `ai_dungeon_step` SET `x` = 3589.990, `y` = -3087.315, `z` = 135.832, `radius` = 3.000, `flags` = 83894400, `comment` = 'hall patroller 20054066 (10418): no-walk stand pull, point on path 800540660 nodes 19-20 midpoint, sight from 3604.5 -3105.5; fought back at 3620.2 -3079.3' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 185 AND `kind` = 'pull' AND `entries` = '10418' AND `param` = 12 AND `flags` = 620765312 AND ABS(`x` - 3594.550) < 0.05 AND ABS(`y` - -3083.020) < 0.05 AND ABS(`z` - 135.759) < 0.05 AND ABS(`radius` - 3.000) < 0.05;
COMMIT;
