-- Spawn 20027508 was out of sight at the north stand and joined combat on the walk to the next stand.
UPDATE `ai_dungeon_step`
SET `x` = 13.000, `y` = 247.500, `z` = -34.400
WHERE `plan` = 'uldaman' AND `leg` = 9 AND `seq` = 9 AND `kind` = 'move'
  AND ABS(`x` - 13.125) < 0.000001 AND ABS(`y` - 268.000) < 0.000001 AND ABS(`z` - (-35.784)) < 0.000001;
