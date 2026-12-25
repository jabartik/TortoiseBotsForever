-- dire_maul_west: map 429, 6 legs, 467 steps, 89 pull groups, 239 unit rows
-- Dire Maul West route as it passed a full run on 25 December 2026: 467 of 467 steps, 0 deaths, 0 wipes, 0 pauses, 0 helps.
-- Two changes to the committed rows. Leg 3 seq 49 (the west hall pack): the Eldreth Spectre 11473 that patrols through the
-- stand is a patrol unit of the row, the pull waits for it, and the party rests to 95 % mana first. Leg 0 seq 74 and 77: the
-- loop Spectres 11473 leave the standing packs' entries.
-- Guard: the committed plan (467 steps, 89 pulls, 238 unit rows) with these three rows and the three units of seq 49 as
-- committed. A second apply changes nothing; only this plan is touched.

START TRANSACTION;
SET @g_dmwroute := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west');
SET @g_dmwroute := @g_dmwroute = 467
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west') = 238
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `kind` = 'pull') = 89
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 74
       AND `kind` = 'pull' AND `entry` = 0
       AND ABS(`x` - (-91.99)) < 0.005 AND ABS(`y` - (469.83)) < 0.005 AND ABS(`z` - (-4.4)) < 0.005
       AND ABS(`radius` - (23)) < 0.005
       AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
       AND `entries` = '11475,11472,11471,11473'
       AND `comment` = 'pull group 13') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 77
       AND `kind` = 'pull' AND `entry` = 0
       AND ABS(`x` - (-83.76)) < 0.005 AND ABS(`y` - (521.43)) < 0.005 AND ABS(`z` - (-4.4)) < 0.005
       AND ABS(`radius` - (19)) < 0.005
       AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
       AND `entries` = '11471,11472,11475,11473'
       AND `comment` = 'pull group 14') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49
       AND `kind` = 'pull' AND `entry` = 0
       AND ABS(`x` - (-13.58)) < 0.005 AND ABS(`y` - (549.78)) < 0.005 AND ABS(`z` - (-4.4)) < 0.005
       AND ABS(`radius` - (17.5)) < 0.005
       AND `item` = 0 AND `param` = 25 AND `door` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '11471,11472'
       AND `patrol_wait_s` IS NULL
       AND `patrol_clear_yd` IS NULL AND `rest_mana_pct` IS NULL
       AND `comment` =
       'the west hall pack, stand pull from W, the old leg 2 row walked past it at 13.8 yd (dmw-eldreth-1222)') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49) = 3
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49 AND `idx` = 0
       AND `entry` = 11472 AND ABS(`x` - (-13.326)) < 0.005 AND ABS(`y` - (548.144)) < 0.005 AND ABS(`z` - (-4.395)) < 0.005
       AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49 AND `idx` = 1
       AND `entry` = 11472 AND ABS(`x` - (-13.394)) < 0.005 AND ABS(`y` - (539.4)) < 0.005 AND ABS(`z` - (-4.395)) < 0.005
       AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49 AND `idx` = 2
       AND `entry` = 11471 AND ABS(`x` - (-14.018)) < 0.005 AND ABS(`y` - (561.8)) < 0.005 AND ABS(`z` - (-4.395)) < 0.005
       AND `role` = 'pack') = 1;
SELECT @g_dmwroute AS guard_expect_1;
UPDATE `ai_dungeon_step` SET `entries` = '11475,11472,11471' WHERE @g_dmwroute = 1 AND `plan` = 'dire_maul_west'
       AND `leg` = 0 AND `seq` = 74;
UPDATE `ai_dungeon_step` SET `entries` = '11471,11472,11475' WHERE @g_dmwroute = 1 AND `plan` = 'dire_maul_west'
       AND `leg` = 0 AND `seq` = 77;
UPDATE `ai_dungeon_step` SET `rest_mana_pct` = 95, `patrol_clear_yd` = 50, `patrol_wait_s` = 360 WHERE @g_dmwroute = 1
       AND `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49;
INSERT INTO `ai_dungeon_step_unit` (`plan`,`leg`,`seq`,`idx`,`entry`,`x`,`y`,`z`,`role`,`comment`)
       SELECT 'dire_maul_west', 3, 49, 3, 11473, -70.3, 532.1, -4.4, 'patrol', 'Eldreth Spectre patrol, spawn 20300218'
       FROM DUAL WHERE @g_dmwroute = 1;
COMMIT;
