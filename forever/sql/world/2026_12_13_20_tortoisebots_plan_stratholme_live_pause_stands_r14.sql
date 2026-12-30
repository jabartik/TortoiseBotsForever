-- Stratholme (live side) leg 0 after the strat-r13a-1344 run (level 60, 0 deaths, 0 wipes, 3 pauses and 3 resumes): three pulls
-- had no stand with line of sight to their packs, so the run paused there. The middle pair and the west pair pull plain
-- (DungeonRunLosPull brings the casters) and group 30 pulls plain too.
-- Step 172 (the hall middle pair, seq 173): strat-probe3 read los 0 to all four units from the old stand and from every candidate
-- M1-M5, so no stand sees the pair; (0,173) is a plain pull now and DungeonRunLosPull brings the casters to it.
-- Step 179 (the west pair, seq 180): the old stand 3620.174 -3079.261 saw neither 20054067 nor 20054115 (los 0, probe CONTROL);
-- no probed stand is kept (probe W2 3606 -3084 136.1 sat 6.9 yd from patrol lane 800540830), so (0,180) is a plain pull and the
-- walk, rest and stand rows 177-179 stay as they were.
-- Step 207/208 (group 30, seq 208): strat-r11p probed 0 of 42 points 22-28 yd off it (and more than 25 yd from group 39) with
-- sight; only the tank's opener 3500.9 -3085.4 sees it, at 7.5-9.1 yd, so (0,208) is a plain pull.
-- Idempotent: UPDATE by (plan, leg, seq, kind); never edit this file once applied; add a newer migration.
-- stratholme_live: map 329, 3 legs, 255 steps, 59 pull groups, 221 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `comment` = 'approach to the middle pair (plain pull)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 172 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'pull the hall middle pair: a plain pull (no stand in the hall sees all four units, strat-probe3 0 of 5; strat-r13a; DungeonRunLosPull brings the casters)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 173 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'pull the west pair: a plain pull (the old stand saw neither unit, strat-r13a; DungeonRunLosPull brings the casters)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 180 AND `kind` = 'pull';
UPDATE `ai_dungeon_step` SET `comment` = 'approach to group 30 (plain pull)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 207 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'pull group 30: a plain pull (an alcove no stand 22-28 yd away sees, strat-r11p 0 of 42; the tank opens at 3500.9 -3085.4)' WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 208 AND `kind` = 'pull';
COMMIT;
