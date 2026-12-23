-- blackrock_depths: map 230, 10 legs, 973 steps, 257 pull groups, 970 unit rows
-- Blackrock Depths leg 1 seq 54/55 (TBF #1265, global steps 128/129 counted from 0): Pyromancer Loregrain 9024 moves
-- from his own pull row (seq 55) into the Emissaries' pull row (seq 54), 3.2 yd away. Seq 55 becomes a move row to the
-- point of the next row (seq 56), so no step number changes.
-- MEASURED in the event logs of six runs (2026-12-19 to 2026-12-22): the fight of seq 54 killed 9024 together with
-- both Emissaries every time, so seq 55 had nothing left to kill. In two of those runs later adds drew the party 65 yd
-- away, seq 55 could not get back within 60 yd, and it reported the dead pack as deferred ("1 pack left alive").
-- With 9024 in seq 54, that row is not cleared while he lives.
-- NOT PROVEN LIVE.
-- Counts: 973 steps and 970 unit rows unchanged, 258 -> 257 pull groups. A second run changes 0 rows.
-- Never edit once applied.
-- Guard: nothing is written unless both rows still are the pulls of 8913 and 9024 at their points (both counts 1).
START TRANSACTION;
SET @brd9024_emissaries := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 54 AND `kind` = 'pull' AND `entries` = '8913' AND ABS(`x` - 532.61) < 0.05 AND ABS(`y` - (-245.98)) < 0.05);
SET @brd9024_own := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 55 AND `kind` = 'pull' AND `entries` = '9024' AND ABS(`x` - 530.17) < 0.05 AND ABS(`y` - (-243.93)) < 0.05);
UPDATE `ai_dungeon_step_unit` SET `seq` = 54, `idx` = 2
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 55 AND `idx` = 0 AND `entry` = 9024 AND @brd9024_emissaries = 1 AND @brd9024_own = 1;
UPDATE `ai_dungeon_step` SET `entries` = '8913,9024',
    `comment` = 'pull group 7: the Emissaries 20047772/3 and Pyromancer Loregrain 20047898, who comes with them'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 54 AND `kind` = 'pull' AND @brd9024_emissaries = 1 AND @brd9024_own = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 572.0, `y` = -273.333, `z` = -42.998, `radius` = 0, `entries` = '',
    `comment` = 'spare row: keeps the leg 1 row count; 9024 is pulled with the row before'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 55 AND `kind` = 'pull' AND @brd9024_emissaries = 1 AND @brd9024_own = 1;
COMMIT;
