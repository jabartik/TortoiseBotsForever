-- alcaz_prison: map 2994, 4 legs, 80 steps, 34 pull groups, 81 unit rows
-- Alcaz Prison: the firing stand of pull group 3 (leg 0 seq 9) moves 3 yd to -8802.9 2970.0, core 0.1.44 (TBF #1265). From
-- the old stand a pillar hid an Enchantress and the run paused when the first shot took the Jailer alone. One move row.
--
-- PROVEN on core 0.1.44: one full run, 80 of 80 steps, 27.7 minutes, 0 deaths, 0 wipes, 0 pauses (level 55, the 1.0
-- settings). Potions drunk: mana 22 (priest 11, hunter 10, mage 1), healing none.
--
-- All or nothing: one guard over every column of every step and unit row this file changes, over the plan's counts and the
-- changed legs' counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a
-- newer file.
START TRANSACTION;
SET @alcaz_0144 := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 9 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-8800.5)) < 0.005 AND ABS(`y` - (2972)) < 0.005 AND ABS(`z` - (17.4)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'firing stand of group 3' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @alcaz_0144 := @alcaz_0144 = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'alcaz_prison') = 80
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'alcaz_prison' AND `leg` = 0) = 28
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'alcaz_prison') = 81
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'alcaz_prison' AND `leg` = 0) = 34;
UPDATE `ai_dungeon_step` SET `x` = -8802.9, `y` = 2970 WHERE `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 9 AND @alcaz_0144 = 1;
COMMIT;
