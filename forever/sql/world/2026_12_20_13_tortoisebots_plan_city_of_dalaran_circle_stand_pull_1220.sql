-- City of Dalaran step 30 (leg 1 seq 15, TBF #1265, proof segment dalseg-1220-0620): the pull "Clear both sides of the Summoning
-- Circle" (centre 222.0 170.0, 18.48 yd) sits on the sewer pit. After the fight (kills 5) the re-pull of the last unit sent the
-- tank into the pit: wade hop 51.9 yd deep at 224.3 162.4 z 40.7, "move refused: liquid depth=50.3 yd ... at 218.3 162.8 z 39.6",
-- tank last seen at 213.3 166.9 z 38.5 (the floor is z ~58), then step 31 refused and the run paused. Run 5 passed the same pull
-- (tank at 218.1 170.5, 0.2 yd), so the fall came from a chase of a pack member standing over the pit (guid spawn 221.8 160.0).
-- Fix: the pull gets kPlanFlagStandPull (8192). The party holds the dry stand row before it (leg 1 seq 14, 228.43 190.75 61.56,
-- 28 yd from the pit points above) and the pack walks up; the tank no longer walks to the pit edge to open the fight. The pull
-- centre, radius, unit rows and every other row stay. If the stand has no line of sight the run's stand-pull walk (8 yd) still
-- ends 20 yd from the pit.
-- Idempotent: UPDATE by (plan, leg, seq, kind) with fixed values; never edit this file once applied; add a newer migration.
-- city_of_dalaran: map 2959, 8 legs, 167 steps, 33 pull groups, 132 unit rows
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `flags` = 8192, `comment` = 'Clear both sides of the Summoning Circle (stand pull from the dry stand: the pit edge at 213-224 162-167 is 20+ yd behind the pack)' WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 15 AND `kind` = 'pull';
COMMIT;
