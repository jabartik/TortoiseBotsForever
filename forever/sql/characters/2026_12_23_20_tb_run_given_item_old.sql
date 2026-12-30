-- The items a dungeon run hands its bots live in memory only: the crash ledger ai_run_given_item is no longer read or
-- written. It is renamed, not dropped, so what an older version recorded stays for a GM to read; the items it lists
-- stay with their bots as their own soulbound items. Idempotent: the rename runs only while the old name exists and the
-- new one does not.

SET @tb_given := (SELECT COUNT(*) FROM information_schema.TABLES
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_run_given_item');

SET @tb_given_old := (SELECT COUNT(*) FROM information_schema.TABLES
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_run_given_item_old');

SET @s := IF(@tb_given = 1 AND @tb_given_old = 0,
  'RENAME TABLE `ai_run_given_item` TO `ai_run_given_item_old`',
  'DO 0');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
