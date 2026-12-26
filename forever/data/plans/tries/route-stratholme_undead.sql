-- Trial for the played 446-step route. Back up the step and unit rows before applying.
-- A fit of 1 applies the trial. A fit of 0 leaves the rows as found. Reload with .tb plan reload.
-- Use .tb run start <leader> stratholme_undead from step A until step B.
-- A counts from 0. B counts from 1 and the run stops before that row.
--   Crossing patrols: A=70, B=85. Gather south of the crossing at (3564, -3438, 137.33).
--   Bait: A=179, B=182. Gather on the preceding stand at (3686, -3373, 129.41).
--   Trap and pack: A=278, B=291. Gather at the leg entrance (3882.67, -3541.33, 138.174).
-- Keep the patrols alive for their segments. Keep 10435 and the nearby 10406 and 10407 alive for the trap trial.
-- Record the crossing kills, the bait result and time, and the party's position and healer mana during the pack fight.
-- If the bait ends without a kill, record whether 10411 joins the following fight in a full run.
-- Restore the rows with the undo file and reload after the trial.

-- The fight point is 70% along the played walk from leg 2 seq 2 to seq 3, 44 yd from (3961, -3550).
-- Keep the firing stand. A refused ranged pull pauses here because walking into the pack can draw the nearby group.
START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000
    + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
    'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` IN (0,1,2)) =
    '365:782926605015';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'stratholme_undead' AND `leg` IN (0,1,2)) = '279:615952938990';
SELECT 'stratholme_undead' AS `route`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 120, `timeout_s` = 120
  WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `seq` = 65 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `x` = 3917.139, `y` = -3547.044, `z` = 134.976
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 8 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `x` = 3917.139, `y` = -3547.044, `z` = 134.976
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 9 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 83894400, `rest_mana_pct` = 100,
    `comment` = 'Shoot from the stand and fight back at the preceding rest point.'
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 11 AND @fit = 1;
DELETE FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'stratholme_undead' AND `leg` = 0 AND `seq` IN (77,82) AND @fit = 1;
COMMIT;
