-- City of Dalaran legs 0 and 1 (TBF #1265, run dal-full6-1221-2056): run 6 reached the plan end (174 of 174 steps, all 8 bosses
-- dead, 0 wipes, 0 deaths) on the committed plan plus seven live edits, applied in this order; this migration leaves the plan as
-- run 6 used them (generated from the post-edit rows, never hand-renumbered):
--   1-3) dal-30-bridge, v2, v3 (leg 1 seq 13-15, step 30): the Circle fight is on the bridge: fight point 229.0 191.5, firing stand
--        230.25 186.5 60.395, the pull gets stand pull + NoWalk + FightBack (83894272).
--   4) r8: leg 1 seq 12 becomes the rest row (RestFull 1048576) far from the pack; the fight point is 230.267 198.2 62.757.
--   5) r9: a second stand pull right after step 30 (fight point, second stand 226.289 183.378, the pull copied with its six units):
--        +3 steps, +6 unit rows.
--   6) fix1 (step 15): run 6 ended the Atrexis fight on the east edge of a water pit (252.5 324.4 58.4); the first hop west
--        crossed water (wade hop refused). One dry via row 225.022 332.222 58.335 is leg 1 seq 0 (+1 step, all leg 1 rows +1).
--        The run's own fix1 hop was refused again from the pit edge; the run passed it only after a help (below).
--   7) fix2 (step 31): the stand pull's fight ends at the Lyn circle south of the trench; the hop back to the stand crossed it
--        (wade hop 14.9 yd, refused). Three dry rows go in front of the pull: 226.289 183.378 60.25 (circle ramp), the bridge fight
--        point 230.267 198.2 62.757, the stand 230.25 186.5 60.395 (+3 steps).
--   Help (run 6, step 15): the party was teleported to the Atrexis boss stand 235.023 312.993 58.591.
--   NOT LIVE-PROVED: the boss fix for that help. Leg 0 gets a move row at the boss stand right before the Atrexis boss row and the
--     boss row gets kPlanFlagStandPull (8192, with the NoSkip 262144 it had): the party holds the dry stand and the boss walks
--     up, so the fight no longer ends on the pit edge. (FightBack and NoWalk are pull-only flags; a boss row cannot carry them.)
-- 167 -> 175 steps: +1 (leg 0), +7 (leg 1); +1 pull group, +6 unit rows. Never edit once applied; add a newer migration.
-- Replay form: legs 0 and 1 unit rows, then step rows, are deleted and inserted again in one transaction (never UPDATE seq).
-- city_of_dalaran: map 2959, 8 legs, 175 steps, 34 pull groups, 138 unit rows
START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'city_of_dalaran' AND `leg` = 0;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'city_of_dalaran' AND `leg` = 0;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'city_of_dalaran' AND `leg` = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'city_of_dalaran' AND `leg` = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('city_of_dalaran', 0, 0, 'move', 0, 309.800, 384.000, 67.500, 0.000, 0, 0, 0, 0, '', 'Sewer landing'),
('city_of_dalaran', 0, 1, 'move', 0, 294.844, 370.755, 67.490, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 2, 'move', 0, 292.200, 362.467, 68.024, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 3, 'pull', 0, 289.306, 337.922, 67.601, 6.000, 0, 0, 0, 0, '255069', 'Fallen Warrior'),
('city_of_dalaran', 0, 4, 'move', 0, 279.511, 347.378, 68.379, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 5, 'move', 0, 268.474, 347.437, 67.846, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 6, 'pull', 0, 249.534, 356.506, 67.388, 6.000, 0, 0, 0, 0, '255070', 'Skeletal Warder'),
('city_of_dalaran', 0, 7, 'move', 0, 250.444, 355.022, 67.801, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 8, 'move', 0, 230.844, 359.289, 67.401, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 9, 'move', 0, 214.733, 347.467, 65.190, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 10, 'pull', 0, 205.000, 319.000, 59.000, 18.910, 0, 0, 0, 0, '255066,255068,255069,269134', 'Fallen Mage, Mindless Horror and crossing patrols'),
('city_of_dalaran', 0, 11, 'move', 0, 214.578, 329.333, 59.135, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 12, 'move', 0, 214.000, 325.000, 58.800, 0.000, 0, 0, 0, 0, '', 'Atrexis the Grave Knight approach'),
('city_of_dalaran', 0, 13, 'rest', 0, 214.000, 325.000, 58.800, 0.000, 0, 0, 0, 0, '', 'Recover before Atrexis the Grave Knight'),
('city_of_dalaran', 0, 14, 'move', 0, 235.023, 312.993, 58.591, 0.000, 0, 0, 0, 0, '', 'Atrexis boss stand, dry ground (the fight stays off the pit edge at 252.5 324.4)'),
('city_of_dalaran', 0, 15, 'boss', 247126, 235.023, 312.993, 58.591, 40.000, 0, 0, 270336, 120, '269134', 'Atrexis the Grave Knight'),
('city_of_dalaran', 1, 0, 'move', 0, 225.022, 332.222, 58.335, 0.000, 0, 0, 0, 0, '', 'via: back to the dry rest point west of the pit (fix1)'),
('city_of_dalaran', 1, 1, 'move', 0, 233.000, 316.000, 58.800, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 2, 'pull', 0, 215.610, 299.093, 57.997, 6.000, 0, 0, 0, 0, '255066', 'Fallen Mage'),
('city_of_dalaran', 1, 3, 'move', 0, 236.000, 323.000, 58.800, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 4, 'pull', 0, 253.089, 308.509, 58.673, 6.000, 0, 0, 0, 0, '269134', 'Kirin Tor Necromancer'),
('city_of_dalaran', 1, 5, 'pull', 0, 245.000, 293.000, 58.000, 9.440, 0, 0, 0, 0, '255066', 'Fallen Mage patrol'),
('city_of_dalaran', 1, 6, 'move', 0, 238.500, 299.000, 58.800, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 7, 'move', 0, 258.100, 291.700, 58.400, 0.000, 0, 0, 0, 0, '', 'via: east of the sewer pit (fix1)'),
('city_of_dalaran', 1, 8, 'move', 0, 250.000, 278.000, 62.700, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 9, 'pull', 0, 229.000, 267.000, 69.000, 8.750, 0, 0, 0, 0, '255071,255072,269134', 'Sewer Fiend, Dark Caster and patrolling necromancer'),
('city_of_dalaran', 1, 10, 'pull', 0, 254.690, 245.115, 64.783, 16.947, 0, 0, 0, 0, '255066,255068,255069,255070', 'Fallen Mage, Skeletal Warder, Mindless Horror, Fallen Warrior'),
('city_of_dalaran', 1, 11, 'move', 0, 245.444, 258.078, 66.890, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 12, 'move', 0, 240.333, 237.000, 65.824, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 13, 'rest', 0, 236.333, 217.733, 63.957, 0.000, 0, 0, 1048576, 0, '', 'Rest on the bridge, far from the pack, before the stand pull'),
('city_of_dalaran', 1, 14, 'move', 0, 230.267, 198.200, 62.757, 0.000, 0, 0, 0, 0, '', 'Circle bridge fight point (30 yd from the pack)'),
('city_of_dalaran', 1, 15, 'move', 0, 230.250, 186.500, 60.395, 0.000, 0, 0, 0, 0, '', 'Circle firing stand'),
('city_of_dalaran', 1, 16, 'move', 0, 226.289, 183.378, 60.250, 0.000, 0, 0, 0, 0, '', 'via: dry circle ramp, north of the trench (fix2)'),
('city_of_dalaran', 1, 17, 'move', 0, 230.267, 198.200, 62.757, 0.000, 0, 0, 0, 0, '', 'Circle bridge fight point (stand pull, fix2)'),
('city_of_dalaran', 1, 18, 'move', 0, 230.250, 186.500, 60.395, 0.000, 0, 0, 0, 0, '', 'Circle firing stand (v3, fix2)'),
('city_of_dalaran', 1, 19, 'pull', 0, 222.000, 170.000, 59.000, 18.480, 0, 0, 83894272, 0, '255066,255068,255072,269134', 'Circle stand pull back to bridge, no plain fallback'),
('city_of_dalaran', 1, 20, 'move', 0, 230.267, 198.200, 62.757, 0.000, 0, 0, 0, 0, '', 'Circle bridge fight point (second stand pull)'),
('city_of_dalaran', 1, 21, 'move', 0, 226.289, 183.378, 60.250, 0.000, 0, 0, 0, 0, '', 'Circle second firing stand (dry, 16-24 yd from the rest of the pack)'),
('city_of_dalaran', 1, 22, 'pull', 0, 222.000, 170.000, 59.000, 18.480, 0, 0, 83894272, 0, '255066,255068,255072,269134', 'Circle second stand pull: the units the first stand cannot shoot'),
('city_of_dalaran', 1, 23, 'move', 0, 226.289, 183.378, 60.250, 0.000, 0, 0, 0, 0, '', 'Summoning Circle'),
('city_of_dalaran', 1, 24, 'wait_clear', 0, 223.378, 173.780, 58.900, 15.000, 0, 0, 0, 45, '', 'Clear the circle before burning the Tome'),
('city_of_dalaran', 1, 25, 'rest', 0, 226.289, 183.378, 60.250, 0.000, 0, 0, 0, 0, '', 'Recover before the ritual'),
('city_of_dalaran', 1, 26, 'use_item_at', 275989, 223.378, 173.780, 58.900, 10.000, 0, 0, 2048, 0, '247032', 'Burn the Tome and wait for Lyn'),
('city_of_dalaran', 1, 27, 'boss', 247032, 226.930, 175.730, 59.290, 40.000, 0, 0, 262144, 120, '', 'Lyn the Ignored');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('city_of_dalaran', 0, 3, 0, 255069, 290.003, 339.712, 67.388, 'patrol', ''),
('city_of_dalaran', 0, 3, 1, 255069, 288.609, 336.132, 67.813, 'patrol', ''),
('city_of_dalaran', 0, 6, 0, 255070, 249.534, 356.506, 67.388, 'pack', ''),
('city_of_dalaran', 0, 10, 0, 269134, 202.753, 332.560, 58.664, 'patrol', ''),
('city_of_dalaran', 0, 10, 1, 255066, 199.810, 320.171, 58.591, 'pack', ''),
('city_of_dalaran', 0, 10, 2, 255068, 202.140, 314.132, 58.591, 'pack', ''),
('city_of_dalaran', 0, 10, 3, 255066, 265.728, 287.503, 58.200, 'patrol', ''),
('city_of_dalaran', 0, 10, 4, 255069, 255.844, 289.566, 57.997, 'patrol', ''),
('city_of_dalaran', 0, 10, 5, 255069, 247.886, 291.731, 57.999, 'patrol', ''),
('city_of_dalaran', 0, 15, 0, 247126, 235.023, 312.993, 58.591, 'boss', ''),
('city_of_dalaran', 0, 15, 1, 269134, 241.105, 321.669, 58.673, 'first', ''),
('city_of_dalaran', 0, 15, 2, 269134, 233.613, 305.479, 58.673, 'first', ''),
('city_of_dalaran', 1, 2, 0, 255066, 215.610, 299.093, 57.997, 'pack', ''),
('city_of_dalaran', 1, 4, 0, 269134, 253.089, 308.509, 58.673, 'pack', ''),
('city_of_dalaran', 1, 5, 0, 255066, 244.769, 292.703, 58.004, 'patrol', ''),
('city_of_dalaran', 1, 9, 0, 255071, 232.382, 268.679, 68.702, 'pack', ''),
('city_of_dalaran', 1, 9, 1, 255072, 227.907, 265.887, 69.737, 'pack', ''),
('city_of_dalaran', 1, 9, 2, 269134, 196.076, 311.421, 58.591, 'patrol', ''),
('city_of_dalaran', 1, 10, 0, 255066, 247.422, 251.913, 65.612, 'pack', ''),
('city_of_dalaran', 1, 10, 1, 255070, 245.345, 246.034, 65.166, 'pack', ''),
('city_of_dalaran', 1, 10, 2, 255068, 258.584, 239.736, 64.197, 'pack', ''),
('city_of_dalaran', 1, 10, 3, 255069, 267.408, 242.776, 64.157, 'pack', ''),
('city_of_dalaran', 1, 19, 0, 255072, 231.771, 168.629, 58.591, 'pack', ''),
('city_of_dalaran', 1, 19, 1, 269134, 207.927, 176.436, 58.591, 'pack', ''),
('city_of_dalaran', 1, 19, 2, 269134, 235.947, 165.999, 58.591, 'pack', ''),
('city_of_dalaran', 1, 19, 3, 255066, 219.667, 166.934, 58.661, 'pack', ''),
('city_of_dalaran', 1, 19, 4, 269134, 221.762, 160.018, 58.746, 'pack', ''),
('city_of_dalaran', 1, 19, 5, 255068, 212.471, 174.393, 58.530, 'pack', ''),
('city_of_dalaran', 1, 22, 0, 255072, 231.771, 168.629, 58.591, 'pack', ''),
('city_of_dalaran', 1, 22, 1, 269134, 207.927, 176.436, 58.591, 'pack', ''),
('city_of_dalaran', 1, 22, 2, 269134, 235.947, 165.999, 58.591, 'pack', ''),
('city_of_dalaran', 1, 22, 3, 255066, 219.667, 166.934, 58.661, 'pack', ''),
('city_of_dalaran', 1, 22, 4, 269134, 221.762, 160.018, 58.746, 'pack', ''),
('city_of_dalaran', 1, 22, 5, 255068, 212.471, 174.393, 58.530, 'pack', ''),
('city_of_dalaran', 1, 27, 0, 247032, 226.930, 175.730, 59.290, 'boss', '');
COMMIT;
