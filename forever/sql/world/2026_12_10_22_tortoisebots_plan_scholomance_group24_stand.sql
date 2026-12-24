-- scholomance: map 289, 11 legs, 623 steps, 124 pull groups, 353 unit rows
--
-- The plain pull of group 24 (seq 52) ran onto the Risen Protector 10487 at its spawn (259.834 164.623), 16-23 yd from
-- group 25 and inside its reach; live run scholo-full4-0036 woke groups 25, 26 and 27-29 there, wiped twice and paused
-- twice at step 40. The seq 51 move goes to 260.500 140.000 109.900, on the hall floor between the seq 45 stand and the
-- old point: 24.6 yd flat from the Protector, 24.8-35.4 yd from the units of groups 25 and 26, 41.7 yd from Necrofiend
-- 11551 of seq 58, and 22 yd 3D or more from every map 289 creature that no earlier pull row owns. The seq 52 point,
-- radius, entries and unit row keep their values; only param and flags change.
--
-- Idempotent: keyed by (plan, leg, seq); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 260.500, `y` = 140.000, `z` = 109.900,
`comment` = 'pull group 24 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 51 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `param` = 30, `flags` = 8192,
`comment` = 'pull group 24; stand pull from seq 51'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 52 AND `kind` = 'pull';
COMMIT;
