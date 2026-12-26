-- Scholomance trial for the 542-step route on map 289.
-- Back up the route's steps and units, apply this file and record fits. A fit of 0 leaves the route as found.
-- Reload with .tb plan reload. Use a fresh instance for each trial and reproduce the preceding clears and door states.
-- Use .tb run start <leader> scholomance from step A until step B. A counts from 0, B from 1 and is excluded.
--   Ramp: from 225 until 255. Clear through 224 first. This covers the shared ramp line and both west pulls.
--   Crossing and halls: from 31 until 102. Clear through 30 first. Watch rests 34, 68 and 98 and pulls 97 and 100.
--   Lower hall: from 104 until 111. Clear through 103 first. Watch the patrol as the party moves to rest 107.
--   Upper return: from 169 until 176. Clear through 168 first. Check rest 172 after the pull at 171.
--   Students: from 274 until 319. Clear through 273 first. Check the rest walks and the fight after rest 316.
-- Record the actual rest and fight points, sight and walking refusals, pull and assist spawn IDs, healer mana
-- and any unexpected pulls, pauses or deaths. At west B check that the tank returns uphill before the first cloud drops.
-- At the ramp, record where the enemies stop and whether ranged and melee bots attack from the near side.
-- Restore with route-scholomance-undo.sql and reload after the trial.
--
-- Findings report. Steps below count from 0. Leg/sequence pairs are provided for changed rows.
-- Evidence comes from the shipped 1225 route, the supplied fight observations, and the map 289 spawn and
-- path exports. There is no map 289 formation export or random wander radius in this tree.
--
-- Step | Finding | Real or not | Why | Cure
-- 248, 253 (2/29,34) | West B can have four | Yes | West A shoots 20048575. See the spawn account below |
--   Fight above the cloud area at (200,114,106.9), the played centre B stand. Keep the west B firing stand
--   at (198.3,107.1,104.71). Check for 95% mana again on the pull, after the existing 95% rest at step 250.
-- 228, 233, 238 (2/9,14,19) | Shared line at y=115 | Yes at 238, possible at 228 and 233 |
--   The enemy at (200.8,116.1,107.9) was 1.1 yd on the party side. The two older rows also use this ramp |
--   Move the line to y=112.5, the y of the played west A stand. The recorded stop now has 3.6 yd.
-- 243 (2/24) | Centre B line | No evidence | Stand y=114 clears y=110 by 4 yd. Homes are on the lower floor |
--   Keep. The same ramp stop at y=116.1 would have 6.1 yd.
-- 247 (2/28) | West A move line | Possible | The stand is 2.5 yd inside the diagonal |
--   Use the following pull's y=109 line. The stand has 3.5 yd on both rows.
-- 248 (2/29) | West A pull line | No evidence | Stand y=112.5 clears y=109 by 3.5 yd | Keep.
-- 253 (2/34) | West B line | Yes | The recorded fight at y=104.8 sits 0.8 yd inside y=104 |
--   Shift the line to y=101, 3.8 yd below the recorded fight and 13 yd below the new fight point.
-- 257 (2/38) | Rear west A line | No evidence | The stand is 9 yd inside and the named homes lie 10+ yd past it | Keep.
-- 261 (2/42) | Rear west B line | No evidence | The stand is 7.7 yd inside and named homes lie 9+ yd past it | Keep.
--
-- West spawn account
-- The west B row names 10485 spawns 20091409, 20091410 and 20048570 and 10495 spawns 20091411, 20091412
-- and 20048585. The three 10485 homes are 3.1, 7.6 and 8.2 yd from the west A target. The three ghoul homes
-- are 7.1, 10.0 (just outside 10 at full precision) and 12.4 yd away. At home the 10 yd assist estimate
-- leaves the two outer ghouls. These and 20091411 can all come from any of the three surviving 10485
-- homes (the longest gap from such a home to a ghoul home is 9.3 yd). A shot on any surviving west B
-- member also takes the other ghouls within a 6 yd cluster. Shooting one ghoul at a time cannot split it.
-- All seven west spawns use random movement and have no waypoint path. A four-enemy sequence is possible
-- when a closer ghoul and one 10485 are outside the first target's assist reach as the shot lands, then
-- are back within the second pull's reach. The 20048469 and 20091420 paths stay in the lower room and
-- pass the west groups, so they can also change which targets have already joined the earlier fights.
-- The supplied count identifies the three named ghouls as the west B candidates. It cannot identify
-- which 10485 lived through west A or recover exact positions at either shot. The old count follows
-- the static home estimate. Clouds separated tank and healer by 17 yd. Mana fell from 6031 to 2134
-- at 48 s and to 50 at 66 s.
--
-- Rest report. Clearances use surviving spawn homes on the same floor and the recorded patrol paths.
-- A straight-line warning at the start of a retreat can remain after moving the rest point. The live
-- rest walk checks the actual path and can refuse it if a living pack is in reach. Record any refusal.
-- Step | Finding | Real or not | Why | Cure
-- 34 (0/34) | Pack at point | Yes | Guard 20048975 passes 2.7 yd from (261,67) before step 36 |
--   Use the alcove from 0/31, 30.0 yd from that path.
-- 68 (0/68) | Pack on way | Yes | The retreat starts 19.1 yd from 20091326 after waiting for the hall patrol |
--   Walk to the saved 0/59 point, 33.9 yd from the nearest same-floor home.
-- 98 (0/98) | Pack on way | Yes | The shot can leave the tank at the stand 24.0 yd from 20048965 |
--   Rest at played point 2/0, 33.5 yd from the nearest same-floor home.
-- 107 (0/107) | Pack on way | Yes | The ghoul 20048812 passes 14.3 yd from the firing stand before step 109 |
--   Walk to the existing rest point from 0/104, 25.01 yd from the full recorded patrol path.
-- 126 (0/126) | Pack at point | Already safe by default | 0/125 explicitly moves off the clouds before the
--   rest, which does not walk by default (shipped route SQL lines 262-263). The move ends 38.5 yd clear | Keep.
-- 157 (0/157) | Pack at point | No | 20048997 is 19.3 yd away through a wall, as the shipped row records
--   (shipped route SQL line 294) | Keep the rest and the first boss's existing fight point.
-- 172 (1/8) | Pack on way | Yes | If the hall repull ends at its point, 20048783 lives 11.0 yd away |
--   Walk away to the row's existing rest, 34.6 yd clear.
-- 277 (2/58) | Pack at point | Yes | The west exit leaves 20048476 and its co-located pack alive 24.5 yd away |
--   Rest on the Students side at 2/56, 29.6 yd from the nearest surviving path or home.
-- 283 (2/64) | Pack at point | Yes | 20091318 is 22.1 yd from the next stand and lives until 2/90 |
--   Rest at 2/62 after the walking Student dies, 29.8 yd clear.
-- 286 (2/67) | Pack at point | Yes | 20048462 and 20048465 cover the next stand from 22.0 and 22.2 yd |
--   Retreat to 2/62, 29.8 yd clear.
-- 292 (2/73) | Pack on way | Yes | 20048462 is 24.1 yd from the start and 20048954 is 24.4 yd from the end |
--   Rest 60% along the played 2/71 to 2/74 walk, 28.0 yd clear.
-- 295 (2/76) | Pack at point | Yes within the tool's 28 yd band | 20048461 is 26.8 yd away after 2/75 clears |
--   Existing point already meets 25 yd. The preceding stand is 33.2 yd clear after the fight.
-- 298 (2/79) | Pack at point | Yes | 20048462 is still alive 24.2 yd from the next stand |
--   Rest back at 2/77, 29.9 yd clear.
-- 301 (2/82) | Pack at point and on way | Yes | 20048462 is 24.2 yd from the previous stand, and 20091370
--   is 25.8 yd from the old point | Rest back at 2/77, 29.9 yd clear.
-- 307 (2/88) | Pack at point | Yes within the 28 yd band | 20048462 is still alive when the group starts
--   toward its pull | Existing point is already 25.02 yd clear. The preceding fight stand is 30.5 yd clear.
-- 316 (2/97) | Pack on way | Yes | The boss is stationary at (143.481,99.096,104.659), 21.1 yd from
--   the firing stand | Walk away to the existing rest taken at 2/94, 29.8 yd clear.
-- 390 (6/13) | Pack at point | Already safe | The preceding pull returns the party to 6/10, the same
--   point as the rest (shipped route SQL lines 524-527). The next pack is 25.6 yd away. | Keep.
--
-- Scout, reach and runners report. The two runner changes below are the only optional corrections.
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
--   group. A fleeing 10469 or 10477 can reach it | Move their fight points (0/95 and 0/98) to 2/0.
--   The measured gap to that group is now 34.1 yd and both hits drop out of the runner audit.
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
UPDATE `ai_dungeon_step` SET
    `x` = 240.0,
    `y` = 50.0,
    `z` = 116.19999694824219,
    `comment` = 'full rest in the alcove before the crossing patrol',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 34 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 205.0,
    `y` = 143.0,
    `z` = 109.75,
    `comment` = 'full rest farther south before group 31'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 95 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 205.0,
    `y` = 143.0,
    `z` = 109.75,
    `comment` = 'full rest farther south before group 32',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 107 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 8 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 112.5 215 112.5'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 9 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 112.5 215 112.5'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 112.5 215 112.5'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 19 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 109 215 109'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 28 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 200.0,
    `y` = 114.0,
    `z` = 106.9000015258789,
    `comment` = 'west B: fight on the ramp above the pool of poison'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 32 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 101 215 101',
    `rest_mana_pct` = 95,
    `comment` = 'west B: pull what west A left, and fight higher on the ramp'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 34 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 165.0,
    `y` = 74.0,
    `z` = 102.95999908447266,
    `comment` = 'full rest on the Students side of the door',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 58 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 155.0,
    `y` = 62.0,
    `z` = 103.0,
    `comment` = 'full rest at the cleared stand after the walking Student',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 64 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 155.0,
    `y` = 62.0,
    `z` = 103.0,
    `comment` = 'full rest back at the cleared stand before the next Students',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 67 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 99.2,
    `y` = 66.0,
    `z` = 98.92559814453125,
    `comment` = 'full rest partway to the next Students stand',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 73 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 94.0,
    `y` = 82.0,
    `z` = 98.41999816894531,
    `comment` = 'full rest at the cleared stand before the next Student',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 79 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 94.0,
    `y` = 82.0,
    `z` = 98.41999816894531,
    `comment` = 'full rest back at the cleared stand before the next Students',
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 82 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048640
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 97 AND @fit = 1;
COMMIT;
