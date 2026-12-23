-- TortoiseBots on ForeverCore: which server start wrote a row of the run's give ledger and of the auction journal.
--
-- Rows of an earlier start are settled once, at world startup. `stamp` is the writing server's start time; in the
-- auction journal 1 marks a sale kept open for its payout and 2 a sale that is never paid automatically. `paid` in the
-- auction journal records the payouts proven so far (1 the seller, 2 the outbid bidder), so none is made twice.
--
-- The module adds the column itself at startup when it is missing and its database user may alter tables.
-- Idempotent: each column is added once, asked from information_schema first, and only where its table exists
-- (MySQL has no ADD COLUMN IF NOT EXISTS).

SET @tb_stamp_run := (SELECT IF(
  (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_run_given_item') = 1
  AND (SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_run_given_item'
       AND COLUMN_NAME = 'stamp') = 0,
  'ALTER TABLE `ai_run_given_item` ADD COLUMN `stamp` bigint unsigned NOT NULL DEFAULT ''0''', 'DO 0'));
PREPARE stmt FROM @tb_stamp_run;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @tb_stamp_sale := (SELECT IF(
  (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout') = 1
  AND (SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout'
       AND COLUMN_NAME = 'stamp') = 0,
  'ALTER TABLE `tortoise_bots_ahbot_buyout` ADD COLUMN `stamp` bigint unsigned NOT NULL DEFAULT ''0''', 'DO 0'));
PREPARE stmt FROM @tb_stamp_sale;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @tb_paid_sale := (SELECT IF(
  (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout') = 1
  AND (SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout'
       AND COLUMN_NAME = 'paid') = 0,
  'ALTER TABLE `tortoise_bots_ahbot_buyout` ADD COLUMN `paid` tinyint unsigned NOT NULL DEFAULT ''0''', 'DO 0'));
PREPARE stmt FROM @tb_paid_sale;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
