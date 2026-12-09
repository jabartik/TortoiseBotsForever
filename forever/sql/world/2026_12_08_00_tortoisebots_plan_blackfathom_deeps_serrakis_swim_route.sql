-- blackfathom_deeps: map 48, 7 legs, 373 steps, 148 pull groups, 205 unit rows, 18 route rows
--
-- Old Serra'kis (TBF #975, the BFD live checks bfd-975..977 and the survey bfd-diag-300c): the boss stands in water 18.8 yd deep
-- (boss row leg 4 seq 35, -746.7 -169.4 -50.6) and there is no dry or shallow stand within 40 yd of him. The plan reached his row
-- from step 299 in the NORTH pool (-709.9 0.0), whose water ends at y -100: a solid band (y -100 to -110) lies between it and the
-- boss, and a second band (y -125 to -140, x -780 to -690) lies between the MID pool (plan row leg 4 seq 0/1, -726.5 -118.3) and
-- him, so no straight swim and no navmesh hop from the north reaches him (every live run paused 'not reachable from this floor').
-- The one open-water route found by the survey (a swum point every 7-16 yd, line of sight from each to the next) starts in the mid
-- pool at -737.4 -116.3 (where the live runs' own swum move of step 274 stood), runs WEST around the rock at x -788 and the dry band, comes back east
-- through a ridge opening at x -790..-782, y -140..-156 (passable only deep: the two points there are at z -36) and ends at
-- -752.0 -164.0, 7.6 yd from the boss. About 175 yd of swimming.
--
-- Before the boss row this migration inserts, as leg 4 seq 35..52 (the boss row moves to seq 53, its unit rows with it; steps 300..317, the boss is step 318 of 373):
--   seq 35..37  three dry ledge rows back to the mid pool: -707.733 -35.2, -716.8 -90.933 and -725.333 -106.667 (z -29.831), the
--               same points as leg 4 seq 6, 5 and 4 that the party walked north by, in reverse (the ledge crosses the solid band);
--   seq 38..52  the swim route, 14 points of the survey plus one: every row is a move carrying the deep-water flag 524288, z -33
--               (the water surface is -31.8) except the two at the ridge opening, z -36; the survey's 8 -> 9 hop is 17.1 yd, so
--               one point is added half way (-801 -138, z -36, on the surveyed line of sight at that depth): no hop is over 16 yd.
-- The boss row keeps its flag (524288, TBF #970) and its pull goes out from the last route point in the water. The rows after the
-- boss (leg 5) are unchanged and renumber by one step each; steps are counted in plan order, not by seq.
--
-- The run must reach the ledge rows with the packs of leg 4 seq 2 and 3 (-721.2 -105.6, -739.1 -106.4) cleared, as the plan's own
-- order does (they are steps 267 and 268): a start at step 299 with those packs alive walks the way back past them.
-- Idempotent: the boss row (and its unit rows) move only while they stand at seq 35, the inserted rows are deleted and written again.
-- Never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step_unit` SET `seq` = 53 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 35;
UPDATE `ai_dungeon_step` SET `seq` = 53 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 35 AND `kind` = 'boss';
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` >= 35 AND `seq` < 53;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('blackfathom_deeps', 4, 35, 'move', 0, -707.733, -35.200, -29.831, 0, 0, 0, 0, 0, '', 'back to the mid pool along the ledge rows the party came up by (leg 4 seq 6)'),
('blackfathom_deeps', 4, 36, 'move', 0, -716.800, -90.933, -29.831, 0, 0, 0, 0, 0, '', 'back to the mid pool along the ledge rows the party came up by (leg 4 seq 5)'),
('blackfathom_deeps', 4, 37, 'move', 0, -725.333, -106.667, -29.831, 0, 0, 0, 0, 0, '', 'back to the mid pool along the ledge rows the party came up by (leg 4 seq 4)'),
('blackfathom_deeps', 4, 38, 'move', 0, -737.400, -116.300, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 1'),
('blackfathom_deeps', 4, 39, 'move', 0, -750.000, -113.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 2'),
('blackfathom_deeps', 4, 40, 'move', 0, -764.000, -110.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 3'),
('blackfathom_deeps', 4, 41, 'move', 0, -776.000, -108.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 4'),
('blackfathom_deeps', 4, 42, 'move', 0, -788.000, -98.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 5'),
('blackfathom_deeps', 4, 43, 'move', 0, -800.000, -104.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 6'),
('blackfathom_deeps', 4, 44, 'move', 0, -803.000, -118.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 7'),
('blackfathom_deeps', 4, 45, 'move', 0, -804.000, -130.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 8'),
('blackfathom_deeps', 4, 46, 'move', 0, -801.000, -138.000, -36.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 8b (added: the half of the 17 yd hop between 8 and 9)'),
('blackfathom_deeps', 4, 47, 'move', 0, -798.000, -146.000, -36.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 9'),
('blackfathom_deeps', 4, 48, 'move', 0, -785.000, -152.000, -36.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 10'),
('blackfathom_deeps', 4, 49, 'move', 0, -778.000, -150.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 11'),
('blackfathom_deeps', 4, 50, 'move', 0, -771.000, -152.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 12'),
('blackfathom_deeps', 4, 51, 'move', 0, -760.000, -156.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 13'),
('blackfathom_deeps', 4, 52, 'move', 0, -752.000, -164.000, -33.000, 0, 0, 0, 524288, 0, '', 'swim route to Old Serra''kis 14');
COMMIT;
