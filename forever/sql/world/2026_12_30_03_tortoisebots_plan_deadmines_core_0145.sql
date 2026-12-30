-- deadmines: map 36, 15 legs, 184 steps, 121 pull groups, 176 unit rows
-- The 0.1.45 spawn layout keeps several patrols behind boss doors until the fight is over.
-- Guard the affected legs together so a partial update cannot claim a patrol on both sides of a door.
START TRANSACTION;
SET @g_deadmines_0145 := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`,
  0))), HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'deadmines' AND `leg` IN (0,1,2,3,4,5,6,7,8,9,13)) IN ('149:320384256038');
SET @g_deadmines_0145 := @g_deadmines_0145 = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'deadmines' AND `leg` IN (0,1,2,3,4,5,6,7,8,9,13)) IN ('145:318466351209');
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_30_03_tortoisebots_plan_deadmines_core_0145.sql',
    36, @g_deadmines_0145 = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_deadmines_0145 = 0);
SELECT @g_deadmines_0145 AS guard_expect_1;

-- The two mine patrols cross the early pulls. Keep the first pull on its own lane and cover either pool member.
UPDATE `ai_dungeon_step` SET `x` = -52.47, `y` = -379.37, `z` = 54.58, `entries` = '634,1729'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 2;
UPDATE `ai_dungeon_step` SET `x` = -86.5816, `y` = -376.203, `z` = 57.2615, `entries` = '634,1729'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 11;
UPDATE `ai_dungeon_step` SET `x` = -95, `y` = -400, `z` = 58.2, `radius` = 11
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12;
UPDATE `ai_dungeon_step_unit` SET `entry` = 634, `x` = -56.6421, `y` = -376.924, `z` = 54.2363
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 2 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 0, 2, 1, 1729, -56.6421, -376.924, 54.2363, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `entry` = 634, `x` = -86.5816, `y` = -376.203, `z` = 57.2615
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 11 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 0, 11, 1, 1729, -86.5816, -376.203, 57.2615, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -102.589, `y` = -395.528, `z` = 58.1602
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -102.589, `y` = -395.528, `z` = 58.1602
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 2;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 3;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 4;

-- One patrol crosses the old mine pull. The other two patrols are now beyond the Factory Door.
UPDATE `ai_dungeon_step` SET `entries` = '634,1729,598'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 1 AND `seq` = 2;
UPDATE `ai_dungeon_step` SET `entries` = '598'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 1 AND `seq` = 9;
UPDATE `ai_dungeon_step_unit` SET `x` = -116.775, `y` = -444.119, `z` = 54.7599
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 1 AND `seq` = 2 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 1, 2, 2, 1729, -116.775, -444.119, 54.7599, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 1 AND `seq` = 9 AND `idx` = 2;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 1 AND `seq` = 9 AND `idx` = 3;

-- The old pair at the factory entrance only appears after Sneed. Pull the relocated patrols where their lanes enter.
UPDATE `ai_dungeon_step` SET `entries` = '598,634,1729'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 2 AND `seq` = 5;
UPDATE `ai_dungeon_step` SET `entries` = '598,634,1729'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 2 AND `seq` = 15;
UPDATE `ai_dungeon_step_unit` SET `entry` = 634, `x` = -192.542, `y` = -484.369, `z` = 54.1321, `role` = 'patrol'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 2 AND `seq` = 1 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `entry` = 1729, `x` = -192.542, `y` = -484.369, `z` = 54.1321, `role` = 'patrol'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 2 AND `seq` = 1 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `entry` = 634, `x` = -185.988, `y` = -487.112, `z` = 54.0442
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 2 AND `seq` = 5 AND `idx` = 2;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 2, 5, 3, 1729, -185.988, -487.112, 54.0442, 'patrol', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 2, 15, 3, 634, -222.824, -489.603, 48.5341, 'patrol', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 2, 15, 4, 1729, -222.824, -489.603, 48.5341, 'patrol', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;

-- The Shredder starts above the floor. Its patrol descends to the floor beside the previous pulls.
UPDATE `ai_dungeon_step` SET `x` = -294.85, `y` = -517.71, `z` = 48.96
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 3 AND `seq` = 8;
UPDATE `ai_dungeon_step_unit` SET `x` = -284.024, `y` = -483.88, `z` = 49.9265
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 3 AND `seq` = 3 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `x` = -270.228, `y` = -523.864, `z` = 49.9504
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 3 AND `seq` = 6 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `x` = -309.309, `y` = -508.855, `z` = 57.3001
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 3 AND `seq` = 8 AND `idx` = 0;

-- The door-side patrols have different loops. The last one crosses its old pull point before turning at the Heavy Door.
UPDATE `ai_dungeon_step` SET `x` = -292.016, `y` = -553.296, `z` = 49.4529, `entries` = '4417,4418'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 2;
UPDATE `ai_dungeon_step` SET `radius` = 8, `entries` = '4416,4417,4418'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 3;
UPDATE `ai_dungeon_step` SET `entries` = '4417,4418'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 13;
UPDATE `ai_dungeon_step_unit` SET `x` = -292.016, `y` = -553.296, `z` = 49.4529
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 2 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 4, 2, 1, 4418, -292.016, -553.296, 49.4529, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `entry` = 4417, `x` = -286.735, `y` = -549.687, `z` = 49.4398
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 3 AND `idx` = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 4, 3, 2, 4418, -286.735, -549.687, 49.4398, 'patrol', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -247.105, `y` = -578.548, `z` = 51.1961
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 4 AND `seq` = 13 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 4, 13, 1, 4418, -247.105, -578.548, 51.1961, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;

-- The hall trio only spawns after Gilnid. Its upper-hall waypoint leads to the foundry descent.
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = -209.75, `y` = -553.33, `z` = 51.23, `radius` = 0, `entries` = '',
  `comment` = 'foundry approach'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 5 AND `seq` = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 5 AND `seq` = 1 AND `idx` = 0;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 5 AND `seq` = 1 AND `idx` = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 5 AND `seq` = 1 AND `idx` = 2;

-- The first foundry circle keeps both casters in reach and leaves the later caster on its own pull.
UPDATE `ai_dungeon_step` SET `x` = -203.728, `y` = -589.311, `z` = 20.9768
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 5;
UPDATE `ai_dungeon_step` SET `radius` = 7
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 11;
UPDATE `ai_dungeon_step` SET `x` = -211.214, `y` = -547.436, `z` = 19.3065
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 15;
UPDATE `ai_dungeon_step_unit` SET `x` = -212.866, `y` = -592.364, `z` = 20.9768
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 5 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `x` = -194.589, `y` = -586.258, `z` = 20.9768
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 5 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -231.832, `y` = -558.14, `z` = 19.3065
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 11 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -214.418, `y` = -548.663, `z` = 19.3065
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 15 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `x` = -208.01, `y` = -546.208, `z` = 19.3065
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 15 AND `idx` = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -199.981, `y` = -576.727, `z` = 20.9768
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 17 AND `idx` = 0;

-- The cannon road patrols cross each other. The dock pull intercepts its pirate near the north end of its loop.
UPDATE `ai_dungeon_step` SET `x` = -158.413, `y` = -580.41, `z` = 19.2986, `entries` = '4417,4418'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 7 AND `seq` = 2;
UPDATE `ai_dungeon_step` SET `entries` = '4416,4417,4418'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 8 AND `seq` = 7;
UPDATE `ai_dungeon_step_unit` SET `x` = -158.413, `y` = -580.41, `z` = 19.2986
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 7 AND `seq` = 2 AND `idx` = 0;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 7, 2, 1, 4418, -158.413, -580.41, 19.2986, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `entry` = 4417, `x` = -103.953, `y` = -654.06, `z` = 7.42374
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 8 AND `seq` = 7 AND `idx` = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 8, 7, 2, 4418, -103.953, -654.06, 7.42374, 'pack', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;
UPDATE `ai_dungeon_step_unit` SET `x` = -89.9524, `y` = -719.418, `z` = 8.56835
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 9 AND `seq` = 3 AND `idx` = 0;

-- The captain's patrol returns to the guards' new positions on the upper deck.
UPDATE `ai_dungeon_step` SET `x` = -64.1282, `y` = -832.946, `z` = 41.2341, `entries` = '657,1732'
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 13 AND `seq` = 7;
UPDATE `ai_dungeon_step_unit` SET `x` = -64.1282, `y` = -832.946, `z` = 41.2341
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 13 AND `seq` = 7 AND `idx` = 0;
UPDATE `ai_dungeon_step_unit` SET `x` = -65.7304, `y` = -833.171, `z` = 41.0901
  WHERE @g_deadmines_0145 = 1 AND `plan` = 'deadmines' AND `leg` = 13 AND `seq` = 7 AND `idx` = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'deadmines', 13, 7, 2, 1732, -63.266, -834.741, 41.3167, 'first', ''
  FROM DUAL WHERE @g_deadmines_0145 = 1;

COMMIT;
