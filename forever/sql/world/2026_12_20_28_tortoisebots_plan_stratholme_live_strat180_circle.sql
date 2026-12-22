-- stratholme_live leg 0 seq 181 (TBF #1265, Codex design 12-21): the hall patroller 20054066 (entry 10418) pull circle moves onto
-- the patrol path (path 800540660, the midpoint of nodes 4 and 5). x 3600.300 -> 3594.550, y -3095.100 -> -3083.020, z 135.200 ->
-- 135.759, radius 2.500 -> 3.000. Only those four columns change: seq stays 181, and the keys (entries 10418, param 12, flags
-- 620765312), seq 179, 180, 185, 189 and every unit row are untouched.
-- Guarded on the current values: a second run, or a plan that already has the new circle, matches nothing. One transaction; never
-- edit once applied.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3594.550, `y` = -3083.020, `z` = 135.759, `radius` = 3.000 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 181 AND `kind` = 'pull' AND `entries` = '10418' AND `param` = 12 AND `flags` = 620765312 AND ABS(`x` - 3600.300) < 0.05 AND ABS(`y` - -3095.100) < 0.05 AND ABS(`z` - 135.200) < 0.05 AND ABS(`radius` - 2.500) < 0.05;
COMMIT;
