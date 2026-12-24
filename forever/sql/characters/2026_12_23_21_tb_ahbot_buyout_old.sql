-- TortoiseBots on ForeverCore: the auction-house buyer's journal is no longer used (TBF #1385).
--
-- A purchase is one database transaction now and nothing is kept about it, so the buyer does not read
-- `tortoise_bots_ahbot_buyout`. A row still in it is a purchase an older version had not finished; it stays as
-- `tortoise_bots_ahbot_buyout_old`, and the module settles it once at the next server start (TbHostAhBotOld.h),
-- recording the outcome in `tb_settled` (3: a game master decides):
--   SELECT * FROM `tortoise_bots_ahbot_buyout_old` WHERE `tb_settled` = 3 ORDER BY `created_at`;
--
-- Idempotent: the rename runs only while the journal exists under its old name and the new name is free. No row is
-- touched.

SET @tb_ahbot_old := (SELECT COUNT(*) = 1 FROM information_schema.TABLES
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout')
  AND (SELECT COUNT(*) = 0 FROM information_schema.TABLES
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_ahbot_buyout_old');
SET @tb_ahbot_old_sql := IF(@tb_ahbot_old,
  'RENAME TABLE `tortoise_bots_ahbot_buyout` TO `tortoise_bots_ahbot_buyout_old`',
  'SELECT 1');
PREPARE tb_ahbot_old_stmt FROM @tb_ahbot_old_sql;
EXECUTE tb_ahbot_old_stmt;
DEALLOCATE PREPARE tb_ahbot_old_stmt;
