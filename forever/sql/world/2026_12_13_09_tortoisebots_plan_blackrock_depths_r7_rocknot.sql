-- blackrock_depths: map 230, 10 legs, 932 steps, 251 pull groups, 936 unit rows
-- Blackrock Depths round 7 (owner decision 2026-12-13, GM check brd-rocknot): the party opens the Grim Guzzler bar door through
--   Rocknot's Ale instead of killing Plugger Spazzring (his death turns the bar hostile and despawns Rocknot).
-- Leg 7 seq 28 (was boss 9499 Plugger): a quest row at Private Rocknot 9503: three hand-ins of quest 4295, 2 Dark Iron Ale Mug
--   11325 each (6 bought from Plugger 9499, the vendor), then the Bar Door 170571 must read state 2 (GO_STATE_DESTROYED; the core
--   script breaks the keg about 50 s after the third hand-in) within 180 s. Its pinned Plugger unit row is removed.
-- Leg 7 seq 29 (was wait_object 170571 param 1, a state the door never reads): waits for state 2 at the door, 60 s.
-- Leg 7 seq 30 (boss Phalanx 9502, hostile once the keg breaks) is unchanged.
-- Needs the quest step's columns (2026_12_13_00_tortoisebots_step_quest.sql) and its run code (TortoiseBots.Run.QuestSteps = 1).
-- Idempotent: every row is keyed by plan, leg and seq. Never edit this file once applied; add a newer migration.
START TRANSACTION;
UPDATE `ai_dungeon_step` SET `kind` = 'quest', `entry` = 9503, `x` = 891.198, `y` = -197.924, `z` = -43.620, `radius` = 0.000, `item` = 4295, `param` = 3, `flags` = 0, `timeout_s` = 180, `entries` = '', `comment` = 'Rocknot''s Ale 4295 x3 (2 mugs 11325 each from Plugger 9499) opens the Bar Door 170571 (brd-rocknot)', `door` = 170571, `vendor` = 9499, `vendor_item` = 11325, `vendor_count` = 6, `object_state` = 2 WHERE `plan` = 'blackrock_depths' AND `leg` = 7 AND `seq` = 28;
UPDATE `ai_dungeon_step` SET `kind` = 'wait_object', `entry` = 170571, `x` = 870.693, `y` = -228.936, `z` = -43.751, `radius` = 0.000, `item` = 0, `param` = 2, `flags` = 0, `timeout_s` = 60, `entries` = '', `comment` = 'the Bar Door reads state 2 (destroyed: open for good) after Rocknot''s keg', `door` = 0 WHERE `plan` = 'blackrock_depths' AND `leg` = 7 AND `seq` = 29;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 7 AND `seq` = 28;
COMMIT;
