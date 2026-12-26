-- These spells land instantly. A cast reaction gives the party no time to move.
DELETE FROM `ai_boss_tactic` WHERE `map` = 36 AND `boss_entry` = 646 AND `kind` = 'avoid_cast'
  AND `target_entry` = 0 AND `spell_id` = 6432 AND `hp_min` = 0 AND `hp_max` = 100;
DELETE FROM `ai_boss_tactic` WHERE `map` = 70 AND `boss_entry` = 7291 AND `kind` = 'avoid_cast'
  AND `target_entry` = 0 AND `spell_id` = 11969 AND `hp_min` = 0 AND `hp_max` = 100;
