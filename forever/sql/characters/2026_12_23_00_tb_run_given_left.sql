-- TortoiseBots on ForeverCore: the run's potion stacks in ai_run_given_item (TortoiseBots.Run.StockPotions).
--
-- `left_count` is how many potions of that stack are still the run's: loot of the same potion can join the stack, and
-- only the run's own, not yet drunk, are taken back. 0 (every other row) means the whole item is the run's.
--
-- Idempotent: the column is added once, asked from information_schema first
-- (MySQL has no ADD COLUMN IF NOT EXISTS).

SET @tb_have_left_count := (SELECT COUNT(*) FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_run_given_item'
    AND COLUMN_NAME = 'left_count');

SET @s := IF(@tb_have_left_count = 0,
  'ALTER TABLE `ai_run_given_item` ADD COLUMN `left_count` int unsigned NOT NULL DEFAULT ''0'' AFTER `item`',
  'DO 0');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
