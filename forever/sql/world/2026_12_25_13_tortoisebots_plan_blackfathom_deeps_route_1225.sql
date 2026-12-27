-- blackfathom_deeps: map 48, 7 legs, 394 steps, 142 pull groups, 196 unit rows
-- Blackfathom Deeps route as it passed a full run on 25 December 2026 on core 0.1.44: 394 of 394 steps, 0 deaths,
-- 0 wipes, 0 pauses, 0 helps. New to the committed rows: 10 move rows (leg 2 seq 83-92) walk round the pools before the pull
-- at -342,10, which the lead bot had crossed straight through the air; and the two approach rows before the shut Portal of
-- Aku'mai 21117 (leg 5 seq 32 and 33) stop 8-9 yd earlier, so no member's formation place lies past the portal.
-- The guard matches the committed plan rows before applying the route. A second apply changes nothing.

START TRANSACTION;
SET @g_bfdroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'),
  IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'blackfathom_deeps') = '384:833523180983';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackfathom_deeps') = '196:406095616868';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`),
  QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'blackfathom_deeps') = '1:3960437537';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, QUOTE(`name`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg`
  WHERE `plan` = 'blackfathom_deeps') = '7:11470563845';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg_need`
  WHERE `plan` = 'blackfathom_deeps') = '0:0';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `entry`, QUOTE(`name`)), 256))), 0))
  FROM `ai_dungeon_boss`
  WHERE `map` = 48 AND `entry` IN (4829,4830,4831,4832,4887,6243)) = '6:9746401468';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, `anchor`, CAST(FLOOR(`anchor_x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`anchor_y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`anchor_r` * 1000 + 0.5) AS SIGNED), QUOTE(`role`),
  `window_spell`, `aura`, `side`, `seq`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`dx` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`dy` * 1000 + 0.5) AS SIGNED), `slots`, `hold_ms`, `release_anchor`, QUOTE(`window_signal`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_stand`
  WHERE `map` = 48 AND `boss_entry` IN (4829,4830,4831,4832,4887,6243)) = '0:0';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, QUOTE(`kind`), `target_entry`, `spell_id`, `priority`, CAST(FLOOR(`param` * 1000 + 0.5) AS SIGNED),
  QUOTE(`burn_order`), `hp_min`, `hp_max`, `bot_aura`, QUOTE(`tactic_mode`), CAST(FLOOR(`window_s` * 1000 + 0.5) AS SIGNED),
  `cycle_spell`, CAST(FLOOR(`cycle_s` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`spot_x` * 1000 + 0.5) AS SIGNED),
  CAST(FLOOR(`spot_y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`spot_z` * 1000 + 0.5) AS SIGNED), `healers`,
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_tactic`
  WHERE `map` = 48 AND `boss_entry` IN (4829,4830,4831,4832,4887,6243)) = '2:5495798255';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql', 48, @g_bfdroute = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_bfdroute = 0);
SELECT @g_bfdroute AS guard_expect_1;
-- the later rows of leg 2 move down by 10, in two passes so no key is taken twice
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 1000 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 83 AND 999;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 990 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 1083 AND 1999;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 83 AND 999;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 990 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` BETWEEN 1083 AND 1999;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,83,'move',0,-457,104,-55.8,0,0,'','walk round the pools on the mesh (1/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,84,'move',0,-433,100,-55.8,0,0,'','walk round the pools on the mesh (2/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,85,'move',0,-412,114,-55.8,0,0,'','walk round the pools on the mesh (3/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,86,'move',0,-399,138,-55.8,0,0,'','walk round the pools on the mesh (4/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,87,'move',0,-375.5,137.9,-52.0,0,0,'','walk round the pools on the mesh (5/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,88,'move',0,-354.1,113.6,-51.0,0,0,'','walk round the pools on the mesh (6/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,89,'move',0,-350.4,92,-45.1,0,0,'','walk round the pools on the mesh (7/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,90,'move',0,-358.9,64,-57.9,0,0,'','walk round the pools on the mesh (8/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,91,'move',0,-362,44,-57.9,0,0,'','walk round the pools on the mesh (9/10)' FROM DUAL WHERE @g_bfdroute = 1;
INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`param`,`timeout_s`,`entries`,`comment`) SELECT 'blackfathom_deeps',2,92,'move',0,-354,24,-57.8,0,0,'','walk round the pools on the mesh (10/10)' FROM DUAL WHERE @g_bfdroute = 1;
UPDATE `ai_dungeon_step` SET `y` = -190 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 32 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `y` = -189 WHERE @g_bfdroute = 1 AND `plan` = 'blackfathom_deeps' AND `leg` = 5 AND `seq` = 33 AND `kind` = 'move';
COMMIT;
