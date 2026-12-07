-- zulfarrak: leg 9 (Gahz'rilla) and the first chest of leg 11, from the first live run (TBF #928, forever-test1 2026-12-06).
--
-- Leg 9 (gahzrilla): the 27 rows that walked a 270 yd route from (1718.4 1431.2) down to the gong are out. That route runs
-- over ground the navmesh does not carry (the run refused 'no walkable path toward 1718.4 1431.2 -0.9' and the next hops
-- 'no navmesh route reaches it'), and the leg 8 end (1650.4 1161.4) is only 8 yd from the gong stand (1652.84 1168.99),
-- so the leg now starts there. The way back from the north pulls (groups 6 and 7, 1706.8 1248.0 and 1714.4 1218.6) went
-- over the pool the leg runs along (a wedge of water from 1652 1172 up to 1690 1214) and the run refused it ('crosses or
-- ends in liquid'). It now goes down the dry east bank: (1706 1206), then (1690.667 1199.733), where leg 10 starts.
-- Every point of it is walkable (navmesh nearest-point read, 0 yd off) and no hop crosses a water polygon.
-- The gong use (use_on 141832 with the Mallet of Zul'Farrak, item 9240) is out: item 9240 does not exist in this world
-- (no hotfixes item_sparse row, '.tb additem' stores nothing), so no bot can ever carry it and the run paused there for good.
-- The boss row stays: Gahz'rilla is not spawned, so the run waits at his spot (his own 'not at his spot' wait) and goes on.
-- The stand row and the approach rows that only served the gong went with it, and the leg's rows are renumbered 0..13.
--
-- Leg 11, every chest stand (31 in all: seq 8, 11, 14 ... 98, each followed by a loot of chest 128403): the lead bot stopped
-- 3.5 yd short of the stand (the run counts a stalled walk as arrived within 6 yd) and the loot of the first chest at
-- (1858.7 1053.75) was refused 'too-far' from 7.05 yd (a game object is used from inside 5.0 yd). Each stand is now 1.5 yd
-- from its chest, on the line from the old stand, with the chest's z: a stop up to 3.5 yd short still leaves the lead bot
-- within 5 yd of the chest. Each stand is one UPDATE keyed on plan, leg, seq and kind.
--
-- Idempotent: the leg 9 step and unit rows are deleted and written again in one transaction, the chest stands are UPDATEs.
-- Never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'zulfarrak' AND `leg` = 9;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 9;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('zulfarrak', 9, 0, 'move', 0, 1652.840, 1168.990, 10.670, 0, 0, 0, 0, 0, '', 'to'),
('zulfarrak', 9, 1, 'pull', 0, 1622.590, 1193.870, 9.210, 15.000, 0, 0, 0, 0, '5649,5650', 'pull group 0'),
('zulfarrak', 9, 2, 'pull', 0, 1643.590, 1200.110, 9.050, 15.000, 0, 0, 0, 0, '5650', 'pull group 1'),
('zulfarrak', 9, 3, 'pull', 0, 1651.910, 1213.230, 9.320, 30.000, 0, 0, 0, 0, '7246,8095', 'pull group 2'),
('zulfarrak', 9, 4, 'move', 0, 1640, 1205, 9.200, 0, 0, 0, 0, 0, '', 'pull group 3 approach'),
('zulfarrak', 9, 5, 'pull', 0, 1652.060, 1219.910, 9.670, 15.000, 0, 0, 0, 0, '5649', 'pull group 3'),
('zulfarrak', 9, 6, 'move', 0, 1682, 1226, 9.200, 0, 0, 0, 0, 0, '', 'pull group 4 approach'),
('zulfarrak', 9, 7, 'pull', 0, 1666.970, 1233.600, 9.410, 15.000, 0, 0, 0, 0, '5649', 'pull group 4'),
('zulfarrak', 9, 8, 'pull', 0, 1699.810, 1233.840, 8.960, 15.000, 0, 0, 0, 0, '5649', 'pull group 5'),
('zulfarrak', 9, 9, 'pull', 0, 1706.760, 1248.030, 9.880, 15.000, 0, 0, 0, 0, '5650,7246', 'pull group 6'),
('zulfarrak', 9, 10, 'pull', 0, 1714.380, 1218.580, 8.960, 15.000, 0, 0, 0, 0, '5649', 'pull group 7'),
('zulfarrak', 9, 11, 'move', 0, 1706.000, 1206.000, 9.150, 0, 0, 0, 0, 0, '', 'path: back from the north pulls down the dry east bank of the pool (no liquid on the way)'),
('zulfarrak', 9, 12, 'move', 0, 1690.667, 1199.733, 9.433, 0, 0, 0, 0, 0, '', 'path: east of the pool, where leg 10 starts'),
('zulfarrak', 9, 13, 'boss', 7273, 1702.580, 1224.190, 8.880, 0, 0, 0, 0, 0, '', 'boss: Gahz''rilla cannot be summoned here (the Mallet, item 9240, is not in this world), so the run waits for him at his spot and goes on');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('zulfarrak', 9, 1, 0, 5650, 1620.650, 1191.700, 9.133, 'pack', ''),
('zulfarrak', 9, 1, 1, 5649, 1622.260, 1196.970, 9.421, 'pack', ''),
('zulfarrak', 9, 1, 2, 5649, 1624.900, 1189.320, 8.965, 'pack', ''),
('zulfarrak', 9, 2, 0, 5650, 1643.590, 1200.110, 9.053, 'pack', ''),
('zulfarrak', 9, 2, 1, 5650, 1631.850, 1158.540, 8.992, 'patrol', ''),
('zulfarrak', 9, 3, 0, 8095, 1653.660, 1214.470, 9.240, 'patrol', ''),
('zulfarrak', 9, 3, 1, 7246, 1649.430, 1214.940, 9.543, 'pack', ''),
('zulfarrak', 9, 3, 2, 7246, 1652.630, 1210.280, 9.168, 'pack', ''),
('zulfarrak', 9, 5, 0, 5649, 1652.060, 1219.910, 9.673, 'pack', ''),
('zulfarrak', 9, 7, 0, 5649, 1666.970, 1233.600, 9.409, 'pack', ''),
('zulfarrak', 9, 8, 0, 5649, 1699.810, 1233.840, 8.961, 'pack', ''),
('zulfarrak', 9, 9, 0, 7246, 1713.240, 1247.760, 9.950, 'pack', ''),
('zulfarrak', 9, 10, 0, 5649, 1714.380, 1218.580, 8.960, 'pack', '');
UPDATE `ai_dungeon_step` SET `x` = 1858.700, `y` = 1055.250, `z` = 9.300,
`comment` = 'stand 1.5 yd from the chest (was 3.55 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 8 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1861.554, `y` = 1052.149, `z` = 9.100,
`comment` = 'stand 1.5 yd from the chest (was 3.50 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 11 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1870.011, `y` = 1047.812, `z` = 9.000,
`comment` = 'stand 1.5 yd from the chest (was 3.48 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 14 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1874.787, `y` = 1045.318, `z` = 9.100,
`comment` = 'stand 1.5 yd from the chest (was 3.46 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 17 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1880.401, `y` = 1042.493, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.49 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 20 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1881.432, `y` = 1036.072, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.47 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 23 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1886.860, `y` = 1037.000, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.46 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 26 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1869.127, `y` = 1041.270, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.52 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 29 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1847.345, `y` = 1046.673, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 32 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1842.580, `y` = 1045.523, `z` = 9.200,
`comment` = 'stand 1.5 yd from the chest (was 3.52 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 35 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1843.752, `y` = 1042.551, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.49 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 38 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1840.241, `y` = 1037.941, `z` = 9.400,
`comment` = 'stand 1.5 yd from the chest (was 3.56 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 41 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1833.774, `y` = 1033.457, `z` = 9.500,
`comment` = 'stand 1.5 yd from the chest (was 3.53 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 44 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1840.742, `y` = 1028.803, `z` = 9.200,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 47 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1839.411, `y` = 1024.990, `z` = 9.600,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 50 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1844.160, `y` = 1024.708, `z` = 9.100,
`comment` = 'stand 1.5 yd from the chest (was 3.52 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 53 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1850.910, `y` = 1024.789, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 56 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1860.057, `y` = 1020.449, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.56 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 59 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1863.987, `y` = 1013.568, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.49 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 62 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1865.661, `y` = 1009.784, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.47 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 65 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1869.923, `y` = 1008.914, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.48 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 68 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1872.433, `y` = 995.646, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 71 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1888.735, `y` = 990.336, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.49 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 74 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1893.828, `y` = 978.401, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.44 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 77 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1888.030, `y` = 968.527, `z` = 9.000,
`comment` = 'stand 1.5 yd from the chest (was 3.52 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 80 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1884.085, `y` = 971.254, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.47 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 83 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1880.963, `y` = 973.602, `z` = 8.900,
`comment` = 'stand 1.5 yd from the chest (was 3.51 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 86 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1877.940, `y` = 972.206, `z` = 9.900,
`comment` = 'stand 1.5 yd from the chest (was 3.46 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 89 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1891.070, `y` = 1006.370, `z` = 9.100,
`comment` = 'stand 1.5 yd from the chest (was 2.97 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 92 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1890.100, `y` = 1023.060, `z` = 9.400,
`comment` = 'stand 1.5 yd from the chest (was 3.00 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 95 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 1886.440, `y` = 1029.080, `z` = 9.100,
`comment` = 'stand 1.5 yd from the chest (was 3.04 yd: the lead bot stops up to 3.5 yd short of a stand and the loot reaches 5 yd)'
WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 98 AND `kind` = 'move';
COMMIT;
