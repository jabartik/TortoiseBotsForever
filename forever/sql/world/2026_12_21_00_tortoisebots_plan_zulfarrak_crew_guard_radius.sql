-- zulfarrak: the pyramid event's two holds (leg 12 seq 17, leg 13 seq 0) narrow from radius 8 to radius 4 (TBF #1265, review of #1060).
--
-- The radius-8 spot left sweep tier 1 (radius + kHoldSweepReachYd 8 = 16 yd in 3D) reaching about y 1255 z 32, the ramp's top third,
-- so an ordinary straggler below the ramp head could pull the party down the ramp after 120 s of flat data. Radius 4 puts tier 1 at
-- 12 yd (about y 1258) and keeps the hold's circle on the landing and the ramp's top; the crew guard still covers every crew point
-- (radius + kCrewNpcOverYd 4 = 8 yd; the farthest of Bly's crew stands 6.1 yd from the spot), and its read and sweep bound
-- (radius + kCrewSweepOverYd 10) is 14 yd.
--
-- Only radius and the comment change: spot, flags, item, entries and timeout stay as 2026_12_09_02 set them. Guarded on the
-- current values; one transaction; never edit once applied.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `radius` = 4,
`comment` = 'wait hold: with Bly''s crew at the ramp head, radius 4; the party defends the crew (flag 33554432, key NPC Weegli 7607); done when data 1 reads 3 or more (the script only raises it)'
WHERE `plan` = 'zulfarrak' AND `leg` = 12 AND `seq` = 17 AND `kind` = 'hold' AND ABS(`x` - 1887.420) < 0.05 AND ABS(`y` - 1268.070) < 0.05 AND ABS(`z` - 42.030) < 0.05 AND ABS(`radius` - 8) < 0.05;

UPDATE `ai_dungeon_step` SET `radius` = 4,
`comment` = 'wait hold: with Bly''s crew at the ramp head, radius 4; the party defends the crew (flag 33554432, key NPC Weegli 7607); fights waves 1 and 2, done when data 1 reads 7 or more (wave 3)'
WHERE `plan` = 'zulfarrak' AND `leg` = 13 AND `seq` = 0 AND `kind` = 'hold' AND ABS(`x` - 1887.420) < 0.05 AND ABS(`y` - 1268.070) < 0.05 AND ABS(`z` - 42.030) < 0.05 AND ABS(`radius` - 8) < 0.05;
COMMIT;
