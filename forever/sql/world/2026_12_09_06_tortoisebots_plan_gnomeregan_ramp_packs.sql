-- gnomeregan (map 90), leg 3 thermaplugg_route, TBF #1094 (live runs gnome-1083 and gnome-1099b, 2026-12-08, level 32).
--
-- What the live runs showed. gnome-1083: step 167 (the walk down the ramp to pull group 13's stand at -748 697 -317.5) drew Dark
-- Iron Agents 6212 and a Mechanized Guardian 6234 mid-walk with no tank set up; the hunter died at -759.2 652.3 -308.9 and the
-- tank at -746.8 682.7, then the rest. gnome-1099b (round 1's two stand pulls before that walk): step 168's stand pull opened and
-- ten seconds later the tank stood at -740.2 694.0 -316.8, 68.4 yd from the stand, in pull group 13's area; the healer died six
-- times at -705.7 717.4 -316.8 to pull group 14's 6234 20031984. 3 pauses, 2 helps, 12 deaths.
--
-- Why. The two floors at the foot of the ramps are STACKED, not joined. The -318 balcony (the Arcane Nullifier 800334960's lane,
-- nodes 6 -> 2: -743.7 697.2 -318.1 ... -692.1 721.4 -318.1) lies 12.6-13.3 yd above the -331 floor (the 800301430 lane, nodes
-- 12 -> 14: -728.9 692.3 -330.8 ... -672.6 700.0 -331.5). They meet only far EAST at -663 714 -327, past pull group 14, which is
-- where leg 4 goes down (-664.3 697.7 -331.7). Any pull or chase from the upper ramp or the balcony to a lower-floor unit paths
-- ~250 yd: down the upper ramp, east along the balcony past pull groups 13 and 14, down at -663, back west. That is exactly the
-- gnome-1099b tank path. Cross-floor mobs 18.0-20.8 yd away across a 10-13 yd drop did not join in either run. The gnome-1083
-- step-167 killers were Agents on the SAME floor, 18.5-21.4 yd from the old stand, and the shipped pull group 13 row also owns a
-- lower-floor 6232 (20033472, 13.2 yd below its stand), which could only be reached the long way.
--
-- The fix: one walk to a stand 25 yd short of pull group 13, on the plan's own ramp lane (the midpoint of lane 800334960's
-- segment node 7 (-749.654 677.455 -316.903) -> node 6 (-743.691 697.216 -318.060), walkable by construction), then pull group
-- 13's three balcony 6212 only: their centre as the pull point (max 2.9 yd off, radius 10 holds them; 20033472 at 19.3 and
-- 20033454 at 19.7 stay out). The lower-floor 6232 and the `6232` entry are dropped from the row. 3D from the stand: pull group
-- 13 25.2 / 27.7 / 28.4, 20031988 24.3, 20033498 25.9; nothing under 24. Pull group 14 (dev's row) is unchanged.
-- The ramp packs and the lower-floor trio 20033472 / 20033454 / 20031988 are left alone: cross-floor, never walked to, and leg 4
-- starts 57+ yd east of them.
-- Leg 3 keeps its 48 rows (the plan its 176 steps): dev's step numbers hold (166 pull group 12, 167 walk, 168 pull group 13,
-- 169 pull group 14, leg 4 at 170).
--
-- Applied nowhere yet: the gnome-1099b box was restored and gnomeregan is back to the 176 shipped steps.
-- Idempotent: one transaction deletes leg 3's step and unit rows from seq 45 on and writes them again.
-- Never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` >= 45;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'gnomeregan' AND `leg` = 3 AND `seq` >= 45;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('gnomeregan', 3, 45, 'move', 0, -746.673, 687.336, -317.482, 0, 0, 0, 0, 0, '', 'pull group 13 approach (back-off stand at the ramp foot, 25 yd short of the pack: the party waits here, the pack walks up to it; TBF #1094)'),
('gnomeregan', 3, 46, 'pull', 0, -733.416, 710.876, -317.977, 10.000, 0, 0, 8192, 0, '6212', 'pull group 13; stand pull'),
('gnomeregan', 3, 47, 'pull', 0, -691.750, 720.440, -317.980, 10.000, 0, 0, 0, 0, '6234', 'pull group 14');
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('gnomeregan', 3, 46, 0, 6212, -731.227, 710.280, -317.977, 'pack', ''),
('gnomeregan', 3, 46, 1, 6212, -733.927, 709.049, -317.977, 'pack', ''),
('gnomeregan', 3, 46, 2, 6212, -735.093, 713.300, -317.977, 'pack', ''),
('gnomeregan', 3, 47, 0, 6234, -687.447, 719.957, -317.977, 'pack', ''),
('gnomeregan', 3, 47, 1, 6234, -696.054, 720.927, -317.977, 'pack', '');
COMMIT;
