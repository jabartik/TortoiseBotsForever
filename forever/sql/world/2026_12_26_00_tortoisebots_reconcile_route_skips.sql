-- These routes could be installed before the updater recorded their results.
-- Use the stored coordinate values so a small edit still keeps its skip notice.
START TRANSACTION;

SET @lbrs_route := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'lower_blackrock_spire') = '535:1153542972501';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'lower_blackrock_spire') = '348:745153813154';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`),
  QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'lower_blackrock_spire') = '1:2210283894';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, QUOTE(`name`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg`
  WHERE `plan` = 'lower_blackrock_spire') = '8:18307216615';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg_need`
  WHERE `plan` = 'lower_blackrock_spire') = '0:0';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `entry`, QUOTE(`name`)), 256))), 0))
  FROM `ai_dungeon_boss`
  WHERE `map` = 229
    AND `entry` IN (9196,9236,9237,9568,9736,10220,10268,10596)) = '8:17014786477';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, `anchor`, HEX(ST_AsWKB(POINT(`anchor_x`, 0))),
  HEX(ST_AsWKB(POINT(`anchor_y`, 0))), HEX(ST_AsWKB(POINT(`anchor_r`, 0))), QUOTE(`role`),
  `window_spell`, `aura`, `side`, `seq`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`dx`, 0))),
  HEX(ST_AsWKB(POINT(`dy`, 0))), `slots`, `hold_ms`, `release_anchor`, QUOTE(`window_signal`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_stand`
  WHERE `map` = 229
    AND `boss_entry` IN (9196,9236,9237,9568,9736,10220,10268,10596)) = '0:0';
SET @lbrs_route := @lbrs_route = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, QUOTE(`kind`), `target_entry`, `spell_id`, `priority`, HEX(ST_AsWKB(POINT(`param`, 0))),
  QUOTE(`burn_order`), `hp_min`, `hp_max`, `bot_aura`, QUOTE(`tactic_mode`), HEX(ST_AsWKB(POINT(`window_s`, 0))),
  `cycle_spell`, HEX(ST_AsWKB(POINT(`cycle_s`, 0))), HEX(ST_AsWKB(POINT(`spot_x`, 0))),
  HEX(ST_AsWKB(POINT(`spot_y`, 0))), HEX(ST_AsWKB(POINT(`spot_z`, 0))), `healers`,
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_tactic`
  WHERE `map` = 229
    AND `boss_entry` IN (9196,9236,9237,9568,9736,10220,10268,10596)) = '0:0';
UPDATE `ai_route_skip` SET `skipped` = 0
  WHERE `file` = '2026_12_25_10_tortoisebots_plan_lower_blackrock_spire_route_1225.sql'
    AND `skipped` = 1 AND @lbrs_route = 1;

SET @g_scholoroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'scholomance') = '542:1138748937693';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'scholomance') = '281:636106264111';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`),
  QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'scholomance') = '1:971672932';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, QUOTE(`name`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg`
  WHERE `plan` = 'scholomance') = '11:19155269323';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg_need`
  WHERE `plan` = 'scholomance') = '0:0';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `entry`, QUOTE(`name`)), 256))), 0))
  FROM `ai_dungeon_boss`
  WHERE `map` = 289
    AND `entry` IN (1853,10432,10502,10503,10504,10505,10507,10508,10901,11261,11622)) = '11:26292132373';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, `anchor`, HEX(ST_AsWKB(POINT(`anchor_x`, 0))),
  HEX(ST_AsWKB(POINT(`anchor_y`, 0))), HEX(ST_AsWKB(POINT(`anchor_r`, 0))), QUOTE(`role`),
  `window_spell`, `aura`, `side`, `seq`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`dx`, 0))),
  HEX(ST_AsWKB(POINT(`dy`, 0))), `slots`, `hold_ms`, `release_anchor`, QUOTE(`window_signal`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_stand`
  WHERE `map` = 289
    AND `boss_entry` IN (1853,10432,10502,10503,10504,10505,10507,10508,10901,11261,11622))
  = '30:55953477995';
SET @g_scholoroute := @g_scholoroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, QUOTE(`kind`), `target_entry`, `spell_id`, `priority`, HEX(ST_AsWKB(POINT(`param`, 0))),
  QUOTE(`burn_order`), `hp_min`, `hp_max`, `bot_aura`, QUOTE(`tactic_mode`), HEX(ST_AsWKB(POINT(`window_s`, 0))),
  `cycle_spell`, HEX(ST_AsWKB(POINT(`cycle_s`, 0))), HEX(ST_AsWKB(POINT(`spot_x`, 0))),
  HEX(ST_AsWKB(POINT(`spot_y`, 0))), HEX(ST_AsWKB(POINT(`spot_z`, 0))), `healers`,
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_tactic`
  WHERE `map` = 289
    AND `boss_entry` IN (1853,10432,10502,10503,10504,10505,10507,10508,10901,11261,11622))
  = '11:13888843243';
UPDATE `ai_route_skip` SET `skipped` = 0
  WHERE `file` = '2026_12_25_11_tortoisebots_plan_scholomance_route_1225.sql'
    AND `skipped` = 1 AND @g_scholoroute = 1;

