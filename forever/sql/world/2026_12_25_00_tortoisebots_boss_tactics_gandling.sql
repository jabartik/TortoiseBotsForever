-- Gandling (Scholomance, map 289): gives him three boss-tactic rows. The tank leaves the Risen Guardians 11598 his portals
-- raise in the side rooms to the damage dealers; a guardian on the healer is killed first, else the nearest, with Gandling
-- himself at the same priority. Replaces any earlier rows for him; no plan row or step changes.
START TRANSACTION;
DELETE FROM `ai_boss_tactic` WHERE `map` = 289 AND `boss_entry` = 1853;
INSERT INTO `ai_boss_tactic` (`map`, `boss_entry`, `kind`, `target_entry`, `spell_id`, `priority`, `param`, `comment`) VALUES
  (289, 1853, 'tank_ignore', 11598, 0, 0, 0, 'Darkmaster Gandling: the tank stays on him, the Risen Guardians 11598 are the damage dealers'' own'),
  (289, 1853, 'kill_first', 11598, 0, 1, 0, 'Darkmaster Gandling: a Risen Guardian on the healer first, else the nearest'),
  (289, 1853, 'kill_first', 1853, 0, 1, 0, 'Darkmaster Gandling: himself, same priority as his guardians');
COMMIT;
