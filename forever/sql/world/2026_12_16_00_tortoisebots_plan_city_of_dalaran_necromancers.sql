-- City of Dalaran (#1266). Each Kirin Tor Necromancer can raise two Skeletons
-- after 2-5 seconds and again every 13-16 seconds. Focus the summoner first
-- even when it joins a trash fight before the Atrexis row.
UPDATE `ai_dungeon_plan` SET `kill_first` = '269134'
WHERE `plan` = 'city_of_dalaran' AND `map` = 2959 AND `kill_first` = '';
