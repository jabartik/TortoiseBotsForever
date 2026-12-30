-- Stratholme (live side) leg 0 after the strat-full1-2149 run (level 60, the first full run from the entrance, 7 pauses and 2 wipes):
-- the east skeleton's stand pull paused because its stand has no line of sight to the skeleton, and the clean fight after the resume
-- opened from a point off the stand instead.
-- Step 118 (the lone 10391 at 3698.470 -3197.320, global step 118): the stand (0,117) at 3688.0 -3221.0 127.474 has no line of
-- sight to the skeleton 22.7 yd away; the tank's first point in sight is 26.0 yd off the stand, over the 8.0 yd walk a stand allows.
-- After the resume the tank opened from 3686.2 -3202.7 (18.4 yd off the stand) and the fight was clean: engaged 10391 0% victim,
-- party min 96%, kills 1. The pull becomes a plain pull (DungeonRunLosPull brings the casters), as the middle pair, the west pair,
-- group 29 and group 30 already are; the approach, rest and stand rows 115-117 keep their points, comments and flags.
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values; never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `comment` = 'approach to the east skeleton 3698 (plain pull)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 117 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'camp east skeleton 3698: a plain pull (the 3688 -3221 stand has no line of sight, first sight 26 yd off it, strat-full1-2149 step 118; the tank opened clean from 3686.2 -3202.7)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 118 AND `kind` = 'pull';
COMMIT;
