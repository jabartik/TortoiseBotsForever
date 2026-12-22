-- Stratholme (live side) leg 0: drop the two later duplicate pulls the one-to-one spawn match gives nothing to.
-- The DONE run skipped both (59 of 61 pulls done): seq 59 (pull 10405, spawn 20053674) duplicates the earlier seq 57
-- pull's spawn, and seq 204 (pull 10418,10419,10420, group 26) duplicates the earlier seq 188 pull's three spawns.
-- Their step rows and unit rows go; nothing else changes. Idempotent: keyed by (plan, leg, seq).
-- stratholme_live: map 329, 3 legs, 267 steps, 59 pull groups, 222 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 59;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 59;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 204;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 204;
COMMIT;
