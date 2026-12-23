-- lower_blackrock_spire: map 229, 8 legs, 422 steps, 111 pull groups, 335 unit rows
-- Lower Blackrock Spire past Highlord Omokk and the party's way down to the pit (TBF #1265). Never edit once applied.
--  Leg 0 seq 87-99 (the ledge pack pull, the five scorpid ramp pulls, the three balcony pulls, the walk back and the boss)
--  become seven rows:
--   87 rest at the hall point (the ledge pull brought in Omokk and wiped the party; the pack is not needed for the way),
--   88 rest and fight point, 89 stand (moved 1 yd east so it sees both adds), 90 stand pull of the two adds (Omokk joins),
--   91 boss Omokk, 92 full rest, 93 portal row: brings the bot party to the pit stairs (no walkable way down).
--  PASSED LIVE ONCE (rows 82-92, lbrsomokk-1223 try 2: 0 deaths, party min 54 %).
--  NOT PROVEN from row 93 on: the portal row has not run live, and the pit and camp rows after it (spec pulls A-E, the
--  second leg's moved stands) are not in this file.
-- Every delete and insert carries the guard, so a box whose rows differ is left as it is (no duplicate key).
-- Counts: 428 -> 422 steps, 119 -> 111 pull groups, 364 -> 335 unit rows. A second run leaves the same rows.
START TRANSACTION;
SET @lbrsbring_old := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 87 AND `kind` = 'pull' AND `entries` = '9201,9218,9198,9200');
SET @lbrsbring_old := @lbrsbring_old = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0) = 100
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 99 AND `kind` = 'boss' AND `entry` = 9196) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` BETWEEN 88 AND 92 AND `kind` = 'pull' AND `entries` = '9701') = 5;
SET @lbrsbring_new := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` = 93 AND `kind` = 'portal' AND `flags` = 268435456);
SET @lbrsbring_new := @lbrsbring_new = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0) = 94;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` >= 87 AND @lbrsbring_old = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` >= 87 AND @lbrsbring_new = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` >= 87 AND @lbrsbring_old = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 0 AND `seq` >= 87 AND @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 87, 'rest', 0, -20, -352, 31.85, 0, 0, 0, 0, 1048576, 0, '', 'ledge pull taken out, it brought in Omokk', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 88, 'rest', 0, -20, -352, 31.85, 0, 0, 0, 0, 1048576, 0, '', 'full rest and fight point for the Omokk adds', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 89, 'move', 0, -22, -328, 31.7, 0, 0, 0, 0, 0, 0, '', 'stand: sees both adds at 24 yd, Omokk at 28 yd', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 90, 'pull', 0, -22.955, -304.26, 31.8, 6, 0, 30, 0, 67117056, 0, '9198,9201', 'the two Omokk adds, he joins, fought back at seq 88', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 91, 'boss', 9196, -22.652, -299.75, 31.702, 12, 0, 0, 0, 0, 0, '', 'boss', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 92, 'rest', 0, -20, -352, 31.85, 0, 0, 0, 0, 1048576, 0, '', 'full rest after Omokk', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'lower_blackrock_spire', 0, 93, 'portal', 0, 57, -530, -4.3, 8, 0, 0, 0, 268435456, 0, '', 'bring the bot party to the pit stairs, NOT PROVEN', 0, 0, 0, 0 FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'lower_blackrock_spire', 0, 90, 0, 9198, -26.74, -304.02, 31.8, 'pack', '' FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'lower_blackrock_spire', 0, 90, 1, 9201, -19.17, -304.5, 31.8, 'pack', '' FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'lower_blackrock_spire', 0, 91, 0, 9196, -22.652, -299.75, 31.702, 'boss', '' FROM DUAL WHERE @lbrsbring_old = 1 OR @lbrsbring_new = 1;
COMMIT;
