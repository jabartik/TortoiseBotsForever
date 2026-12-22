-- scholomance: map 289, 11 legs, 631 steps, 128 pull groups, 353 unit rows
--
-- Leg 0 pulled two groups 3.1-5.0 yd apart. Spawn 20300839 is the lane patroller (movetype 2, path 803008390
-- west along y 29-30) and the trio of group 9 stands on its spawn. A level-60 live run pulled the patroller
-- alone from the seq 17 approach, woke group 9, and the fight ran west along the lane into the static pack at
-- 209-213 8-12 (Risen Guard 10489, Spectral Researcher 10499) and the Blood Steward 14861 line: four member
-- deaths. One stand pull from inside the cleared first room opens on all four at once.
--
-- The stand moves from 229.6 45.9 into the cleared room's middle, 235.500 54.000 z 115.791 (3.8 yd west of room
-- spawn 20048849 at 239.281 53.659): 23.0-29.0 yd flat from the four units, 22 yd or more from every creature
-- spawn no leg 0 pull row up to seq 18 owns, and 20 yd or more from the patroller's path west of its own spawn.
-- The pull row sits on the group 9 centroid, radius 6.000, entries 10471,10470, param 30 (the patroller
-- clearance seq 10 uses) and flag 8192 (stand pull: the tank opens from the seq 17 stand and never walks in).
--
-- The second approach (seq 19) and the group 9 pull (seq 20) go; seq 18 takes their rows. Rows: seq 17 move ->
-- 235.500 54.000 115.791 'pull groups 8 + 9 stand'; seq 18 pull -> 240.164 28.856 115.778, radius 6.000,
-- entries 10471,10470, param 30, flags 8192; unit rows 10471 238.317 30.183, 10470 240.293 27.834,
-- 10470 242.780 32.143, 10471 239.267 25.264 (idx 0-3, role pack).
--
-- Idempotent: keyed by (plan, leg, seq); never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 18 AND `seq` <= 20;
UPDATE `ai_dungeon_step` SET `x` = 235.500, `y` = 54.000, `z` = 115.791,
`comment` = 'pull groups 8 + 9 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 17 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 240.164, `y` = 28.856, `z` = 115.778, `radius` = 6.000,
`entries` = '10471,10470', `param` = 30, `flags` = 8192,
`comment` = 'pull groups 8 + 9 (lane patroller 20300839 + its trio)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 18 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 19 AND `seq` <= 20;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 18, 0, 10471, 238.317, 30.183, 115.717, 'pack', ''),
('scholomance', 0, 18, 1, 10470, 240.293, 27.834, 115.800, 'pack', ''),
('scholomance', 0, 18, 2, 10470, 242.780, 32.143, 115.791, 'pack', ''),
('scholomance', 0, 18, 3, 10471, 239.267, 25.264, 115.805, 'pack', '');
COMMIT;
