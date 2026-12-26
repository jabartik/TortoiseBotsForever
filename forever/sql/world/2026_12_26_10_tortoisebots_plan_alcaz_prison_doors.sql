-- alcaz_prison: map 2994, 4 legs, 91 steps, 36 pull groups, 81 unit rows
-- Alcaz Prison: the leader opens the cell doors and gates on the way (TBF #1319). Was 80 steps, 34 pull groups.
-- A walk or a charge that a shut door refuses does not take the leader up to the door, so each door gets a walk row in
-- front of it. Pull groups 4 and 5 are split: one unit of each stands in a shut cell and gets its own pull row. Leg 1
-- starts at Prison Gate 649552 and walks back through it. The other rows move up. Units stay 81.
-- Door rows (ai_dungeon_leg_need, mode 2): item 0 and pick 0 is a door with no lock, opened by hand. Maximum Security
-- Door 649547 needs item 263992 or Lockpicking 250 (lock 4295).
--
-- NOT PLAYED. Proof to repeat: leg 0 and leg 2 three times each, then one full run.
--
-- All or nothing: one content guard over every step, unit and leg need row of the plan (forever/tools/route_guard.py). A
-- second run, or any other state, changes nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @g_alcaz := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'alcaz_prison') = '80:188343085927';
SET @g_alcaz := @g_alcaz = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit` WHERE `plan` = 'alcaz_prison') = '81:203006600446';
SET @g_alcaz := @g_alcaz = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_leg_need` WHERE `plan` = 'alcaz_prison') = '0:0';
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_26_10_tortoisebots_plan_alcaz_prison_doors.sql', 2994, @g_alcaz = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_alcaz = 0);
SELECT @g_alcaz AS guard_expect_1;

-- the rows move out of the way first (the key is plan, leg, seq)
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 11 AND 27;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 1 AND 12;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 12 AND 31;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 11 AND 27;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 1 AND 12;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 12 AND 31;

-- then to their new numbers
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 111 AND 113;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 114 AND 115;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 95 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 116 AND 121;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 94 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 122 AND 122;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 93 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 123 AND 127;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 101 AND 112;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 98 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 112 AND 115;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 116 AND 131;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 111 AND 113;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 114 AND 115;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 95 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 116 AND 121;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 94 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 122 AND 122;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 93 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` BETWEEN 123 AND 127;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` BETWEEN 101 AND 112;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 98 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 112 AND 115;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 97 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 2 AND `seq` BETWEEN 116 AND 131;

-- changed rows
UPDATE `ai_dungeon_step` SET `x` = -8798.9, `y` = 2996.8, `radius` = 8, `entries` = '255995,255377' WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 14;
UPDATE `ai_dungeon_step` SET `x` = -8769.1, `y` = 2964.6, `radius` = 8 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18;
UPDATE `ai_dungeon_step` SET `radius` = 10 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 25;
UPDATE `ai_dungeon_step` SET `x` = -8763.4, `y` = 2866.5, `z` = 14.5 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 1 AND `seq` = 0;
UPDATE `ai_dungeon_step_unit` SET `seq` = 16, `idx` = 0 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 14 AND `idx` = 3;
UPDATE `ai_dungeon_step_unit` SET `seq` = 20 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 2;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 3;
UPDATE `ai_dungeon_step_unit` SET `idx` = `idx` - 1 WHERE @g_alcaz = 1 AND `plan` = 'alcaz_prison' AND `leg` = 0 AND `seq` = 18 AND `idx` = 4;

-- new rows
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 11, 'move', 0, -8828.6, 2966.2, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650882' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 15, 'move', 0, -8796.7, 2998.1, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650881' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 16, 'pull', 0, -8794.95, 3007.13, 18.69, 5, 0, 0, 0, 0, '255309', 'pull group 4: the one in the cell' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 19, 'move', 0, -8764.9, 2966.1, 18.7, 0, 0, 0, 0, 0, '', 'before Cell Door 650880' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 20, 'pull', 0, -8756.8, 2967.77, 18.69, 5, 0, 0, 0, 0, '255995', 'pull group 5: the one in the cell' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 27, 'move', 0, -8751.2, 2888.1, 14.5, 0, 0, 0, 0, 0, '', 'before Prison Gate 649551' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 0, 29, 'move', 0, -8763.4, 2875.8, 14.5, 0, 0, 0, 0, 0, '', 'before Prison Gate 649552' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 1, 1, 'move', 0, -8763.4, 2875.8, 14.5, 0, 0, 0, 0, 0, '', 'back through Prison Gate 649552' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 12, 'move', 0, -8780, 2932.4, 6.2, 0, 0, 0, 0, 0, '', 'before Maximum Security Door 649547' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 13, 'move', 0, -8802, 2932.4, 6.2, 0, 0, 0, 0, 0, '', 'through Maximum Security Door 649547' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'alcaz_prison', 2, 18, 'move', 0, -8841.7, 2986.7, 6.2, 0, 0, 0, 0, 0, '', 'before Cell Door 652329' FROM DUAL WHERE @g_alcaz = 1;

-- the doors, one row a leg; leg 2 has the door with a lock as well
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 0, 0, 2, 0, 650882, '', ' | doors: 650881, 650880, 649551, 649552', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 1, 0, 2, 0, 649552, '', '', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 2, 0, 2, 0, 652329, '', '', 'opened by hand' FROM DUAL WHERE @g_alcaz = 1;
INSERT INTO `ai_dungeon_leg_need` (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`)
  SELECT 'alcaz_prison', 2, 263992, 2, 250, 649547, 'Maximum Security Door key', '', 'lock 4295' FROM DUAL WHERE @g_alcaz = 1;
COMMIT;
