-- kroldok_stronghold: map 3039, 134 steps, 146 unit rows (both unchanged)
-- Krol'dok Stronghold: Overlord Mugg's two Centurions die first and the party rests full before the last two pulls,
-- core 0.1.43 (TBF #1265). Mugg and the Centurions hit 7-8 times harder on this core; the party split its damage and
-- wiped. Three rows: the plan row (kill_first '' -> '257885', the Twilight Centurion) and leg 5 seq 3 and 4 (steps 131
-- and 132: rest_hp_pct 90, rest_mana_pct 95). kill_first acts on every Centurion pack of the plan. No step moves.
--
-- PLAYED 3 of 3 AS A SEGMENT, steps 128-133 (these rows as live edits, fresh instance each): 0 deaths, 0 wipes,
--   0 pauses.
--   Level 45 party (warrior tank, priest, mage, rogue, marksmanship hunter).
--     Settings: core 0.1.43, DungeonRunLosPull = 1, DungeonRunStallGuards = 1, DungeonRunLowKillFirstPct = 35,
--     DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, DungeonRunMaxMinutes = 720, StandPullShotLosAhead = 0,
--     PatrollerShotGate = 0, PatrolGateDirection = 1, the other TortoiseBots.Run keys of the proof set on.
--   Potions drunk per try: mana 6, 5 and 7; healing 0, 1 and 1.
--   THIN MARGIN: healer mana fell to 0-15 % in the Mugg fight, and the party's lowest health was 7 % once.
-- NOT PROVEN for a full run, and not the steps before 128 with the new kill_first.
--
-- All or nothing: one guard over the plan's step and unit counts, every column of the plan row and every column of the two
-- step rows. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @krol_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'kroldok_stronghold' AND `leg` = 5 AND `seq` = 3 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-6886.94)) < 0.005 AND ABS(`y` - (-4573.61)) < 0.005 AND ABS(`z` - (241.79)) < 0.005 AND ABS(`radius` - (15.4)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `timeout_s` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL AND `flags` = 0 AND `entries` = '257885,257888' AND `comment` = 'pull group 3');
SET @krol_old := @krol_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'kroldok_stronghold' AND `leg` = 5 AND `seq` = 4 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-6826.6)) < 0.005 AND ABS(`y` - (-4582.67)) < 0.005 AND ABS(`z` - (241.31)) < 0.005 AND ABS(`radius` - (15.6)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `timeout_s` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL AND `flags` = 0 AND `entries` = '257885' AND `comment` = 'pull group 4') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'kroldok_stronghold') = 134
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'kroldok_stronghold') = 146;
SET @krol_old := @krol_old = 1 AND (SELECT COUNT(*) FROM `ai_dungeon_plan` WHERE `plan` = 'kroldok_stronghold' AND `map` = 3039 AND `cc_priority` = '' AND `cc_always` = '' AND `kill_first` = '' AND `cc_never` = '' AND `interrupt_spells` = '' AND `source` = 'forever-agent 4dcc4fbba dungeons/kroldok_stronghold.json' AND `comment` = 'plan v1, draft (not live-checked)') = 1;
UPDATE `ai_dungeon_plan` SET `kill_first` = '257885'
  WHERE `plan` = 'kroldok_stronghold' AND `kill_first` = '' AND @krol_old = 1;
UPDATE `ai_dungeon_step` SET `rest_hp_pct` = 90, `rest_mana_pct` = 95
  WHERE `plan` = 'kroldok_stronghold' AND `leg` = 5 AND `seq` IN (3, 4) AND @krol_old = 1;
COMMIT;