SET @g_sfkroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep') = '309:678937945200';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'shadowfang_keep') = '138:279887574058';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`),
  QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'shadowfang_keep') = '1:3179142415';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, QUOTE(`name`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg`
  WHERE `plan` = 'shadowfang_keep') = '10:16927514508';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg_need`
  WHERE `plan` = 'shadowfang_keep') = '0:0';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `entry`, QUOTE(`name`)), 256))), 0))
  FROM `ai_dungeon_boss`
  WHERE `map` = 33
    AND `entry` IN (3886,3887,3914,3927,4274,4275,4278,4279)) = '8:20533023703';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, `anchor`, HEX(ST_AsWKB(POINT(`anchor_x`, 0))),
  HEX(ST_AsWKB(POINT(`anchor_y`, 0))), HEX(ST_AsWKB(POINT(`anchor_r`, 0))), QUOTE(`role`),
  `window_spell`, `aura`, `side`, `seq`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`dx`, 0))),
  HEX(ST_AsWKB(POINT(`dy`, 0))), `slots`, `hold_ms`, `release_anchor`, QUOTE(`window_signal`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_stand`
  WHERE `map` = 33
    AND `boss_entry` IN (3886,3887,3914,3927,4274,4275,4278,4279)) = '0:0';
SET @g_sfkroute := @g_sfkroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, QUOTE(`kind`), `target_entry`, `spell_id`, `priority`, HEX(ST_AsWKB(POINT(`param`, 0))),
  QUOTE(`burn_order`), `hp_min`, `hp_max`, `bot_aura`, QUOTE(`tactic_mode`), HEX(ST_AsWKB(POINT(`window_s`, 0))),
  `cycle_spell`, HEX(ST_AsWKB(POINT(`cycle_s`, 0))), HEX(ST_AsWKB(POINT(`spot_x`, 0))),
  HEX(ST_AsWKB(POINT(`spot_y`, 0))), HEX(ST_AsWKB(POINT(`spot_z`, 0))), `healers`,
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_tactic`
  WHERE `map` = 33
    AND `boss_entry` IN (3886,3887,3914,3927,4274,4275,4278,4279)) = '1:4286810451';
UPDATE `ai_route_skip` SET `skipped` = 0
  WHERE `file` = '2026_12_25_12_tortoisebots_plan_shadowfang_keep_route_1225.sql'
    AND `skipped` = 1 AND @g_sfkroute = 1;

SET @g_bfdroute := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))),
  HEX(ST_AsWKB(POINT(`radius`, 0))), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(HEX(ST_AsWKB(POINT(`stand_leash_yd`, 0))), 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`step_off_yd`, 0))), 'N'), IFNULL(`patrol_wait_s`, 'N'),
  IFNULL(HEX(ST_AsWKB(POINT(`patrol_clear_yd`, 0))), 'N'), IFNULL(`pull_no_healer`, 'N'),
  IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'blackfathom_deeps') = '394:877392639097';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, HEX(ST_AsWKB(POINT(`x`, 0))),
  HEX(ST_AsWKB(POINT(`y`, 0))), HEX(ST_AsWKB(POINT(`z`, 0))), QUOTE(`role`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'blackfathom_deeps') = '196:394232848920';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `map`, QUOTE(`cc_priority`), QUOTE(`cc_always`), QUOTE(`kill_first`), QUOTE(`cc_never`),
  QUOTE(`interrupt_spells`), QUOTE(`source`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_plan`
  WHERE `plan` = 'blackfathom_deeps') = '1:3960437537';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, QUOTE(`name`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg`
  WHERE `plan` = 'blackfathom_deeps') = '7:11470563845';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `item`, `mode`, `pick`, `object`, QUOTE(`name`), QUOTE(`how`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_leg_need`
  WHERE `plan` = 'blackfathom_deeps') = '0:0';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `entry`, QUOTE(`name`)), 256))), 0))
  FROM `ai_dungeon_boss`
  WHERE `map` = 48
    AND `entry` IN (4829,4830,4831,4832,4887,6243)) = '6:9746401468';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, `anchor`, HEX(ST_AsWKB(POINT(`anchor_x`, 0))),
  HEX(ST_AsWKB(POINT(`anchor_y`, 0))), HEX(ST_AsWKB(POINT(`anchor_r`, 0))), QUOTE(`role`),
  `window_spell`, `aura`, `side`, `seq`, HEX(ST_AsWKB(POINT(`x`, 0))), HEX(ST_AsWKB(POINT(`y`, 0))),
  HEX(ST_AsWKB(POINT(`z`, 0))), HEX(ST_AsWKB(POINT(`dx`, 0))),
  HEX(ST_AsWKB(POINT(`dy`, 0))), `slots`, `hold_ms`, `release_anchor`, QUOTE(`window_signal`),
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_stand`
  WHERE `map` = 48
    AND `boss_entry` IN (4829,4830,4831,4832,4887,6243)) = '0:0';
SET @g_bfdroute := @g_bfdroute = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  `map`, `boss_entry`, QUOTE(`kind`), `target_entry`, `spell_id`, `priority`, HEX(ST_AsWKB(POINT(`param`, 0))),
  QUOTE(`burn_order`), `hp_min`, `hp_max`, `bot_aura`, QUOTE(`tactic_mode`), HEX(ST_AsWKB(POINT(`window_s`, 0))),
  `cycle_spell`, HEX(ST_AsWKB(POINT(`cycle_s`, 0))), HEX(ST_AsWKB(POINT(`spot_x`, 0))),
  HEX(ST_AsWKB(POINT(`spot_y`, 0))), HEX(ST_AsWKB(POINT(`spot_z`, 0))), `healers`,
  QUOTE(`comment`)), 256))), 0))
  FROM `ai_boss_tactic`
  WHERE `map` = 48
    AND `boss_entry` IN (4829,4830,4831,4832,4887,6243)) = '2:7615068277';
UPDATE `ai_route_skip` SET `skipped` = 0
  WHERE `file` = '2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql'
    AND `skipped` = 1 AND @g_bfdroute = 1;

COMMIT;
