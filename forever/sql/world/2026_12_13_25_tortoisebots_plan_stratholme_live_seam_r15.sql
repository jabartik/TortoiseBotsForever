-- Stratholme (live side) leg 0 after the strat-r14a-1756 run (level 60, 0 deaths, 0 wipes, 3 pauses and 3 resumes): the hall's
-- middle-pair approach and rest stood on the east-mouth floor seam, where a member fell through the floor in this run and in the
-- strat-r13a-1344 run, and group 29's stand pull had no line of sight to its pack.
-- Step 175 (gather): a member was 47.9 yd from the lead bot at 3649.9 -3107.0 84.5, some 50 yd below the party. The strat-r13a-1344
-- run lost a member at 3648.6 -3104.4 106.5, 2.9 yd away. Both spots sit 2.2 and 3.9 yd from 3652 -3106.4 134.14, the corner just
-- inside the hall's east mouth that the (0,172) approach and the (0,174) rest used; the rows at 3655.5 -3103.5 (6.6 yd off) never
-- lost anyone, so the approach and the rest move to the group 24 stand 3646 -3114 (8.0 yd off the first spot).
-- Step 203 (stand pull of group 29 at 3513.09 -3066.707): the stand 3543 -3070 has no line of sight to 10424, whose first point in
-- sight is 24.0 yd off the stand, over the 8.0 yd walk a stand allows; the pull becomes a plain pull (DungeonRunLosPull brings the
-- casters), as group 39's pull already is.
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values; never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 3646.000, `y` = -3114.000, `z` = 134.940, `comment` = 'approach to the middle pair (plain pull), inside the hall at the group 24 stand: off the east-mouth floor seam near 3649.5 -3106 (strat-r13a and strat-r14a: a member fell through there)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 172 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 3646.000, `y` = -3114.000, `z` = 134.940, `comment` = 'rest to the full lines before the pull, at the group 24 stand (off the east-mouth floor seam, strat-r14a step 175)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND `kind` = 'rest';
UPDATE `ai_dungeon_step` SET `comment` = 'approach to group 29 (plain pull)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 203 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'pull group 29: a plain pull (the 3543 -3070 stand has no line of sight, first sight 24 yd off it, strat-r14a step 203; DungeonRunLosPull brings the casters)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 204 AND `kind` = 'pull';
COMMIT;
