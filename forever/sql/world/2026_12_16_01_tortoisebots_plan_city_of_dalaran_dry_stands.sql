-- City of Dalaran (#1266). Run 2 paused at step 17 on the approach to the island.
-- Map 2959 tile 31_31 has shallow channels between the raised banks (floor 58.59).
-- Stop on the banks and cross the island in both directions, keeping the rest with its move.
START TRANSACTION;

UPDATE `ai_dungeon_step` SET `x` = 214, `y` = 325, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 0 AND `seq` = 12 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 214, `y` = 325, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 0 AND `seq` = 13 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `x` = 215, `y` = 312.2, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 0 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 236, `y` = 323, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 2 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 238.5, `y` = 299, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 5 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 250, `y` = 278, `z` = 62.7
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 6 AND `kind` = 'move';
-- The Tome carrier walks to the circle. Keep the clear check and cast together above the object origin.
UPDATE `ai_dungeon_step` SET `z` = 58.9
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 16 AND `kind` = 'wait_clear';
UPDATE `ai_dungeon_step` SET `z` = 58.9
WHERE `plan` = 'city_of_dalaran' AND `leg` = 1 AND `seq` = 18 AND `kind` = 'use_item_at';

UPDATE `ai_dungeon_step` SET `x` = 252, `y` = 280, `z` = 61.5
WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 4 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 238.5, `y` = 299, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 5 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 236, `y` = 323, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 6 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `x` = 214, `y` = 325, `z` = 58.8
WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 7 AND `kind` = 'move';
-- Raise below-floor city and parlor approaches to the local walk surface without shifting X/Y.
UPDATE `ai_dungeon_step` SET `z` = 88.3
WHERE `plan` = 'city_of_dalaran' AND `leg` = 2 AND `seq` = 20 AND `kind` = 'move';


UPDATE `ai_dungeon_step` SET `z` = 96.4
WHERE `plan` = 'city_of_dalaran' AND `leg` = 4 AND `seq` = 3 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 107.1
WHERE `plan` = 'city_of_dalaran' AND `leg` = 4 AND `seq` = 18 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 107.4
WHERE `plan` = 'city_of_dalaran' AND `leg` = 4 AND `seq` = 19 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 107.7
WHERE `plan` = 'city_of_dalaran' AND `leg` = 4 AND `seq` = 21 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 107.7
WHERE `plan` = 'city_of_dalaran' AND `leg` = 4 AND `seq` = 22 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `z` = 107.2
WHERE `plan` = 'city_of_dalaran' AND `leg` = 5 AND `seq` = 0 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 103
WHERE `plan` = 'city_of_dalaran' AND `leg` = 5 AND `seq` = 16 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 103
WHERE `plan` = 'city_of_dalaran' AND `leg` = 5 AND `seq` = 17 AND `kind` = 'rest';

UPDATE `ai_dungeon_step` SET `z` = 98.5
WHERE `plan` = 'city_of_dalaran' AND `leg` = 6 AND `seq` = 5 AND `kind` = 'move';

UPDATE `ai_dungeon_step` SET `z` = 96.6
WHERE `plan` = 'city_of_dalaran' AND `leg` = 7 AND `seq` = 0 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 91
WHERE `plan` = 'city_of_dalaran' AND `leg` = 7 AND `seq` = 7 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 90.7
WHERE `plan` = 'city_of_dalaran' AND `leg` = 7 AND `seq` = 8 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `z` = 111.6
WHERE `plan` = 'city_of_dalaran' AND `leg` = 7 AND `seq` = 12 AND `kind` = 'move';

COMMIT;
