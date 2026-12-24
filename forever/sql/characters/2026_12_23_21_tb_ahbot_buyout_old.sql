-- TortoiseBots on ForeverCore: renames the auction-house buyer's old journal `tortoise_bots_ahbot_buyout` to
-- `tortoise_bots_ahbot_buyout_old` (TBF #1385). `tb_settled` marks a row left for a game master (3):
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
