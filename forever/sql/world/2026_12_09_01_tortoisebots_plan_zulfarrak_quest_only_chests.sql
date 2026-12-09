-- zulfarrak: the 31 chest steps of leg 11 (entry 128403) after the thirteenth live run (TBF #1008). At level 50 the loot code refuses every
-- one of them to a bot with no quest for it ("not-for-quest": the chest is quest-flagged, this bot lacks the quest), and each pause needed a
-- `tb run skip`: 31 helps. The refusal says nothing about the rest of the chest's contents, so the run leader acts on it only for a row the
-- plan marks as holding quest items only: flag 8388608 (kPlanFlagQuestOnlyOk) on top of the rows' flag 256 (gone is done) = 8388864. The
-- step is then offered to each living party bot in turn (a bot that holds the quest loots it) and counts as looted when every one answered
-- that the contents are quest-only. The chest's loot table is not in this repository: the zf-13 refusal at every one of these rows (a quest
-- object with no quest in the bot's log) is the evidence, and the rows stay item-less.
--
-- Idempotent: 31 UPDATEs of the plan's own rows. Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 9 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 12 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 15 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 18 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 21 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 24 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 27 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 30 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 33 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 36 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 39 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 42 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 45 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 48 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 51 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 54 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 57 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 60 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 63 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 66 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 69 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 72 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 75 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 78 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 81 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 84 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 87 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 90 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 93 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 96 AND `kind` = 'loot';
UPDATE `ai_dungeon_step` SET `flags` = 8388864 WHERE `plan` = 'zulfarrak' AND `leg` = 11 AND `seq` = 99 AND `kind` = 'loot';
