-- Party chat lines (player-led findings, 24 Dec): the rows the host party chat tick, the loot line and the release
-- and handout replies read from `ai_playerbot_texts` by name. English text in the `text` cell, the eight locale
-- cells empty (the lines are sent in English).
-- A row is inserted only when its name is absent, so re-application adds nothing and a server's own row (even with an
-- edited text) is never overwritten. Read when the bot engine loads its configuration; TortoiseBots.PartyChat.Enable
-- defaults off and switches only these texts (the item-leaving loot rule follows the bots' loot behaviour).

INSERT INTO `ai_playerbot_texts` (`name`, `text`, `say_type`, `reply_type`, `text_loc1`, `text_loc2`, `text_loc3`, `text_loc4`, `text_loc5`, `text_loc6`, `text_loc7`, `text_loc8`)
SELECT `seed`.`name`, `seed`.`text`, `seed`.`say_type`, `seed`.`reply_type`, `seed`.`text_loc1`, `seed`.`text_loc2`, `seed`.`text_loc3`, `seed`.`text_loc4`, `seed`.`text_loc5`, `seed`.`text_loc6`, `seed`.`text_loc7`, `seed`.`text_loc8`
FROM (
	SELECT 'party_chat_drink' AS `name`, 'Drinking, %mana mana, wait for me please.' AS `text`, 0 AS `say_type`, 0 AS `reply_type`, '' AS `text_loc1`, '' AS `text_loc2`, '' AS `text_loc3`, '' AS `text_loc4`, '' AS `text_loc5`, '' AS `text_loc6`, '' AS `text_loc7`, '' AS `text_loc8`
	UNION ALL SELECT 'party_chat_healer_oom', 'I am almost out of mana.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_ready', 'Ready.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_other_drink', 'Drinking, %mana mana, wait for me please.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_death_down', '%name is down.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_death_nobody', '%name is down and nobody here can raise them.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_loot_took', 'I took %item. If it is used on an object, type ''.bot use %bot'' and I will use it.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_release_entrance', 'I will come back from the entrance.', 0, 0, '', '', '', '', '', '', '', ''
	UNION ALL SELECT 'party_chat_handout', 'Handing out %item.', 0, 0, '', '', '', '', '', '', '', ''
) AS `seed`
WHERE NOT EXISTS (
	SELECT 1 FROM `ai_playerbot_texts` `have`
	WHERE `have`.`name` = `seed`.`name`
);
