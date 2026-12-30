-- the_drowned_city: the plan comment after full run 4 (level 60, TBF #1265, 2026-12-20).
-- Metadata only: the plan row's comment becomes "plan v1, live-checked". No step, leg, unit or boss row changes.
UPDATE `ai_dungeon_plan` SET `comment` = 'plan v1, live-checked' WHERE `plan` = 'the_drowned_city';
