-- Dungeon plans: `ai_dungeon_step.ledge`, an optional ledge line for a plan row (NULL = off).
--
-- A row names a world x/y segment "ax ay bx by" (whitespace or commas) in the new column; the near side is the left
-- side of the directed line a -> b. While the key TortoiseBots.Run.LedgeHold is on and that row's fight runs, no
-- member of the run moves past the line: a chase is cut, a target past it that cannot be reached from where the
-- member stands is held (ranged members keep casting, the tank keeps its taunt from the near side). NULL/empty
-- leaves the row unchanged. The loader selects the column, so ForeverCore needs it before any plan is read.
--
-- Idempotent (the ALTER runs only when the column is missing), and the module's own installer applies it from
-- forever/sql/world. Never edit this file once applied; add a newer migration.

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `ledge` varchar(64) DEFAULT NULL AFTER `object_state`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'ledge');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
