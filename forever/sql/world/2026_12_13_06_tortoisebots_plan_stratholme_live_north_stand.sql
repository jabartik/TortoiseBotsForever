-- Stratholme (live side) leg 0: the north trio's stand moves into its sight (strat-r12a, strat-probe2 C1, 3653.5 -3104.5 134.3).
-- strat-r12a-0224 stopped at its GM line-of-sight pre-check: from the r12 stand 3659 -3100 (rows 164-171) unit 20054088 (10419, 3646.46
-- -3076.75) had los=0 at 24.9 yd while the lane point 3643.9 -3078.4 had los=1; the east mouth's north corner (about x 3652 y -3088) hides
-- the trio's east units. At C1 the probe read 20054088 los=1 27.1 | 20054077 los=0 31.4 | 20054139 los=1 30.9 | L1 los=1 26.3 | L2 los=1
-- 23.9; 2D the stand is 28.6 yd from 20054088, 30.6 from the nearest middle-pair unit, 24.4 from lane 800540810 and 29.5 from lane 800540530.
-- Idempotent: UPDATE by (plan, leg, seq, kind); never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'path to the pull stand' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 164 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 165 AND `kind` = 'rest';
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'pull stand: the north trio and the patrol pair, in sight of 20054088 and the lane''s east end (strat-probe2 C1)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 166 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 168 AND `kind` = 'rest';
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'pull stand: the north trio and the patrol pair, in sight of 20054088 and the lane''s east end (strat-probe2 C1)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 169 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3653.500, `y` = -3104.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 171 AND `kind` = 'rest';
COMMIT;
