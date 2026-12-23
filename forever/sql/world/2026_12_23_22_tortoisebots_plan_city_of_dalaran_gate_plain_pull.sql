-- city_of_dalaran: map 2959, 175 steps, 137 unit rows (both unchanged)
-- City of Dalaran: the pull of the Fallen Warriors and necromancers below the city gate (leg 2 seq 20) is a plain pull,
-- core 0.1.43 (TBF #1265). Was a stand pull (flags 8192): from the landing under the stair the party does not see their
-- laps, so it shot once and paused. Now flags 0 and a new comment. One row.
--
-- PLAYED 2 of 2 AS SEGMENTS (this row as a live edit, fresh instance each): steps 10-24 2 of 2 and steps 61-69 2 of 2,
--   0 deaths, 0 wipes, 0 pauses.
--   Level 33 party (warrior tank, priest, mage, rogue, hunter; the hunter beastmastery in the first two tries of
--     steps 10-24, marksmanship in the two of steps 61-69).
--     Settings: core 0.1.43, DungeonRunLosPull = 1, DungeonRunStallGuards = 1, DungeonRunLowKillFirstPct = 35,
--     DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, DungeonRunMaxMinutes = 720, StandPullShotLosAhead = 0,
--     PatrollerShotGate = 0, PatrolGateDirection = 1, the other TortoiseBots.Run keys of the proof set on.
--   Potions drunk per try: mana 7 and 5 (steps 10-24), 0 and 2 (steps 61-69); healing none.
--   Healer mana reached 0 % once, in the step 10 fight, when later packs joined.
-- NOT PROVEN for a full run, and not the steps outside those two segments.
--
-- All or nothing: one guard over the plan's step and unit counts and every column of the row. A second run, or any other
-- state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @dal_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 20 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (330)) < 0.005 AND ABS(`y` - (337)) < 0.005 AND ABS(`z` - (73)) < 0.005 AND ABS(`radius` - (18)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `timeout_s` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL AND `flags` = 8192 AND `entries` = '255069,269134' AND `comment` = 'Wait for the Fallen Warriors and necromancers below the city gate');
SET @dal_old := @dal_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'city_of_dalaran') = 175
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'city_of_dalaran') = 137;
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'Fallen Warriors and necromancers below the city gate - plain pull, the landing does not see their laps'
  WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 20 AND @dal_old = 1;
COMMIT;
