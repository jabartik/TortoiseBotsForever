-- Stratholme (live side) leg 0: the north trio's and patrol pair's stand moves to probe C3 3655.5 -3103.5 134.3, off the middle pair.
-- strat-r12c-0851 (level 60): from C1 the trio's casters stayed at their spawns and cast, the tank walked 17.9 yd off the stand, and the
-- middle pair joined: 10419/10420 flee for assistance at 0-15 % health (30 yd search) and their spawns stand 24.3/28.7 yd from middle-pair
-- 20054071, so a caster fleeing from its spawn or the west half of the hall brings the pair; the fight has to happen at the east mouth.
-- strat-probe2 C3 (z 135.8): 20054088 los 1 26.7 | 20054077 1 31.4 | 20054139 0 30.5 | L1 1 26.2 | L2 1 23.7 | 20054068 0 31.0 |
-- 20054071 0 32.9 (z+1 also 1/1); 2D 28.2 yd from 20054088, 32.5 from the nearest middle-pair unit row (C1 30.6), 4.9 from
-- CONTROL; 20054139 is out of sight (C1 saw it), so the trio's healer has to walk into the mouth to act.
-- Idempotent: UPDATE by (plan, leg, seq, kind); never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'path to the pull stand' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 164 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 165 AND `kind` = 'rest';
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'pull stand: the north trio and the patrol pair, in sight of 20054088 and the lane''s east end, 32.5 yd off the middle pair (strat-probe2 C3, strat-r12c)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 166 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 168 AND `kind` = 'rest';
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'pull stand: the north trio and the patrol pair, in sight of 20054088 and the lane''s east end, 32.5 yd off the middle pair (strat-probe2 C3, strat-r12c)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 169 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3655.500, `y` = -3103.500, `z` = 134.300, `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 171 AND `kind` = 'rest';
COMMIT;
