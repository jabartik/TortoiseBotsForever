-- TortoiseBots on ForeverCore: the way home of a bot on a test arena run.
--
-- `.tb arena` and `.tb spellcheck` send a pool bot to GM Island and back. The place it came from is stored here when the
-- run starts and removed when the bot is home again, so a bot that is saved on the island after a server stop or a logout
-- is sent home once at its next login.
--
-- The module creates this table itself the first time a run starts; a server whose database user may not create tables
-- needs this file applied by hand. Idempotent.

CREATE TABLE IF NOT EXISTS `tb_arena_home` (
  `guid` int unsigned NOT NULL,
  `map` int unsigned NOT NULL,
  `x` float NOT NULL,
  `y` float NOT NULL,
  `z` float NOT NULL,
  `o` float NOT NULL,
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8;
