-- the_drowned_city: map 2970, 5 legs, 160 steps, 59 pull groups, 209 unit rows
-- The partial path to group 7 climbs from the ramp foot to the deck above the party.
-- Use the last lower-floor point on that path as the firing stand.
START TRANSACTION;

SET @drc_lower_stand := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` = 37 AND `kind` = 'pull'
    AND ABS(`x` - (-13065.3)) < 0.005 AND ABS(`y` - 2666.94) < 0.005 AND ABS(`z` - (-7.07)) < 0.005
    AND ABS(`radius` - 10) < 0.005 AND `entries` = '259987' AND `comment` = 'pull group 7'
    AND `flags` = 0 AND `item` = 0 AND `param` = 0 AND `entry` = 0 AND `door` = 0 AND `timeout_s` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL AND `patrol_wait_s` IS NULL
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @drc_lower_stand := @drc_lower_stand = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
       WHERE `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` >= 37) = 7
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
       WHERE `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 37 AND 43) = 7
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
       WHERE `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` >= 44) = 0;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 37 AND 43;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 100
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 37 AND 43;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 137 AND 143;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 99
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` BETWEEN 137 AND 143;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `comment`)
  SELECT 'the_drowned_city', 2, 37, 'move', -13078.93, 2666.67, -29.42, 'via: group 7 lower stand'
  FROM DUAL WHERE @drc_lower_stand = 1;
UPDATE `ai_dungeon_step` SET `flags` = 16785408, `step_off_yd` = 4.0
  WHERE @drc_lower_stand = 1 AND `plan` = 'the_drowned_city' AND `leg` = 2 AND `seq` = 38;

COMMIT;
