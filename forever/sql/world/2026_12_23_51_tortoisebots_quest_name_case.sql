-- The player-name token in the hire contract quests (100050-100055): $N -> $n.
-- The 1.60 client shows $N as the name in CAPITALS, $n as typed. 2026_11_25_02_tortoisebots_hire_contracts.sql wrote $N. A
-- server updated from an older release already shows $n there (the core's 2026_11_29_81 name-token file ran after it); a
-- fresh install ran that file first and still has $N. REPLACE() is case-sensitive; the guard makes a second run change nothing.

UPDATE `quest_request_items` SET `CompletionText` = REPLACE(`CompletionText`, '$N', '$n')
WHERE `ID` BETWEEN 100050 AND 100055 AND `CompletionText` LIKE BINARY '%$N%';
