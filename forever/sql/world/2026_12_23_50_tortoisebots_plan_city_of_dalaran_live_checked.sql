-- city_of_dalaran: the plan comment after the full runs to the end (TBF #1265).
-- Metadata only: the plan row's comment becomes "plan v1, live-checked". No step, leg, unit or boss row changes.
UPDATE `ai_dungeon_plan` SET `comment` = 'plan v1, live-checked' WHERE `plan` = 'city_of_dalaran';
