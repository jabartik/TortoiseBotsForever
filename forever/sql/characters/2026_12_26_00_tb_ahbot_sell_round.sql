CREATE TABLE IF NOT EXISTS `tortoise_bots_ahbot_sell_round` (
  `house_id` int unsigned NOT NULL,
  `remaining` int unsigned NOT NULL,
  PRIMARY KEY (`house_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
