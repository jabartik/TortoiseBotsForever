-- Stay on Atrexis's island for the Fallen Mage pull to avoid crossing the west bank twice.
UPDATE `ai_dungeon_step` SET `x` = 233, `y` = 316, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 0 AND `kind` = 'move';
