-- scholomance: map 289, 11 legs, 625 steps, 125 pull groups, 363 unit rows
--
-- Live run scholo-seg0c-1807 (level 60, AutoCc=0 StandPullPreCc=0 StallGuards=1): step 12 (leg 0 seq 18) pulled groups 8 + 9
-- from the seq 17 stand; the tank hold lifted after 8 s and group 10 (10471 20048841 at 230.720 19.919, 10470 20048848 at
-- 229.563 17.813, 13 yd from group 9 and inside the 20 yd wake ring) joined as one wake group. The fight ran west into the
-- leg 3 packs nobody pulls yet and three Spectral Researchers 10499 killed the party at x 178-204 (WIPE, back-off pause).
-- The seq 18 row now pulls all three groups from their centroid (radius 11), their two unit rows move to seq 18 (idx 4-5),
-- and seq 23 becomes a bare move to the seq 22 point; no step is added or dropped.
--
-- Idempotent: keyed by (plan, leg, seq, idx); the inserts are preceded by a delete of the same keys; never edit this file
-- once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 236.823, `y` = 25.526, `z` = 115.786, `radius` = 11.000,
`comment` = 'pull groups 8 + 9 + 10 (lane patroller 20300839, its trio and group 10: one wake group, 13 yd apart; scholo-seg0c-1807)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 18 AND `kind` = 'pull';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 18 AND `idx` >= 4;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('scholomance', 0, 18, 4, 10471, 230.720, 19.919, 115.809, 'pack', ''),
('scholomance', 0, 18, 5, 10470, 229.563, 17.813, 115.808, 'pack', '');
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 23;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `entry` = 0, `x` = 231.200, `y` = 43.200, `z` = 115.756, `radius` = 0,
`param` = 0, `flags` = 0, `entries` = '',
`comment` = 'group 10 is pulled with groups 8 + 9 at seq 18 (scholo-seg0c-1807)'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 23 AND `kind` = 'pull';
COMMIT;
