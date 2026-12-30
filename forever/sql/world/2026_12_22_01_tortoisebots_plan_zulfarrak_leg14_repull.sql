-- zulfarrak: leg 14's four late-start pull rows (seq 2-5, steps 263-266) carried unit rows that duplicated the spawns leg 10
-- already owns (seq 17, 22 and 23): the Witch Doctor 20081543 (leg 10 seq 17), the Shadowhunter 20081548 and the Blood Drinker
-- 20081551 (leg 10 seq 23), and the Witch Doctor 20081546, the Witch Doctor 20081547 and the Shadowhunter 20081545 (leg 10
-- seq 22). MatchPlanUnits binds a spawn to one row only and the earlier leg 10 rows claim all six, so the leg 14 unit rows read
-- Missing, StepMatchedMembers counted zero and the run skipped the four pulls as not-cleared: in a late start the Witch Doctor
-- 20081546 stayed alive for the wait_clear at seq 6 (live segment zfstairs-1222, TBF #1265).
--
-- The four pull steps stay as late-start re-pulls with no unit rows (their entries and radius cover the spawns, and a pull step
-- with no unit row is not skipped as not-cleared): every spawn keeps its leg 10 unit row, and the wait's guards are still pulled
-- by the leg 14 rows before it in a run begun past leg 10.
--
-- Idempotent: one DELETE of leg 14's unit rows at seq 2-5; never edit this file once applied; add a newer migration.

DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'zulfarrak' AND `leg` = 14 AND `seq` BETWEEN 2 AND 5;
