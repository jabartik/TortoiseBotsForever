-- scholomance: map 289, 11 legs, 623 steps, 124 pull groups, 353 unit rows
--
-- The plain pull of group 10 ran from seq 22 (220.0 38.0), 21.0 and 22.3 yd from its two units, so its fight stood 17-21 yd
-- from the leg-3 packs (seq 3/38 and seq 3/39) that the plan pulls much later; live run scholo-full3b-2300 took Spectral
-- Researcher 10499 of seq 3/39 with the Neophytes/Acolytes and a Blood Steward, wiped twice and paused twice at step 16.
-- The seq 22 move goes to the already walked seq 21 point (231.200 43.200 115.756): 23.3 and 25.4 yd flat from group 10's
-- two units, 37.7 yd or more from every unit of the two leg-3 packs, and 22 yd 3D or more from every map 289 creature that
-- no earlier pull row owns. The seq 23 point, radius, entries and unit rows keep their values; only param and flags change.
--
-- Idempotent: keyed by (plan, leg, seq); never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = 231.200, `y` = 43.200, `z` = 115.756,
`comment` = 'pull group 10 stand'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 22 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `param` = 30, `flags` = 8192,
`comment` = 'pull group 10; stand pull from seq 22'
WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 23 AND `kind` = 'pull';
COMMIT;
