-- Dungeon plans: per-row pull settings and Lua hook rows (`ai_dungeon_step` nullable columns).
--
-- Every column defaults to NULL (the live tuning key or the run's ordinary value), so rows that set none behave as
-- before: stand_leash_yd, step_off_yd, patrol_wait_s, patrol_clear_yd, pull_no_healer, rest_hp_pct, rest_mana_pct, hook.
-- Idempotent: each column is added through information_schema + PREPARE (MySQL 8 and MariaDB). Never edit this file once
-- applied; add a newer migration.

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `stand_leash_yd` float DEFAULT NULL AFTER `door`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'stand_leash_yd');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `step_off_yd` float DEFAULT NULL AFTER `stand_leash_yd`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'step_off_yd');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `patrol_wait_s` smallint unsigned DEFAULT NULL AFTER `step_off_yd`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'patrol_wait_s');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `patrol_clear_yd` float DEFAULT NULL AFTER `patrol_wait_s`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'patrol_clear_yd');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `pull_no_healer` tinyint unsigned DEFAULT NULL AFTER `patrol_clear_yd`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'pull_no_healer');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `rest_hp_pct` tinyint unsigned DEFAULT NULL AFTER `pull_no_healer`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'rest_hp_pct');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `rest_mana_pct` tinyint unsigned DEFAULT NULL AFTER `rest_hp_pct`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'rest_mana_pct');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `ai_dungeon_step` ADD COLUMN `hook` varchar(48) DEFAULT NULL AFTER `rest_mana_pct`',
  'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'ai_dungeon_step' AND COLUMN_NAME = 'hook');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
