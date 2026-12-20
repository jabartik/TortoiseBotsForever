-- Blackrock Depths leg 2 (TBF #1265, run 39 fix2): the stand of the group 5 pull (leg 2 seq 32, a move row of the run's live
-- chain, the stand of seq 33 = step 480) at 646.000 142.000 -73.800 is 20.3 yd from group 2's spawns (23.9 yd from its lane),
-- under the 22 yd pin, so group 2 (patrol formation 20047786) joined the group 5 fight: 8 member deaths by Anvilrage
-- Soldiers 8893 at step 480.
-- The stand moves to 642.000 146.000 -73.800 (z kept): group 2's spawns 25.0 yd (666.0 138.9) and 28.1 yd (668.1 137.4),
-- its lane's SW end 28.9 yd, group 5 lap node 5 (659.8 156.2) 20.5 yd, node 4 (663.8 156.5) 24.4 yd. If the run reports no
-- line of sight from it, the next point is 644.0 144.0.
-- Nothing else changes: no seq, pull, unit row or flag, no row added or removed. The guard compares x, y and z with
-- ABS(v - w) < 0.05, never =; on a plan whose leg 2 seq 32 is not that stand move (the committed plan: seq 32 is the group 2
-- pull) it matches nothing. Idempotent: on the AFTER state no guard matches. One transaction; never edit once applied.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 642.000, `y` = 146.000, `z` = -73.800,
  `comment` = 'pull group 5 stand: 25 yd from group 2 spawns (was 20.3), 20.5 yd from lap node 5'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 2 AND `seq` = 32 AND `kind` = 'move'
    AND ABS(`x` - 646.000) < 0.05 AND ABS(`y` - 142.000) < 0.05 AND ABS(`z` - (-73.800)) < 0.05;
COMMIT;
