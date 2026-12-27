-- Leave more room for the first shot at the scorpids below the lip of the ramp.
UPDATE `ai_dungeon_step` SET `x` = -27.800, `y` = 316.300, `z` = -40.500
    WHERE `plan` = 'uldaman' AND `leg` = 7 AND `seq` = 4 AND `kind` = 'move';
