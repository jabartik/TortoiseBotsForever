-- TortoiseBots on ForeverCore: the items a dungeon run gives, in ai_run_given_item.
--
-- `left_count` is how many of the stack are still the run's: loot of the same item can join the stack, and only the
-- run's own, not yet used, are taken back. 0 (a row from before this column) means the whole item is the run's.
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
