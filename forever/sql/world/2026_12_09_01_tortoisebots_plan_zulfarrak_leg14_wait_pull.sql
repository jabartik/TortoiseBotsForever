-- zulfarrak: the stairs-base wait (leg 14, the wait_clear after Nekrum and Sezz'ziz, step 259) guards a spawn no earlier row pulls
-- when the run starts past leg 10 (TBF #1034; zf-15, 2026-12-07, a run started at step 240).
--
-- What the live run showed. The wait's radius 35 at (1886 1215 9) holds the Witch Doctor spawn 20081543 (5650, 1863.11 1199.95 8.96,
-- random movement, 27 yd from the row) and the run paused four times with "waited 180 s; 5650 spawn 20081543 still alive at the spawn
-- this wait guards": the party stood idle at the foot of the stairs and never went for it, so the Weegli gossip (leg 15 seq 2, step 262)
-- was never reached. Leg 10 seq 17 ("pull group 1") is the row that pulls this spawn, so a run from the start never meets the pause;
-- a run begun at step 240 (leg 12 seq 2) leaves legs 0-11 uncleared and the pack alive behind the wait. A wait_clear never pulls what
-- it guards (it holds until the guarded spawn dies on its own), so the spawn must be owned by a row that comes before it.
--
-- Leg 14 is written again with one new row, nothing else of its route, boss or wait: a pull row (seq 2, the same point, radius
-- and entry as leg 10 seq 17) for the Witch Doctor, right before the wait, that the wait then finds dead. After a full run it is a
-- cleared pack (the pack-cleared gate reads the spawn by id: dead is positive evidence), a short walk to the point and back; after a
-- run begun past leg 10 it kills the pack the wait would have paused on. The wait moves from seq 2 to seq 3 with its text unchanged.
-- Pull point: no unowned hostile within 16.5 yd of it (the nearest is the scarab 7269 at 18 yd and a Blood Drinker 5649 at 20.8 yd,
-- both further than the joiner rule's reach); the party fights it from the foot of the stairs' flat ground, 26 yd from Nekrum's spot.
--
-- Idempotent: the leg 14 step and unit rows are deleted and written again in one transaction. Only leg 14 is written, keyed by
-- leg/seq, so it merges with the leg 8 pull (TBF #941), the chests (TBF #1008) and the Weegli gossip row (TBF #1018).
-- Never edit this file once applied; add a newer migration.

START TRANSACTION;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'zulfarrak' AND `leg` = 14;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'zulfarrak' AND `leg` = 14;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('zulfarrak', 14, 0, 'move', 0, 1885, 1232, 12.600, 0, 0, 0, 0, 0, '', 'to'),
('zulfarrak', 14, 1, 'boss', 7275, 1889.230, 1207.720, 8.870, 0, 0, 0, 0, 0, '7796', 'boss'),
('zulfarrak', 14, 2, 'pull', 0, 1863.110, 1199.950, 9, 15.000, 0, 0, 0, 0, '5650', 'pull the Witch Doctor spawn 20081543 that the wait below guards: a run begun past leg 10 never pulled it (leg 10 seq 17 does in a full run)'),
('zulfarrak', 14, 3, 'wait_clear', 0, 1886, 1215, 9, 35, 0, 0, 0, 180, '', 'wait until no hostile: Nekrum and Sezz''ziz are dead but a Sandfury troll of wave 3 still lives at the foot of the stairs: the event (Bly''s menu, Weegli''s door) ends only when every unit of wave 3 is dead.');

INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`) VALUES
('zulfarrak', 14, 2, 0, 5650, 1863.110, 1199.950, 8.960, 'pack', '');
COMMIT;
