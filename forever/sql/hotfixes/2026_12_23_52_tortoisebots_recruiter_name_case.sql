-- The player-name token in the recruiter greetings (hotfixes database): $N -> $n.
-- The 1.60 client shows $N as the name in CAPITALS, $n as typed. 2026_11_25_02_tortoisebots_hire_recruiter_text.sql wrote $N and
-- no core file touches these rows, so every server has it. Only the recruiters' own ids; REPLACE() is case-sensitive; the guard
-- makes a second run change nothing.

UPDATE `broadcast_text` SET `Text` = REPLACE(`Text`, '$N', '$n'), `Text1` = REPLACE(`Text1`, '$N', '$n')
WHERE (`ID` BETWEEN 1000000 AND 1000054 OR `ID` BETWEEN 1000100 AND 1000154)
  AND (`Text` LIKE BINARY '%$N%' OR `Text1` LIKE BINARY '%$N%');
