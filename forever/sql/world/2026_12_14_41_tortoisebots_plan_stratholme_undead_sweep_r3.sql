-- Stratholme (undead side) after the strat-ud-s1 sweep and the LOS probe (2026-12-14, level 60, LosPull=1): group 13's and group 14's stands
-- move to the probed points; the six candidates around each old stand had no line of sight to the packs.
-- strat-ud-s1, step 16 (group 13 from the 3662 -3540 stand): paused with "stand 3662.0 -3540.0 139.1 has no line of sight to 10381 (24.4 yd): the
--   tank's first point with a line of sight is 14.0 yd off the stand, more than 8.0 yd"; it went out after a resume with 0 deaths, so only the stand was wrong.
-- strat-ud-s1, step 34 (group 14 from the 3668 -3518 stand): paused the same way (its first sight 13.5 yd off the stand); 0 deaths after a resume.
-- The LOS probe put the observer on every candidate and read each target's sight: all six around each old stand bad; around step 16 O1 3656 -3536 sees
--   10381 and 10391 (O3 3650 -3530 sees too, but is 11.2/11.3 yd from the two live patrollers' lanes and 21.8 yd from a citizen), and around step 34
--   C2 3670.2 -3511 and C4 3666.2 -3508 see all three (C2 is 22.0 yd from the nearest unit, 37.4 yd from the nearest citizen, 42.4 yd from group 5).
-- O1 stands 25.3 yd from group 13's nearest unit and 19.1/18.8 yd from the two patrollers' lanes; the row's param 0 is the default 40 yd patrol clear,
--   so the pull still waits while either patroller is within 40 yd of the stand (no probed sight point keeps 25 yd from both lanes).
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values; never edit this file once applied; add a newer migration.
-- stratholme_undead: map 329, 6 legs, 364 steps, 97 pull groups, 313 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3656.000, `y` = -3536.000, `z` = 139.300, `comment` = 'path to the pull stand'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 13 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3656.000, `y` = -3536.000, `z` = 139.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 14 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 3656.000, `y` = -3536.000, `z` = 139.300, `comment` = 'pull stand (probed: sees group 13''s 10381 and 10391; the old 3662 -3540 stand had no sight, strat-ud-s1 step 16)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 15 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3670.200, `y` = -3511.000, `z` = 137.300, `comment` = 'path to the pull stand'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 31 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `x` = 3670.200, `y` = -3511.000, `z` = 137.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 32 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 3670.200, `y` = -3511.000, `z` = 137.300, `comment` = 'pull stand (probed: sees group 14''s 10381, 10382 and 10391; the old 3668 -3518 stand had no sight, strat-ud-s1 step 34)'
WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` = 33 AND `kind` = 'move';
COMMIT;
