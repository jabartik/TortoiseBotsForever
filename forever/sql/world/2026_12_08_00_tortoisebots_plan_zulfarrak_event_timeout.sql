-- Zul'Farrak's pyramid event after the tenth live run (TBF #977, zf-10): the party held the dais with no death, killed waves 1 and 2, and
-- the hold paused at its 600 s ceiling with "8 of 8 down": the script (classic_instance_zulfarrak) raises the phase only when every unit of
-- the wave is dead, alive anywhere, and the hold read only 30 yd around the spot. The run leader now reads a phase-counter data hold out to
-- 50 yd (kHoldReadYd) and pulls a straggler of the read after 120 s (a ranged pull from the spot) or 240 s (a walk) with no fight, no new
-- unit in the read and the data flat; the wave-1 and wave-2 stragglers each take that long, so leg 13 seq 0's ceiling is raised from 600 s
-- to 1200 s (the run's own cap is 60 min). Leg 12 seq 17 keeps 240 s (its data reads 3 at once).
--
-- Idempotent: one UPDATE of the plan's own row (leg 13 seq 0: timeout_s and comment). Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `timeout_s` = 1200,
`comment` = 'wait hold: dais'' foot behind Bly''s crew; radius 14, units read out to 50 yd; fights waves 1 and 2, done when data 1 reads 7 or more (wave 3); a unit beyond the radius is swept after 120 s of flat data, 1200 s ceiling'
WHERE `plan` = 'zulfarrak' AND `leg` = 13 AND `seq` = 0 AND `kind` = 'hold';
