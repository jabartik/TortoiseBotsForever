-- ruins_of_lordaeron: map 2999, 5 legs, 183 steps, 141 pull groups, 259 unit rows
-- Ruins of Lordaeron: two pulls of leg 2 wait out the patrol's whole lap, core 0.1.43 (TBF #1265). Leg 2 seq 34 and 36
-- (steps 104 and 106) get patrol_wait_s 180 (was NULL, the ordinary 60 s): the Necromancer and the Soldier walk lanes of
-- about 200 yd, a lap of about 80 s. No count changes.
--
-- PLAYED 3 of 3 AS A SEGMENT, steps 100-109 (these rows as live edits, fresh instance each): 0 deaths, 0 wipes, 0 pauses.
--   Level 60 party (warrior tank, priest, mage, rogue, marksmanship hunter).
--     Settings: core 0.1.43, DungeonRunLosPull = 1, DungeonRunStallGuards = 1, DungeonRunLowKillFirstPct = 35,
--     DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, DungeonRunMaxMinutes = 720, StandPullShotLosAhead = 0,
--     PatrollerShotGate = 0, PatrolGateDirection = 1, the other TortoiseBots.Run keys of the proof set on.
--     DeferredOpenAnyStep = 1.
--   Potions drunk per try: mana 1, 1 and 1 (priest); healing none. Healer mana down to 17 % once.
-- NOT PROVEN for a full run, and not the steps outside 100-109.
--
-- All or nothing: one guard over every column of every step and unit row this file changes or moves, and over the plan's and
-- the legs' counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @ruins_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 34 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1467.52)) < 0.005 AND ABS(`y` - (384.4)) < 0.005 AND ABS(`z` - (61.75)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '255964' AND `comment` = 'pull group 25' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @ruins_old := @ruins_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 36 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (1510.94)) < 0.005 AND ABS(`y` - (403.52)) < 0.005 AND ABS(`z` - (61.59)) < 0.005 AND ABS(`radius` - (10)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '250626' AND `comment` = 'pull group 27' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 34 AND `idx` = 0 AND `entry` = 255964 AND ABS(`x` - (1467.517)) < 0.005 AND ABS(`y` - (384.403)) < 0.005 AND ABS(`z` - (61.752)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 36 AND `idx` = 0 AND `entry` = 250626 AND ABS(`x` - (1510.939)) < 0.005 AND ABS(`y` - (403.524)) < 0.005 AND ABS(`z` - (61.59)) < 0.005 AND `role` = 'pack' AND `comment` = '') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'ruins_of_lordaeron') = 183
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2) = 75
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'ruins_of_lordaeron') = 259
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2) = 102;
-- leg 2
-- the rows move (the key is plan, leg, seq)
-- changed rows
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 180 WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 34 AND @ruins_old = 1;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 180 WHERE `plan` = 'ruins_of_lordaeron' AND `leg` = 2 AND `seq` = 36 AND @ruins_old = 1;
COMMIT;
