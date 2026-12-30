-- scholomance: map 289, 11 legs, 623 steps, 124 pull groups, 353 unit rows
--
-- The step-10 pull never went out: the r1 step-9 stand (216.9 48.0 124.9) sits 9-10 yd above the lane patrol 20300839's path
-- (803008390), outside plan_clearance's 8 yd dz band, so the patroller and its trio walked past it 20.5 yd 3D and took the party
-- (live run scholo-full2-1852: Neophytes killed at 227 25 / 245 38 / 233 24). The stand moves 2.8 yd along the walked seq 7 -> seq 9
-- line to 214.290 53.520 125.790: 25.8 yd 3D from the lane's nearest node and 25.0-27.8 yd flat from group 4's units.
--
-- Hall cluster 1: groups 21 (10477 at 276.2 150.9), 22 (10469 at 272.4 155.6) and 23 (10498 at 276.7 153.9) stand 3-5 yd apart, so
-- the plain pull of group 21 brought all three and wiped the party. Cluster 2: group 27 (10469 at 213.4 145.9) stands 3.4 yd from
-- group 29's trio, and the Necrofiend patroller 11551 (spawn 20091327, path 800913270 looping 181-220 x 134-165) walks through
-- them. Each cluster is one stand pull from its cleared predecessor's spot; the later approaches and pulls go (seq 47-50, 59-62).
--
-- Idempotent: keyed by (plan, leg, seq, idx); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 214.290, `y` = 53.520, `z` = 125.790,
`comment` = 'pull group 4 stand (off the lane patrol)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 9 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 260.888, `y` = 130.607, `z` = 110.057,
`comment` = 'pull groups 21-23 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 45 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 275.088, `y` = 153.447, `z` = 109.868, `radius` = 5.000,
`entries` = '10477,10469,10498', `param` = 30, `flags` = 8192,
`comment` = 'pull groups 21-23 (stand pull from seq 45)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 46 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 46 AND `seq` <= 50;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 47 AND `seq` <= 50;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 46, 0, 10477, 276.195, 150.866, 109.868, 'pack', ''),
('scholomance', 0, 46, 1, 10469, 272.357, 155.600, 109.865, 'pack', ''),
('scholomance', 0, 46, 2, 10498, 276.712, 153.875, 109.869, 'pack', '');
UPDATE `ai_dungeon_step` SET `x` = 240.000, `y` = 148.000, `z` = 109.690,
`comment` = 'pull groups 27-29 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 57 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 213.266, `y` = 143.690, `z` = 109.723, `radius` = 12.000,
`entries` = '11551,10469,10477', `param` = 30, `flags` = 8192,
`comment` = 'pull groups 27-29 (Necrofiend patroller 20091327 + the trio inside its loop; stand pull from seq 57)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 58 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 58 AND `seq` <= 62;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` >= 59 AND `seq` <= 62;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 58, 0, 11551, 219.244, 134.258, 109.723, 'pack', ''),
('scholomance', 0, 58, 1, 10469, 213.422, 145.911, 109.723, 'pack', ''),
('scholomance', 0, 58, 2, 10477, 210.077, 145.658, 109.817, 'pack', ''),
('scholomance', 0, 58, 3, 10469, 210.321, 148.933, 109.807, 'pack', '');
COMMIT;
