-- Scholomance trial for map 289. Back up the steps and units, apply this file and record fits.
-- A fit of 0 leaves the route as found. Reload with .tb plan reload after a fit of 1.
-- Clear through step 224 in a fresh instance. Run .tb run start <leader> scholomance from step 225 until step 255.
-- The start counts from 0. The stop counts from 1 and stops before that row.
-- Record healer mana at the rest, at the shot, and at any rest cap. Record the joined spawn IDs,
-- the tank's return point, cloud positions and any deaths or pauses. Undo and reload after the trial.
--
-- Steps in the findings count from 0. West B stands at 252 and shoots at 253 after resting at 250.
-- Step | Finding | Real or not | Why | Cure
-- 253 (2/34) | West B can have four | Observed | One 10485 and three 10495 joined. See below |
--   Ask for 100% mana at the pull, with the shipped full rest at 250. Record if a cap ends the wait early.
-- 228, 233, 238 (2/9,14,19) | Shared y=115 ledge | Observed at 238, possible at 228 and 233 |
--   The enemy stopped at (200.8,116.1,107.9), only 1.1 yd inside the line | Leave for the ledge rule fix.
-- 243 (2/24) | Centre B ledge | No evidence | The stand is 4 yd inside y=110 | Keep.
-- 247 (2/28) | West A stand ledge | No evidence | The diagonal keeps the party from chasing east | Keep.
-- 248 (2/29) | West A pull ledge | No evidence | The stand is 3.5 yd inside y=109 | Keep.
-- 253 (2/34) | West B ledge | Intentional boundary | The death point was only 0.8 yd inside y=104 |
--   Keep y=104. Moving to y=101 would let the group chase into the cloud area.
-- 257 (2/38) | Rear west A ledge | No evidence | The stand is 9 yd inside and the homes are past the line | Keep.
-- 261 (2/42) | Rear west B ledge | No evidence | The stand is 7.7 yd inside and the homes are past the line | Keep.
--
-- West A targets 20048575. At home it is 3.1, 7.6 and 8.2 yd from 10485 spawns 20091409, 20091410
-- and 20048570. It is 7.1, 10.01 and 12.4 yd from 10495 spawns 20091411, 20091412 and 20048585.
-- The 10 yd assist estimate leaves the two outer ghouls at home. If one 10485 and the closer ghoul
-- wander out of range of west A, west B can still get all four. The three ghouls' homes are within
-- 5.5 yd of one another and all three are within 9.3 yd of any candidate 10485. Changing just the
-- allowed targets cannot hold one pair back. All seven spawns wander and have no waypoint path.
-- The map 289 export has no formations or wander radii. Paths 800484690 and 800914200 pass the west
-- packs and can change which enemies join earlier pulls. The live count does not identify the last
-- 10485 or either shot's exact positions. Clouds separated tank and healer by 17 yd. Healer mana fell
-- from 6031 to 2134 at 48 s and to 50 at 66 s.
--
-- Rest findings. Straight-line checks use surviving homes and exported patrol paths. A warning can
-- describe a route between points even when the bots rest where the last fight ended.
-- Step | Finding | Real or not | Why | Cure
-- 34 (0/34) | Pack at point | Possible | Guard 20048975 passes 2.7 yd from the point before 36 | Keep.
-- 68 (0/68) | Pack on way | Possible | A retreat from the patrol stand can pass 19.1 yd from 20091326 | Keep.
-- 98 (0/98) | Pack on way | Possible | If the tank stays at the stand, 20048965 is 24.0 yd away | Keep.
-- 107 (0/107) | Pack on way | Possible | Ghoul 20048812 passes 14.3 yd from the old shot stand | Keep.
-- 126 (0/126) | Pack at point | Already covered | 0/125 moves off the clouds to a point 38.5 yd clear | Keep.
-- 157 (0/157) | Pack at point | No | 20048997 is 19.3 yd away through the wall named in the route | Keep.
-- 172 (1/8) | Pack on way | Possible | If the repull ends at its target point, 20048783 is 11.0 yd away | Keep.
-- 277 (2/58) | Pack at point | Possible | The west exit leaves 20048476 and its pack alive 24.5 yd away | Keep.
-- 283 (2/64) | Pack at point | Possible | 20091318 is 22.1 yd from the next stand until 2/90 | Keep.
-- 286 (2/67) | Pack at point | Possible | 20048462 and 20048465 are 22.0 and 22.2 yd from the next stand | Keep.
-- 292 (2/73) | Pack on way | Possible | Living 20048462 and 20048954 are within 25 yd of the walk | Keep.
-- 295 (2/76) | Pack at point | Within the tool's band | The closest home is already 26.8 yd clear | Keep.
-- 298 (2/79) | Pack at point | Possible | 20048462 survives 24.2 yd from the next stand | Keep.
-- 301 (2/82) | Pack at point and on way | Possible | 20048462 is 24.2 yd from the last stand | Keep.
-- 307 (2/88) | Pack at point | Within the tool's band | The point is already 25.02 yd clear | Keep.
-- 316 (2/97) | Pack on way | Possible | The boss is 21.1 yd from the firing stand if the group stays there | Keep.
-- 390 (6/13) | Pack at point | Already covered | The pull returns to the rest point, 25.6 yd from the next pack | Keep.
--
-- Scout, reach and runners report.
-- Step | Finding | Real or not | Why | Cure
-- 36 | C10 crossing guard | Yes, covered | Path 800489750 takes it 38.6 yd from the row and through the stand.
--   It can be away while the standing pack dies | Keep the repeated shots at 39 and 42 and cleanup at 60.
-- 87 | C10 hall patrol | Yes | Path 800913270 takes it 32.8 yd from the row. It can be west of the pack when
--   the party shoots east | Keep the dedicated re-pull at 222. Watch for a late arrival in the hall.
-- 160 | C12 first boss | Conditional | The 4075 at the configured healer seat is a rat. Four living trash
--   spawns are 8.9-14.6 yd from that seat. The other seat and tank warnings span 15-28 yd. The home anchor
--   can bring the healer close to trash if the boss is fought at home | The planned pull fights in the
--   cleared room. Keep and check whether the healer takes the home seat if the boss stays near home.
-- 339, 539 | C12 boss adds | Already covered | 16047 and 10489 can join their own boss fights | Keep.
-- 360, 376, 495, 541 | C12 nearby 4075 | No | Every flagged spawn is a rat, not hostile trash | Keep.
-- 12, 21, 23 | Sometimes in range | Yes | Paths 803008390, 800913390 and 800488460 leave reach on parts
--   of their laps. The estimated gaps are 21.6, 3.1 and 28.5 s | Existing patrol wait covers these gaps.
-- 54, 66, 73 | Sometimes in range | Yes | Paths 800487890 and 800487810 leave gaps of 24.2 and 44.9 s.
--   Step 73 matters if the hall patrol missed the first shot | Keep the existing wait and second shot.
-- 60, 180, 199 | Sometimes in range | Contingency | Earlier pulls can already clear these three patrols.
--   If still alive, gaps along paths 800489750, 800487810 and 800488020 are 0.8, 13.8 and 0.1 s | Keep.
-- 89, 92, 109, 211 | Sometimes in range | Yes | Gaps are 0.5, 4.2, 18.4 and 9.5 s. The hall Adept at 92
--   may already be dead. Its path never gets within 28.5 yd without stepping off | Keep the played stands.
-- 233, 238, 282 | Sometimes in range | Yes | Paths 800484690, 800914200 and 800489490 leave estimated
--   gaps of 22.1, 19.1 and 22.5 s. The reported stall at 238 occurred after the shot | Keep the wait.
--   These are estimates using base speeds and no node delays. The default wait is 60 s.
-- 75 | Runners toward living groups at 77 and 79 | Yes | The 10469/10477 can flee from the stand to
--   same-floor groups 25.1 and 26.6 yd away | Keep. Check with a low-health runner headed along the hall.
-- 97,100 | Runners toward living group at 174 | Yes | The fight point is 28.5 yd from the still-living hall
--   group. A fleeing 10469 or 10477 can reach it if it runs down the hall | Keep the played fight points.
-- 336,337 | Runners toward living groups at 337 and 338 | Yes | Same-floor groups are 16.7-28.2 yd away
--   across the room when the low-health 10469 or 10477 flees | Keep for a separate trial.
-- 355,357 | Nine runner hits on 4075 alone | No | These are rats and cannot bring a hostile pack | Keep.
-- 359 | Runner toward boss at 360 | Yes | The group includes a rat and the living boss, 16.7 yd away |
--   Keep for a separate trial. Watch an enemy flee across the boss room before the boss pull.
-- Other runner info | Home within 35 yd | Unproved | The warnings at 70, 79, 83, 87, 94, 97, 100,
--   174, 178, 355 and 357 measure from the runner's home when the actual fight point is at least 30 yd
--   away. Some are rats or groups separated by a floor or a wall. A failed return to the fight point
--   could expose the reachable hall groups | Keep. The runner export became available during the audit.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` =
    'scholomance') = '542:1194994696337';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
    `ai_dungeon_step_unit` WHERE `plan` = 'scholomance') = '281:602517012629';
SELECT 'scholomance' AS `route`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `rest_mana_pct` = 100
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 34 AND @fit = 1;
COMMIT;
