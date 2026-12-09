-- zulfarrak: the pyramid event's holds stand WITH Bly's crew at the ramp head and defend it (TBF #1055, from the zf-16 run for #1020).
--
-- zf-16 (live, #1020): the hold stood on the dais' foot (1887 1284 43.7) behind the crew, the freed crew (Bly, Weegli 7607, Raven, Murta,
-- Oro) fought the waves alone at the ramp head (1883-1891 1263-1273) and died there, Weegli with them; the party took 8 member deaths in the
-- run's back-off pause and the End Door gossip then found nobody to talk to (Weegli respawns in 5 h). Players do this event standing with
-- the crew and defending it, and Weegli must live for the door: owner's decision on #1055, the run PR that ships the crew-guard flag.
--
-- Both holds (leg 12 seq 17 and leg 13 seq 0) now stand at (1887.42 1268.07 42.03), a point of the navmesh route up the ramp that lies in the
-- middle of the crew's own points, with radius 8 (the circle reaches y 1260-1276: the landing and the top 6 yd of the ramp, not the whole
-- ramp, so the idle pull never walks the party into the stream as it did at zf-3 and zf-4 with radius 30). They also get flag 33554432
-- (kPlanFlagCrewGuard, DungeonPlanPolicy.h) with item 7607: a hostile unit on a friendly NPC of the event that stands within radius + 10 yd of the spot,
-- within 10 yd of that NPC, is fought at once wherever it stands in the read, the tank's fight leash lets it stand beside that fight, and Weegli (7607, the
-- key NPC) read dead or gone pauses the run at once with "Weegli Blastfuse is dead: the End Door cannot be opened (respawn in about 5 h)".
-- The flag is ignored by a run leader older than that PR (an unknown bit); the rows still stand on the crew.
--
-- Idempotent: two UPDATEs of the plan's own rows (x, y, z, radius, flags, item, comment; seq numbers and timeouts do not move).
-- Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `x` = 1887.420, `y` = 1268.070, `z` = 42.030, `radius` = 8, `flags` = 35651592, `item` = 7607,
`comment` = 'wait hold: with Bly''s crew at the ramp head, radius 8; the party defends the crew (flag 33554432, key NPC Weegli 7607); done when data 1 reads 3 or more (the script only raises it)'
WHERE `plan` = 'zulfarrak' AND `leg` = 12 AND `seq` = 17 AND `kind` = 'hold';

UPDATE `ai_dungeon_step` SET `x` = 1887.420, `y` = 1268.070, `z` = 42.030, `radius` = 8, `flags` = 35651592, `item` = 7607,
`comment` = 'wait hold: with Bly''s crew at the ramp head, radius 8; the party defends the crew (flag 33554432, key NPC Weegli 7607); fights waves 1 and 2, done when data 1 reads 7 or more (wave 3)'
WHERE `plan` = 'zulfarrak' AND `leg` = 13 AND `seq` = 0 AND `kind` = 'hold';
