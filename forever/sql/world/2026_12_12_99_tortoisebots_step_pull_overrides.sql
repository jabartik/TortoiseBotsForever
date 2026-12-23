-- Dungeon plans: per-row pull settings and Lua hook rows (`ai_dungeon_step` nullable columns).
--
-- Every column defaults to NULL, which means the live tuning key or the run's ordinary value, so a plan that sets none
-- behaves exactly as before:
--   `stand_leash_yd`  stand-pull member leash (2-30 yd; rows with flag 8192): how close to the stand members are held
--   `step_off_yd`     how far the tank may stand off the stand before it is walked back (2-50 yd; flag 8192 rows)
--   `patrol_wait_s`   the patrol gate's wait on this row (0-3600 s; pull rows); a shorter timeout_s still caps it
--   `patrol_clear_yd` stand-pull patrol clearance (0-60 yd; flag 8192 rows); when set it wins over `param`
--   `pull_no_healer`  1 = this pull goes out without holding for the healer, 0 = hold (pull/boss rows)
--   `rest_hp_pct`     rest-before-pull start health percent (1-100; pull/boss rows)
--   `rest_mana_pct`   rest-before-pull start healer and other mana percent (1-100; pull/boss rows)
--   `hook`            the named Tortulua hook of a `lua` row (varchar(48), [a-z0-9_]); NULL on every other kind
--
-- ForeverCore applies this folder only, in file-name order, and reruns a changed file: this name sorts before every plan
-- file that uses the columns. The Turtle migrations add the same columns in their own folder. Idempotent: each column is
-- added through information_schema + PREPARE (MySQL 8 and MariaDB). Never edit this file once applied; add a newer
-- migration.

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
