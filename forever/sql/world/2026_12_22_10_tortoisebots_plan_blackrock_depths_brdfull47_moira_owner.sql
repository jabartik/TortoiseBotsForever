-- blackrock_depths: map 230, 10 legs, 973 steps, 258 pull groups, 970 unit rows
-- Blackrock Depths leg 9 seq 17: an owner row for Princess Moira 8929 (pull, radius 35, one unit row), appended after the
-- Emperor's boss row (seq 16, the last row of leg 9). No seq shifts: every other row and every other leg stays as it was.
-- WHY (scout brdscout900-1222-1049): Moira joined group 4's fight (seq 10), went home, the run held the step on her and
-- pulled again into the throne room: wipe. A fight record takes any engaged unit within 40 yd of its row unless a LATER
-- pull, boss or hold row lists its entry within that row's radius (LaterStepOwnsEngagedUnit); no row named 8929. This row
-- is that owner, so group 4 neither holds nor re-pulls for her. She is still fought if she attacks. The Emperor row is
-- unchanged: Moira's script turns her friendly when he dies, so seq 17 ends 'is friendly to this party: left alone'
-- (the quest The Royal Rescue keeps its NPC alive); dead, the row finds nothing to pull. Point = the seq 15 approach
-- point (on the mesh, sight to her spawn 14.2 yd); radius 35 covers her spawn 1384.64 -831.486 -87.59.
-- WORKED LIVE ONCE on 2026-12-22 (run brd-full47-1222-0709, run 6 from step 940 with the party helped before: both
-- braziers lit by hand): steps 944-953 'plan done', the Emperor 9019 and Moira died in one fight, 0 deaths, 0 wipes,
-- 0 pauses; the known Moira chase did not happen (one sample).
-- Counts: 972 -> 973 steps, 257 -> 258 pull groups, 969 -> 970 unit rows. A second run changes 0 rows.
-- Never edit once applied.
-- Guard: the rows are written only when leg 9 is the 17 committed rows (seq 0-16) with the group 4 pull at seq 10 and
-- the Emperor at seq 16 (@brdmoira_old = 1). On a repeat run seq 17 exists (@brdmoira_had17 = 1) and nothing changes. If
-- leg 9 is neither (a changed row, seq 17 absent), the two deletes at the end take the new rows out again.
START TRANSACTION;
SET @brdmoira_had17 := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 9 AND `seq` = 17);
SET @brdmoira_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 9 AND `seq` = 10 AND `kind` = 'pull' AND `entries` = '8899,8915,8904');
SET @brdmoira_old := @brdmoira_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 9) = 17
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 9 AND `seq` = 16 AND `kind` = 'boss' AND `entry` = 9019) = 1;
INSERT IGNORE INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`) VALUES
('blackrock_depths', 9, 17, 'pull', 0, 1380.33, -818.66, -91.8, 35, 0, 0, 0, 0, 0, '8929', 'owns Moira so group 4 never holds for her', 0, 0, 0, 0);
INSERT IGNORE INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('blackrock_depths', 9, 17, 0, 8929, 1384.64, -831.486, -87.589, 'pack', '');
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 9 AND `seq` = 17 AND @brdmoira_had17 = 0 AND @brdmoira_old = 0;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 9 AND `seq` = 17 AND @brdmoira_had17 = 0 AND @brdmoira_old = 0;
COMMIT;
