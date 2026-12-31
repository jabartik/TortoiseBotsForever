INSERT INTO `ai_playerbot_texts` (`name`, `text`, `say_type`, `reply_type`,
    `text_loc1`, `text_loc2`, `text_loc3`, `text_loc4`, `text_loc5`, `text_loc6`, `text_loc7`, `text_loc8`)
SELECT 'party_chat_missing_water' AS `name`, 'I have no water. %restock' AS `text`,
    0 AS `say_type`, 0 AS `reply_type`, '' AS `text_loc1`, '' AS `text_loc2`, '' AS `text_loc3`, '' AS `text_loc4`,
    '' AS `text_loc5`, '' AS `text_loc6`, '' AS `text_loc7`, '' AS `text_loc8`
WHERE NOT EXISTS (
    SELECT 1 FROM `ai_playerbot_texts`
    WHERE `name` = 'party_chat_missing_water'
);
