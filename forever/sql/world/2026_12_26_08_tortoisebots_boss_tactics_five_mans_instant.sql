-- These spells land instantly. A cast reaction gives the party no time to move.
-- A row you changed is kept: every shipped value has to match.
DELETE FROM `ai_boss_tactic` WHERE `map` = 36 AND `boss_entry` = 646 AND `kind` = 'avoid_cast'
  AND `target_entry` = 0 AND `spell_id` = 6432 AND `hp_min` = 0 AND `hp_max` = 100
  AND `priority` = 0 AND `param` = 12 AND `burn_order` = '' AND `bot_aura` = 0 AND `tactic_mode` = ''
  AND `window_s` = 7 AND `cycle_spell` = 0 AND `cycle_s` = 0 AND `spot_x` = 0
  AND `spot_y` = 0 AND `spot_z` = 0 AND `healers` = 0
  AND `comment` = 'Mr. Smite: Smite Stomp 6432 bursts around him (SmartAI 646)';
DELETE FROM `ai_boss_tactic` WHERE `map` = 70 AND `boss_entry` = 7291 AND `kind` = 'avoid_cast'
  AND `target_entry` = 0 AND `spell_id` = 11969 AND `hp_min` = 0 AND `hp_max` = 100
  AND `priority` = 0 AND `param` = 12 AND `burn_order` = '' AND `bot_aura` = 0 AND `tactic_mode` = ''
  AND `window_s` = 7 AND `cycle_spell` = 0 AND `cycle_s` = 0 AND `spot_x` = 0
  AND `spot_y` = 0 AND `spot_z` = 0 AND `healers` = 0
  AND `comment` = 'Galgann Firehammer: Fire Nova 11969 (SmartAI 7291)';
