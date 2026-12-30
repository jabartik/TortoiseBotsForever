DELETE FROM `ai_boss_tactic`
WHERE `map` = 329 AND `boss_entry` = 10813 AND HEX(`kind`) = HEX('interrupt')
  AND `target_entry` = 0 AND `spell_id` = 12098 AND `hp_min` = 0 AND `hp_max` = 100
  AND `priority` = 0 AND `param` = 0 AND HEX(`burn_order`) = '' AND `bot_aura` = 0 AND HEX(`tactic_mode`) = ''
  AND `window_s` = 7 AND `cycle_spell` = 0 AND `cycle_s` = 0 AND `spot_x` = 0
  AND `spot_y` = 0 AND `spot_z` = 0 AND `healers` = 0
  AND HEX(`comment`) = HEX('Balnazzar: Sleep 12098 (SmartAI 10813)');
