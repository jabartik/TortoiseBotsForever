-- The boss plans a player set (the addon's Boss plans view, `.bot tactics`): one row per account, map and boss.
--
-- `boss` is the boss's plan key: its creature entry, or the first entry of a fight with several bosses. `plan` is the
-- stored text of the plan, only what differs from the default (`kill=adds;aoe=none;fear=never;cc=never;spot=x,y,z`, or
-- `kill=custom;order=entry,entry`); a part this build does not know is ignored. The default tactic rows are never
-- touched: a reset only deletes the row.
--
-- Loaded once at startup and kept in memory; the module creates this table itself when its database user may.

CREATE TABLE IF NOT EXISTS `tortoise_bots_boss_plan` (
  `account` int unsigned NOT NULL,
  `map` int unsigned NOT NULL,
  `boss` int unsigned NOT NULL,
  `plan` varchar(255) NOT NULL DEFAULT '',
  PRIMARY KEY (`account`, `map`, `boss`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8;
