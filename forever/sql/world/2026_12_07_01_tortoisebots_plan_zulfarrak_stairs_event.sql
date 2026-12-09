-- zulfarrak: the pyramid event's holds stand behind Bly's crew on the dais instead of on the stairs' landing (TBF #977; the
-- fourth and fifth live runs wiped the whole party in wave 1, at step 257, once each).
--
-- What killed the party (zf-4, step 257): the hold stood at the landing (1887 1274 42) with a 30 yd radius. The event's script
-- sends its wave up the ramp in groups of 2, 3, 4, ... every 10 s to the landing (1880-1890 1274 42), and the run leader pulls
-- any awake unit of the row inside the radius that has not come within 10 s, so the tank and the party were walked DOWN the
-- 16 yd wide ramp into the stream, away from Bly's crew (the freed crew stands at 1883-1891 1263-1273, the script's own
-- points). The five deaths were all on the ramp: killers at z 22-41, y 1243-1263, 20-38 yd from the spot, "12 awake, 8 of 20
-- down" 60 s into wave 1.
--
-- The rows now hold the dais' foot at (1887 1284 43.7), 10 yd behind the landing's arrival points and a few yards behind the
-- crew, with radius 14: the circle ends at y 1270, the landing, so a unit on the ramp is never read or pulled and the party
-- never leaves the top; the ranged row stands 6 yd further back on the dais (z 46, the run's own stand rule). The point is on
-- the navmesh (0.32 yd, one floor), a complete route from the leg's stand (1886.9 1295.4 48.3) 12.6 yd long and one to the
-- landing 10.1 yd long. Both holds get the same spot, so the party does not walk to the landing and back between them.
--
-- The 6.7 minute hold of zf-4 (step 257 after the wipe): the done condition is the script's data 1 reading 7 (wave 3), and
-- it is raised only when every unit of the wave is dead. A hold read only the units inside its radius, so a unit that left
-- the fight and went home to the foot of the stairs (the two killers 7789 and 7788 were not among the four kills of the
-- fight after the revive) kept the wave open and the data at 3 or 5 while nothing was in sight. The run leader now reads a
-- phase-counter data hold (flag 2097152 with unit entries) out to 30 yd, idle-pulls only inside the radius, and pulls a unit
-- beyond it once the data has stood still for 120 s (HoldSweeps, kHoldSweepMs). Leg 13 seq 0's 600 s ceiling is kept, five
-- sweeps long; leg 12 seq 17 (wave 1) is raised from 90 s to 240 s so a wave-1 straggler is swept before the row pauses.
-- test_zulfarrak_stairs_event holds both rows to at least twice the sweep.
--
-- Idempotent: two UPDATEs of the plan's own rows (seq numbers do not move; leg 12 seq 17 also gets timeout 240 s).
-- Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `x` = 1887.000, `y` = 1284.000, `z` = 43.700, `radius` = 14, `timeout_s` = 240,
`comment` = 'wait hold: dais'' foot behind Bly''s crew; radius 14 ends at the landing (no pull down the ramp); done when data 1 reads 3 or more (the script only raises it); a unit beyond the radius is swept after 120 s of flat data'
WHERE `plan` = 'zulfarrak' AND `leg` = 12 AND `seq` = 17 AND `kind` = 'hold';

UPDATE `ai_dungeon_step` SET `x` = 1887.000, `y` = 1284.000, `z` = 43.700, `radius` = 14,
`comment` = 'wait hold: dais'' foot behind Bly''s crew; radius 14 ends at the landing (no pull down the ramp); fights waves 1 and 2, done when data 1 reads 7 or more (wave 3); a unit beyond the radius is swept after 120 s of flat data'
WHERE `plan` = 'zulfarrak' AND `leg` = 13 AND `seq` = 0 AND `kind` = 'hold';
