-- TortoiseBots on ForeverCore: remember that the current guild farm zone paid.
--
-- The 20-minute dry rule and the "a few empty searches" exemption read this
-- flag. It used to be memory-only and only node errands set it, so a drop or
-- skin order lost its proof on a restart and could sit in a dry zone for the
-- whole worked hour (round 15: Wolffury 147 minutes at 1/10 Mageweave).
--
-- Existing rows take the 0 default: their next in-zone gain sets it.
--
-- Idempotent: the column is added once, asked from information_schema first
-- (MySQL has no ADD COLUMN IF NOT EXISTS).

SET @tb_have_farm_zone_gathered := (SELECT COUNT(*) FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'tortoise_bots_guild_order'
    AND COLUMN_NAME = 'farm_zone_gathered');

SET @s := IF(@tb_have_farm_zone_gathered = 0,
  'ALTER TABLE `tortoise_bots_guild_order` ADD COLUMN `farm_zone_gathered` tinyint unsigned NOT NULL DEFAULT ''0'' AFTER `giver_can_withdraw`',
  'DO 0');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
