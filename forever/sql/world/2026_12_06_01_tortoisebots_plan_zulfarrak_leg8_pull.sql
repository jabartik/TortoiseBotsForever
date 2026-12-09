-- zulfarrak: leg 8 pull group 0 (the 3 Blood Drinkers 5649, the Witch Doctor 5650 and the Shadowhunter 7246 at 1636-1644 1105-1110),
-- the wipe of the live runs of 2026-12-06 (TBF #941).
--
-- What the runs showed. In the first full run the party killed the previous pack (leg 7 pull group 5) at 36 % health, rested about
-- 30 s, walked the leg 8 route and pulled this pack 2 s after it reached the stand with no rest of its own: five deaths (three
-- Blood Drinkers, two Skeletons of Zum'rah) and a wipe at step 91. The second try rested to the ordinary lines first and cleared it
-- (kills 2, party minimum 61 %). The party died at 1635 1137 and 1649 1145: the old stand (1633.6 1130.7) is 21 yd from the pack,
-- 26 yd from pull group 1's Blood Drinker at 1648 1152, 35 yd from Velratha's room, so the fight at it ran on into
-- the next pack and Velratha's skeletons. (The 12-06 zf-2 run that "looped" here started at step 85 by
-- teleport with legs 0-7 uncleared, so its walk-back from the entrance pulled every pack on the way: not a plan result.)
--
-- Leg 8 is written again with five changes, nothing else of its route, packs or boss:
--   * the pack is pulled from the cleared ground 22 yd west of it (1614.5 1108.5, on the straight walk to the old stand, complete on
--     the server's own navmesh query, 0.08 yd off the mesh), 55 yd from the next pack and 64 yd from Velratha's room. The stand is
--     inside the opening shot's reach the run's stand discipline asks for (the range less a 5 yd margin: a 30 yd opener shoots
--     from 25 yd) with 3.2 yd to spare, more than the 3 yd a walk's arrival may fall short by, so a tank with a ranged opener fires
--     from it without the 20 s no-line-of-sight search for a closer stand; the old and the new stand both lie 4-9 yd from the same
--     patrol lanes, which run along the whole route, so the lanes do not decide it;
--   * a `rest` row with the full flag (1048576) on the route point 1599.2 1097.067 (38 yd from the pack, the leg's own point): the
--     party starts the pack at 95 % health and mana, not at the ordinary lines (the Gnomeregan wall rest, the same row kind). A move
--     to that point comes right before the rest, so the party rests THERE whatever the pull before it did with the party's
--     position. A full rest that runs out its 60 s under the ordinary end lines pauses the run with the readings (the run's rest
--     gate);
--   * the scarab 7269 (spawn 20081600, 1609.93 1119.82, random movement, 5 yd wander; hostile: the live run's fight-ends name it) wanders
--     within 11 yd of the stand of pull group 0 and no plan row owned it, so a pull row for it comes first, from a stand of its own
--     on the route 14.8 yd from its spawn (inside a 30 yd opener's 25 yd with the wander and a walk's 3 yd arrival to spare; 12 yd past
--     the route point, complete on the server's navmesh query), and the party walks back to the route point to rest. The stand of
--     pull group 0 stays the move right before that pull, for the run's stand discipline (AuthoredApproach);
--   * the old stand (1633.6 1130.7) is no longer the stand of pull group 1: put right before it, it became that pull's authored stand
--     and its Blood Drinkers stand 26 and 36 yd from it, out of a 30 yd opener's reach. Pull group 1's stand is now 1627.5 1145.7
--     (on the mesh, 22 yd from both of its Blood Drinkers, 39 yd from the stand of group 0), so the party walks on from the
--     cleared pack to it and no move is more than 60 yd from the one before it;
--   * the Witch Doctor 5650 that patrols the lane through group 1's Blood Drinkers (spawn 20081598, 1631.85 1158.54, its loop passes
--     within 17 yd of them, 13.6 yd from group 1's stand) was owned only by leg 9's first pull, two legs later, so it joined group 1's
--     fight: it is now a `patrol` unit of pull group 1 (the pull's entries name it, the stand-pull gate lists it and waits for it,
--     the way pull group 2 owns the patroller 5649 of its own lane).
-- Rows: the scarab's stand is seq 4, its pull 5, the move back to the rest point 6, the rest 7, the stand of pull group 0 seq 8, pull
-- group 0 seq 9 (step 94), the stand of pull group 1 seq 10, pull group 1 seq 11, pull group 2 seq 14, the Velratha boss seq 15 (the
-- plan has four steps more).
--
-- Idempotent: the leg 8 step and unit rows are deleted and written again in one transaction.
-- Never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'zulfarrak' AND `leg` = 8;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 8;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('zulfarrak', 8, 0, 'move', 0, 1554.133, 1037.867, 12.235, 0, 0, 0, 0, 0, '', 'path'),
('zulfarrak', 8, 1, 'move', 0, 1578.667, 1066.667, 8.935, 0, 0, 0, 0, 0, '', 'path'),
('zulfarrak', 8, 2, 'move', 0, 1593.600, 1089.867, 9.289, 0, 0, 0, 0, 0, '', 'path'),
('zulfarrak', 8, 3, 'move', 0, 1599.200, 1097.067, 8.889, 0, 0, 0, 0, 0, '', 'path'),
('zulfarrak', 8, 4, 'move', 0, 1608.130, 1105.080, 9.130, 0, 0, 0, 0, 0, '', 'stand for the scarab 7269: 15 yd from its spawn'),
('zulfarrak', 8, 5, 'pull', 0, 1609.930, 1119.820, 8.960, 15.000, 0, 0, 0, 0, '7269', 'pull the scarab 7269 that wanders 11 yd from the pull stand of pull group 0'),
('zulfarrak', 8, 6, 'move', 0, 1599.200, 1097.067, 8.889, 0, 0, 0, 0, 0, '', 'back to the rest point after the scarab'),
('zulfarrak', 8, 7, 'rest', 0, 1599.200, 1097.067, 8.889, 0, 0, 0, 1048576, 0, '', 'rest to the full lines before pull group 0 (3 Blood Drinkers, a Witch Doctor and a Shadowhunter)'),
('zulfarrak', 8, 8, 'move', 0, 1614.500, 1108.500, 8.900, 0, 0, 0, 0, 0, '', 'pull stand for pull group 0: the cleared ground 22 yd west of the pack, 54 yd from the next pack'),
('zulfarrak', 8, 9, 'pull', 0, 1639.440, 1106.820, 9.040, 15.000, 0, 0, 0, 0, '5649,5650,7246', 'pull group 0'),
('zulfarrak', 8, 10, 'move', 0, 1627.500, 1145.700, 9.100, 0, 0, 0, 0, 0, '', 'pull stand for pull group 1: 22 yd from both of its Blood Drinkers'),
('zulfarrak', 8, 11, 'pull', 0, 1649.330, 1157, 9.030, 30.000, 0, 0, 0, 0, '5649,5650', 'pull group 1'),
('zulfarrak', 8, 12, 'move', 0, 1661.333, 1161.067, 9.633, 0, 0, 0, 0, 0, '', 'approach path'),
('zulfarrak', 8, 13, 'move', 0, 1685.333, 1173.333, 8.933, 0, 0, 0, 0, 0, '', 'approach path'),
('zulfarrak', 8, 14, 'pull', 0, 1715.480, 1186.180, 10.020, 15.000, 0, 0, 0, 0, '5649,5650,7246', 'pull group 2'),
('zulfarrak', 8, 15, 'boss', 7795, 1650.400, 1161.400, 9.900, 0, 0, 0, 0, 0, '', 'boss');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('zulfarrak', 8, 5, 0, 7269, 1609.930, 1119.820, 8.960, 'pack', ''),
('zulfarrak', 8, 9, 0, 5649, 1636.180, 1106.700, 8.960, 'pack', ''),
('zulfarrak', 8, 9, 1, 5649, 1636.050, 1105.060, 8.960, 'pack', ''),
('zulfarrak', 8, 9, 2, 5649, 1636.840, 1109.900, 8.990, 'pack', ''),
('zulfarrak', 8, 9, 3, 7246, 1644.170, 1107.360, 9.046, 'pack', ''),
('zulfarrak', 8, 9, 4, 5650, 1644.010, 1104.960, 9.203, 'pack', ''),
('zulfarrak', 8, 11, 0, 5649, 1648.180, 1152.280, 9.012, 'pack', ''),
('zulfarrak', 8, 11, 1, 5649, 1632.540, 1166.750, 9.059, 'pack', ''),
('zulfarrak', 8, 11, 2, 5650, 1631.850, 1158.540, 8.992, 'patrol', ''),
('zulfarrak', 8, 14, 0, 7246, 1717.190, 1188.650, 10.828, 'pack', ''),
('zulfarrak', 8, 14, 1, 5649, 1712.070, 1187.570, 9.398, 'pack', ''),
('zulfarrak', 8, 14, 2, 5650, 1714.920, 1190.310, 10.338, 'pack', ''),
('zulfarrak', 8, 14, 3, 5649, 1713.230, 1182.440, 9.150, 'pack', ''),
('zulfarrak', 8, 14, 4, 5650, 1719.980, 1181.940, 10.506, 'pack', ''),
('zulfarrak', 8, 14, 5, 5649, 1667.290, 1151.890, 8.960, 'patrol', '');
COMMIT;
