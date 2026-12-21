-- City of Dalaran (TBF #1265), the live fix of run dal-full7-1221-0010 (step 35, PROVED LIVE: the full run reached the plan
-- end with all 8 bosses dead, 0 deaths, 0 wipes). Never edit once applied; add a newer migration.
--  1. Leg 1 seq 19 (the first Circle stand pull, step 35): the Mindless Horror 255068 cannot be shot from the stand 230.25
--     186.5 (it wandered 24.8 yd out, 2.5 yd off its spawn); the pull's entries drop 255068 and its unit row (seq 19 idx 5)
--     is removed. The second stand pull (leg 1 seq 22) keeps 255068 and all six unit rows. One guarded UPDATE of entries and
--     one unit-row DELETE; no step moves.
-- 175 steps, 138 -> 137 unit rows.
-- city_of_dalaran: map 2959, 8 legs, 175 steps, 34 pull groups, 137 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `entries` = '255066,255072,269134'
  WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 19 AND `kind` = 'pull'
    AND `flags` = 83894272 AND `entries` = '255066,255068,255072,269134';
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 19 AND `idx` = 5;
COMMIT;
