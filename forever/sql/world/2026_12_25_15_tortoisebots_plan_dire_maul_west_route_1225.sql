-- dire_maul_west: map 429, 6 legs, 467 steps, 89 pull groups, 239 unit rows
-- Dire Maul West route as it passed a full run on 25 December 2026: 467 of 467 steps, 0 deaths, 0 wipes, 0 pauses, 0 helps.
-- Two changes to the committed rows. Leg 3 seq 49 (the west hall pack): the Eldreth Spectre 11473 that patrols through the
-- stand is a patrol unit of the row, the pull waits for it, and the party rests to 95 % mana first. Leg 0 seq 74 and 77: the
-- loop Spectres 11473 leave the standing packs' entries.
-- Guard (forever/tools/route_guard.py): every step and unit row of the plan holds what the earlier files leave. A plan
-- with changed rows is left alone and the skip is recorded. A second apply changes nothing.

START TRANSACTION;
SET @g_dmwroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west') = '467:1019444783670';
SET @g_dmwroute := @g_dmwroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west') = '238:504811559063';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_25_15_tortoisebots_plan_dire_maul_west_route_1225.sql', 429, @g_dmwroute = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_dmwroute = 0);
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
