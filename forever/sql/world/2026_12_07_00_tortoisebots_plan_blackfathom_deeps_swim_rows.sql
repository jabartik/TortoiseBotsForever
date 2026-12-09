-- blackfathom_deeps: the deep-water (swim) flag on the rows of the plan that stand in or cross deep water (TBF #970).
--
-- blackfathom_deeps: map 48, 7 legs, 355 steps, 148 pull groups, 205 unit rows, 40 swim rows
--
-- tbf/dev's plan (2026_12_04_00_tortoisebots_plan_blackfathom_deeps.sql: 7 legs, 355 steps, 148 pull groups, 205 unit rows) carries
-- no row with the deep-water flag 524288 (kPlanFlagSwimOk: "the map probe found this point in deep water"), so the swim rows the
-- forever-agent export carries (385 steps, 5 legs, 126 rows flagged 524288, exported 2026-12-05 with the v16 map probe) never reached
-- this module. The two plans are different routes: the export drops the Velthelaxx and Lady Sarevess legs and walks the pools, dev's
-- plan keeps both legs, starts at the instance entrance (the 26-move entry walk) and clears the packs that walk passes. This
-- migration therefore does not replace dev's plan: it sets the flag on the dev rows that the export's wet rows say are in water,
-- and leaves every other column of every row as it is.
--
-- A dev row (move, pull or boss) is flagged when the export has a row of the same kind-class at the same spot (0.6 yd, 13 yd of height)
-- and that row is flagged, or, with no row of the export at its spot, when it stands within 3 yd of a flagged export point or of a hop
-- between two consecutive flagged export points, and nearer to that than to any unflagged export row; an export row at the identical spot always wins (leg 2 seq 101 stands where the export has a dry row, so it is not flagged). 40 rows: leg 0 28
-- (the entrance pool, the Ghamoo-ra basin and its pulls), leg 2 6, leg 4 6; 15 move, 24 pull, 1 boss.
-- The boss flag on leg 4 seq 35 (Old Serra'kis) acts since TBF #975: SwimMoveWalkPoint (runtime/DungeonRunPolicy.h) takes boss rows too, and a boss
-- point past one move's reach that the navmesh hops got no nearer to is swum to at the hop cap (SwimFarWalkWanted, in too-far legs) before the stand search and the 'not reachable' pause.
-- The flag gates nothing by itself (the engine reads the liquid); with AiPlayerbot.DungeonRunSwim = 1 the run swims these points.
--
-- Each row is one UPDATE keyed on plan, leg, seq, kind and the point, so a renumbered or moved row is never flagged by mistake.
-- Idempotent: the flag is OR-ed in. Never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 15 AND `kind` = 'move' AND ABS(`x` - (-276.800)) < 0.01 AND ABS(`y` - (66.930)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 16 AND `kind` = 'pull' AND ABS(`x` - (-302.440)) < 0.01 AND ABS(`y` - (70.650)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 17 AND `kind` = 'move' AND ABS(`x` - (-296.940)) < 0.01 AND ABS(`y` - (66.400)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 18 AND `kind` = 'move' AND ABS(`x` - (-317.070)) < 0.01 AND ABS(`y` - (65.870)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 19 AND `kind` = 'pull' AND ABS(`x` - (-334.290)) < 0.01 AND ABS(`y` - (78.180)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 20 AND `kind` = 'move' AND ABS(`x` - (-328.530)) < 0.01 AND ABS(`y` - (82.400)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 21 AND `kind` = 'move' AND ABS(`x` - (-335.580)) < 0.01 AND ABS(`y` - (86.190)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 29 AND `kind` = 'move' AND ABS(`x` - (-370.400)) < 0.01 AND ABS(`y` - (180.000)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 30 AND `kind` = 'move' AND ABS(`x` - (-350.400)) < 0.01 AND ABS(`y` - (194.930)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 31 AND `kind` = 'move' AND ABS(`x` - (-320.000)) < 0.01 AND ABS(`y` - (192.000)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 32 AND `kind` = 'move' AND ABS(`x` - (-323.850)) < 0.01 AND ABS(`y` - (193.840)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 33 AND `kind` = 'move' AND ABS(`x` - (-323.850)) < 0.01 AND ABS(`y` - (193.840)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 34 AND `kind` = 'pull' AND ABS(`x` - (-326.350)) < 0.01 AND ABS(`y` - (191.840)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 38 AND `kind` = 'pull' AND ABS(`x` - (-361.310)) < 0.01 AND ABS(`y` - (200.090)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 39 AND `kind` = 'pull' AND ABS(`x` - (-365.810)) < 0.01 AND ABS(`y` - (221.560)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 41 AND `kind` = 'pull' AND ABS(`x` - (-374.640)) < 0.01 AND ABS(`y` - (237.530)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 49 AND `kind` = 'move' AND ABS(`x` - (-447.530)) < 0.01 AND ABS(`y` - (260.640)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 50 AND `kind` = 'pull' AND ABS(`x` - (-462.530)) < 0.01 AND ABS(`y` - (279.640)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 51 AND `kind` = 'pull' AND ABS(`x` - (-480.210)) < 0.01 AND ABS(`y` - (274.260)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 52 AND `kind` = 'pull' AND ABS(`x` - (-505.230)) < 0.01 AND ABS(`y` - (249.240)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 53 AND `kind` = 'pull' AND ABS(`x` - (-516.050)) < 0.01 AND ABS(`y` - (223.750)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 54 AND `kind` = 'pull' AND ABS(`x` - (-534.880)) < 0.01 AND ABS(`y` - (220.770)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 55 AND `kind` = 'pull' AND ABS(`x` - (-550.860)) < 0.01 AND ABS(`y` - (225.470)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 56 AND `kind` = 'pull' AND ABS(`x` - (-567.350)) < 0.01 AND ABS(`y` - (221.680)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 57 AND `kind` = 'pull' AND ABS(`x` - (-568.340)) < 0.01 AND ABS(`y` - (238.630)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 68 AND `kind` = 'pull' AND ABS(`x` - (-515.220)) < 0.01 AND ABS(`y` - (189.160)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 70 AND `kind` = 'pull' AND ABS(`x` - (-495.370)) < 0.01 AND ABS(`y` - (213.270)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 0 AND `seq` = 78 AND `kind` = 'pull' AND ABS(`x` - (-389.200)) < 0.01 AND ABS(`y` - (178.550)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 6 AND `kind` = 'pull' AND ABS(`x` - (-302.440)) < 0.01 AND ABS(`y` - (70.650)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 7 AND `kind` = 'pull' AND ABS(`x` - (-334.290)) < 0.01 AND ABS(`y` - (78.180)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 93 AND `kind` = 'pull' AND ABS(`x` - (-277.160)) < 0.01 AND ABS(`y` - (43.620)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 137 AND `kind` = 'move' AND ABS(`x` - (-500.000)) < 0.01 AND ABS(`y` - (-74.400)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 140 AND `kind` = 'move' AND ABS(`x` - (-495.467)) < 0.01 AND ABS(`y` - (-80.000)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 2 AND `seq` = 141 AND `kind` = 'move' AND ABS(`x` - (-500.000)) < 0.01 AND ABS(`y` - (-74.400)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (-726.514)) < 0.01 AND ABS(`y` - (-118.253)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 1 AND `kind` = 'pull' AND ABS(`x` - (-726.510)) < 0.01 AND ABS(`y` - (-118.250)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 8 AND `kind` = 'pull' AND ABS(`x` - (-753.070)) < 0.01 AND ABS(`y` - (-87.340)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 14 AND `kind` = 'pull' AND ABS(`x` - (-721.460)) < 0.01 AND ABS(`y` - (-80.000)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 15 AND `kind` = 'pull' AND ABS(`x` - (-700.740)) < 0.01 AND ABS(`y` - (-77.350)) < 0.01;
UPDATE `ai_dungeon_step` SET `flags` = `flags` | 524288 WHERE `plan` = 'blackfathom_deeps' AND `leg` = 4 AND `seq` = 35 AND `kind` = 'boss' AND ABS(`x` - (-746.744)) < 0.01 AND ABS(`y` - (-169.427)) < 0.01;
COMMIT;
