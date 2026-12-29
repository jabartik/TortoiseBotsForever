CREATE TABLE IF NOT EXISTS `tb_character_row_audit` (
  `batch` char(48) CHARACTER SET ascii NOT NULL,
  `row_table` varchar(48) CHARACTER SET ascii NOT NULL,
  `guid` bigint unsigned NOT NULL,
  `row_key` varbinary(128) NOT NULL,
  `gold` bigint unsigned NOT NULL,
  `items` bigint unsigned NOT NULL,
  `guild` bigint unsigned NOT NULL,
  PRIMARY KEY (`batch`, `row_table`, `guid`, `row_key`)
) ENGINE=InnoDB;
