-- The route updates that found changed rows and left them. A file that guards its plan rows on their content
-- (forever/tools/route_guard.py) writes its row here: `skipped` = 1 when the rows were not the expected ones, so it
-- changed nothing. The server names each skipped file when it loads the plans.
CREATE TABLE IF NOT EXISTS `ai_route_skip` (
  `file` varchar(128) NOT NULL,
  `map` int unsigned NOT NULL,
  `skipped` tinyint unsigned NOT NULL,
  `noted` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`file`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
