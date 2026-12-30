-- TortoiseBotsForever: Uldaman after its regression run on core 0.1.43 (#1265)
-- A full rest comes before the ritual that wakes the four Stone Keepers (new row leg 10 seq 5; the ritual moves to seq 6):
-- the party went in with the healer half empty. uldaman 140 -> 141 steps, 63 pull groups, unit rows unchanged.
--
-- PROVEN (live): with this row the healer starts the event at 100 % mana. Level 47, steps 121 to the end: no death,
-- the last boss dead (one try).
-- NOT PROVEN: a safe fight at level 44. From step 98 to the end at 44: 4 deaths, the last boss dead. In two earlier tries
-- at 44 the event cost the tank once and failed once. The healer ran empty at the Stone Keepers at both levels.
-- NOT PROVEN: a full run from the entrance with this row.
-- Guards carry seq, kind, entry and coordinates (ABS(col - v) < 0.05, never = on FLOAT); a second run matches nothing and
-- the insert is ON DUPLICATE KEY UPDATE `seq` = `seq`. One transaction; never edit once applied.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `seq` = 6
  WHERE `plan` = 'uldaman' AND `leg` = 10 AND `seq` = 5 AND `kind` = 'ritual' AND `entry` = 130511 AND ABS(`x` - (104.800)) < 0.05 AND ABS(`y` - (272.500)) < 0.05 AND ABS(`z` - (-26.500)) < 0.05;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('uldaman', 10, 5, 'rest', 0, 104.800, 272.500, -26.500, 0, 0, 0, 1048576, 0, '', 'full rest before the four Stone Keepers')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
