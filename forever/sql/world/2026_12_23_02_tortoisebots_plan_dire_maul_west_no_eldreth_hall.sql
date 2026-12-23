-- dire_maul_west: map 429, 6 legs, 460 steps, 89 pull groups, 255 unit rows
-- Dire Maul West without the Eldreth ghost hall, core 0.1.43 (TBF #1265). Was 594 steps, 112 pull groups, 297 unit rows.
-- From Tendris the party goes by the lower hall to the east stairs, not across the hall. The hall is entered once, from the
-- west, for Kalendris, and left again by the west. Every boss is still fought. Left alive: the four packs on the east side of
-- the hall (12 creatures, one of them a rare), its two single ghosts, and the six invisible Eldreth Spectres that walk it
-- (no row pulls them; one that joins a fight dies in it). Step numbers below are those of this file, counted from 0.
--
-- PROVEN LIVE (rows as live edits, level 60, 0 deaths, 0 wipes, 0 pauses; west pack, group 12 and Kalendris dead):
--   steps 317-319 the walk in and the two west leftover pulls: tries A, B, and try 1 (which then stopped at the two bait
--     pulls; they are not here).
--   steps 320-342 without step 330: rests, walk to the corridor, west pack, stand E, group 12, Kalendris, way out: tries A
--     and B, and from step 322 on also try 2.
--   Spectres joined in A and B; in try 2 a four-unit ghost fight broke out on the way out. Nobody died.
--
-- NOT PROVEN, not played on this version:
--   steps 200-225 the walk from Tendris through the lower hall to the east stairs (201-226 in the live test's numbering);
--   steps 279-280 the gallery line instead of the trip down to the hall;
--   steps 312-316 the west way in (the test party was put at step 317);
--   steps 343-347 the end of the way out;
--   steps 442-443 the last leg without the walk to the two single ghosts.
-- NOT PROVEN, added after the test:
--   step 75 a full rest after pull group 13: the walk to group 14 followed it with no rest and the healer ended that walk
--     at 1-5 % mana in every try of a segment run;
--   step 330 a full rest before pull group 12 (in the corridor, before the stand's move row: the run takes the move right
--     before a stand pull as its stand): the healer fell to 18 % there once (he started that pull full, so the rest only
--     covers a slower arrival);
--   nine pulls of creatures an earlier row already takes are deleted (old leg:seq 0:173, 0:176, 2:95, 2:96, 2:100, 2:168,
--     3:1, 3:20, 3:23), and with 2:168 the walk that only led to it (old 2:127-2:167); the gallery walk now goes from pull
--     group 15 straight to step 278. The five "Clear the remaining registered pylon guardians" rows that claim the same way
--     stay.
--
-- All or nothing: the new rows go in at legs 100 + N, the old rows go and the kept rows move up only when the whole old plan
-- is there (594 steps, 297 unit rows, every row that goes or changes on its old point), then the parked rows take their
-- legs. A second run, or another plan state, changes nothing. One transaction. Never edit once applied; add a newer file.

START TRANSACTION;
-- @dmw_ok = 1 only on the old 594-row plan; anything else (applied already, or another plan state) changes nothing
SET @dmw_ok := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 1 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (18.333)) < 0.05 AND ABS(`y` - (405.333)) < 0.05);
SET @dmw_rows := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west');
SET @dmw_units := (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west');
SET @dmw_ok := IF(@dmw_ok = 1
  AND @dmw_rows = 594
  AND @dmw_units = 297
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0) = 201
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0) = 200
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 1) = 29
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 1) = 31
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 152
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2) = 168
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 3) = 62
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 3) = 61
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 4) = 98
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 4) = 97
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5) = 52
  AND (SELECT MAX(`seq`) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5) = 51
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND (
  (`leg` = 0 AND `seq` = 173 AND `kind` = 'pull' AND ABS(`x` - (119.79)) < 0.05 AND ABS(`y` - (407.49)) < 0.05)
  OR (`leg` = 0 AND `seq` = 176 AND `kind` = 'pull' AND ABS(`x` - (105.9)) < 0.05 AND ABS(`y` - (400.45)) < 0.05)
  OR (`leg` = 1 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (18.333)) < 0.05 AND ABS(`y` - (405.333)) < 0.05)
  OR (`leg` = 1 AND `seq` = 1 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (379.2)) < 0.05)
  OR (`leg` = 1 AND `seq` = 2 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 1 AND `seq` = 3 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 1 AND `seq` = 4 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 1 AND `seq` = 5 AND `kind` = 'move' AND ABS(`x` - (74.867)) < 0.05 AND ABS(`y` - (433.333)) < 0.05)
  OR (`leg` = 1 AND `seq` = 6 AND `kind` = 'move' AND ABS(`x` - (89.519)) < 0.05 AND ABS(`y` - (452.162)) < 0.05)
  OR (`leg` = 1 AND `seq` = 7 AND `kind` = 'move' AND ABS(`x` - (93.933)) < 0.05 AND ABS(`y` - (457.333)) < 0.05)
  OR (`leg` = 1 AND `seq` = 11 AND `kind` = 'move' AND ABS(`x` - (101.58)) < 0.05 AND ABS(`y` - (476.6)) < 0.05)
  OR (`leg` = 1 AND `seq` = 12 AND `kind` = 'pull' AND ABS(`x` - (101.58)) < 0.05 AND ABS(`y` - (507.6)) < 0.05)
  OR (`leg` = 1 AND `seq` = 13 AND `kind` = 'rest' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 15 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 16 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 17 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 18 AND `kind` = 'rest' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 19 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 20 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 21 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 22 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 23 AND `kind` = 'rest' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 24 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 25 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 26 AND `kind` = 'move' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 27 AND `kind` = 'pull' AND ABS(`x` - (95.615)) < 0.05 AND ABS(`y` - (532.214)) < 0.05)
  OR (`leg` = 1 AND `seq` = 28 AND `kind` = 'rest' AND ABS(`x` - (95.594)) < 0.05 AND ABS(`y` - (509.64)) < 0.05)
  OR (`leg` = 1 AND `seq` = 29 AND `kind` = 'move' AND ABS(`x` - (67)) < 0.05 AND ABS(`y` - (522.933)) < 0.05)
  OR (`leg` = 1 AND `seq` = 30 AND `kind` = 'pull' AND ABS(`x` - (66.79)) < 0.05 AND ABS(`y` - (549.67)) < 0.05)
  OR (`leg` = 1 AND `seq` = 31 AND `kind` = 'move' AND ABS(`x` - (67)) < 0.05 AND ABS(`y` - (522.933)) < 0.05)
  OR (`leg` = 2 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (-35)) < 0.05 AND ABS(`y` - (525.6)) < 0.05)
  OR (`leg` = 2 AND `seq` = 1 AND `kind` = 'move' AND ABS(`x` - (-61.067)) < 0.05 AND ABS(`y` - (525.933)) < 0.05)
  OR (`leg` = 2 AND `seq` = 2 AND `kind` = 'move' AND ABS(`x` - (-67)) < 0.05 AND ABS(`y` - (512)) < 0.05)
  OR (`leg` = 2 AND `seq` = 3 AND `kind` = 'move' AND ABS(`x` - (-66.772)) < 0.05 AND ABS(`y` - (492.452)) < 0.05)
  OR (`leg` = 2 AND `seq` = 4 AND `kind` = 'move' AND ABS(`x` - (-62.467)) < 0.05 AND ABS(`y` - (491.2)) < 0.05)
  OR (`leg` = 2 AND `seq` = 5 AND `kind` = 'move' AND ABS(`x` - (-56.348)) < 0.05 AND ABS(`y` - (488.428)) < 0.05)
  OR (`leg` = 2 AND `seq` = 6 AND `kind` = 'move' AND ABS(`x` - (-45.667)) < 0.05 AND ABS(`y` - (498.667)) < 0.05)
  OR (`leg` = 2 AND `seq` = 7 AND `kind` = 'move' AND ABS(`x` - (-23.164)) < 0.05 AND ABS(`y` - (505.796)) < 0.05)
  OR (`leg` = 2 AND `seq` = 8 AND `kind` = 'pull' AND ABS(`x` - (-13.58)) < 0.05 AND ABS(`y` - (549.78)) < 0.05)
  OR (`leg` = 2 AND `seq` = 9 AND `kind` = 'move' AND ABS(`x` - (-45.667)) < 0.05 AND ABS(`y` - (498.667)) < 0.05)
  OR (`leg` = 2 AND `seq` = 10 AND `kind` = 'move' AND ABS(`x` - (-47.4)) < 0.05 AND ABS(`y` - (472)) < 0.05)
  OR (`leg` = 2 AND `seq` = 11 AND `kind` = 'move' AND ABS(`x` - (-45.438)) < 0.05 AND ABS(`y` - (412.985)) < 0.05)
  OR (`leg` = 2 AND `seq` = 12 AND `kind` = 'move' AND ABS(`x` - (-21.333)) < 0.05 AND ABS(`y` - (405.333)) < 0.05)
  OR (`leg` = 2 AND `seq` = 13 AND `kind` = 'move' AND ABS(`x` - (-19)) < 0.05 AND ABS(`y` - (388.8)) < 0.05)
  OR (`leg` = 2 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (-10.733)) < 0.05 AND ABS(`y` - (376.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 15 AND `kind` = 'move' AND ABS(`x` - (6.215)) < 0.05 AND ABS(`y` - (368.695)) < 0.05)
  OR (`leg` = 2 AND `seq` = 16 AND `kind` = 'move' AND ABS(`x` - (18.333)) < 0.05 AND ABS(`y` - (384)) < 0.05)
  OR (`leg` = 2 AND `seq` = 17 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 37 AND `kind` = 'move' AND ABS(`x` - (6.215)) < 0.05 AND ABS(`y` - (368.695)) < 0.05)
  OR (`leg` = 2 AND `seq` = 38 AND `kind` = 'move' AND ABS(`x` - (-10.733)) < 0.05 AND ABS(`y` - (376.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 39 AND `kind` = 'move' AND ABS(`x` - (-19)) < 0.05 AND ABS(`y` - (388.8)) < 0.05)
  OR (`leg` = 2 AND `seq` = 40 AND `kind` = 'move' AND ABS(`x` - (-21.333)) < 0.05 AND ABS(`y` - (405.333)) < 0.05)
  OR (`leg` = 2 AND `seq` = 41 AND `kind` = 'move' AND ABS(`x` - (-45.438)) < 0.05 AND ABS(`y` - (412.985)) < 0.05)
  OR (`leg` = 2 AND `seq` = 42 AND `kind` = 'move' AND ABS(`x` - (-47.4)) < 0.05 AND ABS(`y` - (472)) < 0.05)
  OR (`leg` = 2 AND `seq` = 43 AND `kind` = 'move' AND ABS(`x` - (-66.772)) < 0.05 AND ABS(`y` - (492.452)) < 0.05)
  OR (`leg` = 2 AND `seq` = 44 AND `kind` = 'pull' AND ABS(`x` - (-70.3)) < 0.05 AND ABS(`y` - (532.08)) < 0.05)
  OR (`leg` = 2 AND `seq` = 45 AND `kind` = 'pull' AND ABS(`x` - (-88.24)) < 0.05 AND ABS(`y` - (517.88)) < 0.05)
  OR (`leg` = 2 AND `seq` = 46 AND `kind` = 'pull' AND ABS(`x` - (-95.44)) < 0.05 AND ABS(`y` - (474.43)) < 0.05)
  OR (`leg` = 2 AND `seq` = 47 AND `kind` = 'move' AND ABS(`x` - (-64)) < 0.05 AND ABS(`y` - (493.6)) < 0.05)
  OR (`leg` = 2 AND `seq` = 48 AND `kind` = 'move' AND ABS(`x` - (-67)) < 0.05 AND ABS(`y` - (496.533)) < 0.05)
  OR (`leg` = 2 AND `seq` = 49 AND `kind` = 'move' AND ABS(`x` - (-61.067)) < 0.05 AND ABS(`y` - (525.933)) < 0.05)
  OR (`leg` = 2 AND `seq` = 50 AND `kind` = 'move' AND ABS(`x` - (13.519)) < 0.05 AND ABS(`y` - (525.007)) < 0.05)
  OR (`leg` = 2 AND `seq` = 51 AND `kind` = 'move' AND ABS(`x` - (88.105)) < 0.05 AND ABS(`y` - (524.081)) < 0.05)
  OR (`leg` = 2 AND `seq` = 52 AND `kind` = 'move' AND ABS(`x` - (118.295)) < 0.05 AND ABS(`y` - (479.652)) < 0.05)
  OR (`leg` = 2 AND `seq` = 95 AND `kind` = 'pull' AND ABS(`x` - (-63.82)) < 0.05 AND ABS(`y` - (526.97)) < 0.05)
  OR (`leg` = 2 AND `seq` = 96 AND `kind` = 'pull' AND ABS(`x` - (-76.11)) < 0.05 AND ABS(`y` - (536.42)) < 0.05)
  OR (`leg` = 2 AND `seq` = 100 AND `kind` = 'pull' AND ABS(`x` - (-88.4)) < 0.05 AND ABS(`y` - (556.5)) < 0.05)
  OR (`leg` = 2 AND `seq` = 127 AND `kind` = 'move' AND ABS(`x` - (-38.238)) < 0.05 AND ABS(`y` - (556.185)) < 0.05)
  OR (`leg` = 2 AND `seq` = 128 AND `kind` = 'move' AND ABS(`x` - (-21.333)) < 0.05 AND ABS(`y` - (554.667)) < 0.05)
  OR (`leg` = 2 AND `seq` = 129 AND `kind` = 'move' AND ABS(`x` - (66.881)) < 0.05 AND ABS(`y` - (538.626)) < 0.05)
  OR (`leg` = 2 AND `seq` = 130 AND `kind` = 'move' AND ABS(`x` - (124.8)) < 0.05 AND ABS(`y` - (539.2)) < 0.05)
  OR (`leg` = 2 AND `seq` = 131 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (534.028)) < 0.05)
  OR (`leg` = 2 AND `seq` = 132 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (480.428)) < 0.05)
  OR (`leg` = 2 AND `seq` = 133 AND `kind` = 'move' AND ABS(`x` - (85.333)) < 0.05 AND ABS(`y` - (445)) < 0.05)
  OR (`leg` = 2 AND `seq` = 134 AND `kind` = 'move' AND ABS(`x` - (74.6)) < 0.05 AND ABS(`y` - (432.8)) < 0.05)
  OR (`leg` = 2 AND `seq` = 135 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 2 AND `seq` = 136 AND `kind` = 'move' AND ABS(`x` - (39.385)) < 0.05 AND ABS(`y` - (383.095)) < 0.05)
  OR (`leg` = 2 AND `seq` = 137 AND `kind` = 'move' AND ABS(`x` - (37.067)) < 0.05 AND ABS(`y` - (384)) < 0.05)
  OR (`leg` = 2 AND `seq` = 138 AND `kind` = 'move' AND ABS(`x` - (36.267)) < 0.05 AND ABS(`y` - (382.4)) < 0.05)
  OR (`leg` = 2 AND `seq` = 139 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 2 AND `seq` = 140 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 2 AND `seq` = 141 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 142 AND `kind` = 'move' AND ABS(`x` - (22.067)) < 0.05 AND ABS(`y` - (453.333)) < 0.05)
  OR (`leg` = 2 AND `seq` = 143 AND `kind` = 'move' AND ABS(`x` - (47.281)) < 0.05 AND ABS(`y` - (497.762)) < 0.05)
  OR (`leg` = 2 AND `seq` = 144 AND `kind` = 'move' AND ABS(`x` - (49.133)) < 0.05 AND ABS(`y` - (525.067)) < 0.05)
  OR (`leg` = 2 AND `seq` = 145 AND `kind` = 'move' AND ABS(`x` - (46.772)) < 0.05 AND ABS(`y` - (536.452)) < 0.05)
  OR (`leg` = 2 AND `seq` = 146 AND `kind` = 'move' AND ABS(`x` - (21.333)) < 0.05 AND ABS(`y` - (554.667)) < 0.05)
  OR (`leg` = 2 AND `seq` = 147 AND `kind` = 'move' AND ABS(`x` - (-21.148)) < 0.05 AND ABS(`y` - (564.695)) < 0.05)
  OR (`leg` = 2 AND `seq` = 148 AND `kind` = 'move' AND ABS(`x` - (-32.067)) < 0.05 AND ABS(`y` - (576)) < 0.05)
  OR (`leg` = 2 AND `seq` = 149 AND `kind` = 'move' AND ABS(`x` - (-32.067)) < 0.05 AND ABS(`y` - (576)) < 0.05)
  OR (`leg` = 2 AND `seq` = 150 AND `kind` = 'move' AND ABS(`x` - (-24.333)) < 0.05 AND ABS(`y` - (568)) < 0.05)
  OR (`leg` = 2 AND `seq` = 151 AND `kind` = 'move' AND ABS(`x` - (29.533)) < 0.05 AND ABS(`y` - (544.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 152 AND `kind` = 'move' AND ABS(`x` - (45.438)) < 0.05 AND ABS(`y` - (537.252)) < 0.05)
  OR (`leg` = 2 AND `seq` = 153 AND `kind` = 'move' AND ABS(`x` - (49.133)) < 0.05 AND ABS(`y` - (525.067)) < 0.05)
  OR (`leg` = 2 AND `seq` = 154 AND `kind` = 'move' AND ABS(`x` - (47.281)) < 0.05 AND ABS(`y` - (497.762)) < 0.05)
  OR (`leg` = 2 AND `seq` = 155 AND `kind` = 'move' AND ABS(`x` - (22.067)) < 0.05 AND ABS(`y` - (453.333)) < 0.05)
  OR (`leg` = 2 AND `seq` = 156 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 2 AND `seq` = 157 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (379.2)) < 0.05)
  OR (`leg` = 2 AND `seq` = 158 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 2 AND `seq` = 159 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 2 AND `seq` = 160 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 2 AND `seq` = 161 AND `kind` = 'move' AND ABS(`x` - (74.867)) < 0.05 AND ABS(`y` - (433.333)) < 0.05)
  OR (`leg` = 2 AND `seq` = 162 AND `kind` = 'move' AND ABS(`x` - (124.8)) < 0.05 AND ABS(`y` - (477.8)) < 0.05)
  OR (`leg` = 2 AND `seq` = 163 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (480.428)) < 0.05)
  OR (`leg` = 2 AND `seq` = 164 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (534.028)) < 0.05)
  OR (`leg` = 2 AND `seq` = 165 AND `kind` = 'move' AND ABS(`x` - (127.572)) < 0.05 AND ABS(`y` - (540.348)) < 0.05)
  OR (`leg` = 2 AND `seq` = 166 AND `kind` = 'move' AND ABS(`x` - (118.067)) < 0.05 AND ABS(`y` - (539.2)) < 0.05)
  OR (`leg` = 2 AND `seq` = 167 AND `kind` = 'move' AND ABS(`x` - (49.018)) < 0.05 AND ABS(`y` - (533.635)) < 0.05)
  OR (`leg` = 2 AND `seq` = 168 AND `kind` = 'pull' AND ABS(`x` - (-20.03)) < 0.05 AND ABS(`y` - (528.07)) < 0.05)
  OR (`leg` = 3 AND `seq` = 1 AND `kind` = 'pull' AND ABS(`x` - (36.12)) < 0.05 AND ABS(`y` - (556.75)) < 0.05)
  OR (`leg` = 3 AND `seq` = 2 AND `kind` = 'move' AND ABS(`x` - (127.572)) < 0.05 AND ABS(`y` - (540.348)) < 0.05)
  OR (`leg` = 3 AND `seq` = 3 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (534.028)) < 0.05)
  OR (`leg` = 3 AND `seq` = 4 AND `kind` = 'move' AND ABS(`x` - (126.215)) < 0.05 AND ABS(`y` - (480.428)) < 0.05)
  OR (`leg` = 3 AND `seq` = 5 AND `kind` = 'move' AND ABS(`x` - (85.333)) < 0.05 AND ABS(`y` - (445)) < 0.05)
  OR (`leg` = 3 AND `seq` = 6 AND `kind` = 'move' AND ABS(`x` - (74.6)) < 0.05 AND ABS(`y` - (432.8)) < 0.05)
  OR (`leg` = 3 AND `seq` = 7 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 3 AND `seq` = 8 AND `kind` = 'move' AND ABS(`x` - (39.385)) < 0.05 AND ABS(`y` - (383.095)) < 0.05)
  OR (`leg` = 3 AND `seq` = 9 AND `kind` = 'move' AND ABS(`x` - (37.067)) < 0.05 AND ABS(`y` - (384)) < 0.05)
  OR (`leg` = 3 AND `seq` = 10 AND `kind` = 'move' AND ABS(`x` - (36.267)) < 0.05 AND ABS(`y` - (382.4)) < 0.05)
  OR (`leg` = 3 AND `seq` = 11 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 3 AND `seq` = 12 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 3 AND `seq` = 13 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 3 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (22.067)) < 0.05 AND ABS(`y` - (453.333)) < 0.05)
  OR (`leg` = 3 AND `seq` = 15 AND `kind` = 'move' AND ABS(`x` - (47.281)) < 0.05 AND ABS(`y` - (497.762)) < 0.05)
  OR (`leg` = 3 AND `seq` = 16 AND `kind` = 'move' AND ABS(`x` - (49.133)) < 0.05 AND ABS(`y` - (525.067)) < 0.05)
  OR (`leg` = 3 AND `seq` = 17 AND `kind` = 'pull' AND ABS(`x` - (92.8)) < 0.05 AND ABS(`y` - (555.73)) < 0.05)
  OR (`leg` = 3 AND `seq` = 18 AND `kind` = 'pull' AND ABS(`x` - (125.55)) < 0.05 AND ABS(`y` - (561.73)) < 0.05)
  OR (`leg` = 3 AND `seq` = 19 AND `kind` = 'pull' AND ABS(`x` - (116.42)) < 0.05 AND ABS(`y` - (531.9)) < 0.05)
  OR (`leg` = 3 AND `seq` = 20 AND `kind` = 'pull' AND ABS(`x` - (105.61)) < 0.05 AND ABS(`y` - (531.06)) < 0.05)
  OR (`leg` = 3 AND `seq` = 23 AND `kind` = 'pull' AND ABS(`x` - (61.28)) < 0.05 AND ABS(`y` - (529.07)) < 0.05)
  OR (`leg` = 3 AND `seq` = 53 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 3 AND `seq` = 54 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 3 AND `seq` = 55 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 3 AND `seq` = 56 AND `kind` = 'move' AND ABS(`x` - (74.867)) < 0.05 AND ABS(`y` - (433.333)) < 0.05)
  OR (`leg` = 3 AND `seq` = 57 AND `kind` = 'move' AND ABS(`x` - (89.519)) < 0.05 AND ABS(`y` - (452.162)) < 0.05)
  OR (`leg` = 3 AND `seq` = 58 AND `kind` = 'move' AND ABS(`x` - (93.933)) < 0.05 AND ABS(`y` - (457.333)) < 0.05)
  OR (`leg` = 3 AND `seq` = 59 AND `kind` = 'move' AND ABS(`x` - (91)) < 0.05 AND ABS(`y` - (522.667)) < 0.05)
  OR (`leg` = 3 AND `seq` = 60 AND `kind` = 'pull' AND ABS(`x` - (39.31)) < 0.05 AND ABS(`y` - (558.45)) < 0.05)
  OR (`leg` = 4 AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (73.698)) < 0.05 AND ABS(`y` - (539.637)) < 0.05)
  OR (`leg` = 4 AND `seq` = 1 AND `kind` = 'move' AND ABS(`x` - (88)) < 0.05 AND ABS(`y` - (522.667)) < 0.05)
  OR (`leg` = 4 AND `seq` = 2 AND `kind` = 'move' AND ABS(`x` - (95.925)) < 0.05 AND ABS(`y` - (473.303)) < 0.05)
  OR (`leg` = 4 AND `seq` = 3 AND `kind` = 'move' AND ABS(`x` - (97.333)) < 0.05 AND ABS(`y` - (464.533)) < 0.05)
  OR (`leg` = 4 AND `seq` = 4 AND `kind` = 'move' AND ABS(`x` - (97.867)) < 0.05 AND ABS(`y` - (460.533)) < 0.05)
  OR (`leg` = 4 AND `seq` = 5 AND `kind` = 'move' AND ABS(`x` - (85.333)) < 0.05 AND ABS(`y` - (448)) < 0.05)
  OR (`leg` = 4 AND `seq` = 6 AND `kind` = 'move' AND ABS(`x` - (77.867)) < 0.05 AND ABS(`y` - (433.333)) < 0.05)
  OR (`leg` = 4 AND `seq` = 7 AND `kind` = 'move' AND ABS(`x` - (77.6)) < 0.05 AND ABS(`y` - (432.8)) < 0.05)
  OR (`leg` = 4 AND `seq` = 8 AND `kind` = 'move' AND ABS(`x` - (70.133)) < 0.05 AND ABS(`y` - (414.666)) < 0.05)
  OR (`leg` = 4 AND `seq` = 9 AND `kind` = 'move' AND ABS(`x` - (69.6)) < 0.05 AND ABS(`y` - (414.133)) < 0.05)
  OR (`leg` = 4 AND `seq` = 10 AND `kind` = 'move' AND ABS(`x` - (40.533)) < 0.05 AND ABS(`y` - (385.867)) < 0.05)
  OR (`leg` = 4 AND `seq` = 11 AND `kind` = 'move' AND ABS(`x` - (37.067)) < 0.05 AND ABS(`y` - (384)) < 0.05)
  OR (`leg` = 4 AND `seq` = 12 AND `kind` = 'move' AND ABS(`x` - (36.267)) < 0.05 AND ABS(`y` - (382.4)) < 0.05)
  OR (`leg` = 4 AND `seq` = 13 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (376)) < 0.05)
  OR (`leg` = 4 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (25.067)) < 0.05 AND ABS(`y` - (376)) < 0.05)
  OR (`leg` = 4 AND `seq` = 15 AND `kind` = 'move' AND ABS(`x` - (22.4)) < 0.05 AND ABS(`y` - (379.2)) < 0.05)
  OR (`leg` = 5 AND `seq` = 13 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 5 AND `seq` = 14 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (379.2)) < 0.05)
  OR (`leg` = 5 AND `seq` = 15 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 5 AND `seq` = 16 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 5 AND `seq` = 17 AND `kind` = 'move' AND ABS(`x` - (41.588)) < 0.05 AND ABS(`y` - (377.079)) < 0.05)
  OR (`leg` = 5 AND `seq` = 18 AND `kind` = 'move' AND ABS(`x` - (42.667)) < 0.05 AND ABS(`y` - (387)) < 0.05)
  OR (`leg` = 5 AND `seq` = 19 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 5 AND `seq` = 20 AND `kind` = 'move' AND ABS(`x` - (74.867)) < 0.05 AND ABS(`y` - (433.333)) < 0.05)
  OR (`leg` = 5 AND `seq` = 21 AND `kind` = 'move' AND ABS(`x` - (89.519)) < 0.05 AND ABS(`y` - (452.162)) < 0.05)
  OR (`leg` = 5 AND `seq` = 22 AND `kind` = 'move' AND ABS(`x` - (91.4)) < 0.05 AND ABS(`y` - (466.667)) < 0.05)
  OR (`leg` = 5 AND `seq` = 23 AND `kind` = 'pull' AND ABS(`x` - (136.17)) < 0.05 AND ABS(`y` - (553.8)) < 0.05)
  OR (`leg` = 5 AND `seq` = 24 AND `kind` = 'pull' AND ABS(`x` - (137.05)) < 0.05 AND ABS(`y` - (570.23)) < 0.05)
  OR (`leg` = 5 AND `seq` = 25 AND `kind` = 'move' AND ABS(`x` - (106.667)) < 0.05 AND ABS(`y` - (469.333)) < 0.05)
  OR (`leg` = 5 AND `seq` = 26 AND `kind` = 'move' AND ABS(`x` - (74.6)) < 0.05 AND ABS(`y` - (432.8)) < 0.05)
  OR (`leg` = 5 AND `seq` = 27 AND `kind` = 'move' AND ABS(`x` - (71.281)) < 0.05 AND ABS(`y` - (411.895)) < 0.05)
  OR (`leg` = 5 AND `seq` = 28 AND `kind` = 'move' AND ABS(`x` - (39.385)) < 0.05 AND ABS(`y` - (383.095)) < 0.05)
  OR (`leg` = 5 AND `seq` = 29 AND `kind` = 'move' AND ABS(`x` - (37.067)) < 0.05 AND ABS(`y` - (384)) < 0.05)
  OR (`leg` = 5 AND `seq` = 30 AND `kind` = 'move' AND ABS(`x` - (36.267)) < 0.05 AND ABS(`y` - (382.4)) < 0.05)
  OR (`leg` = 5 AND `seq` = 31 AND `kind` = 'move' AND ABS(`x` - (34.4)) < 0.05 AND ABS(`y` - (373)) < 0.05)
  OR (`leg` = 5 AND `seq` = 32 AND `kind` = 'move' AND ABS(`x` - (22.295)) < 0.05 AND ABS(`y` - (374.852)) < 0.05)
  OR (`leg` = 5 AND `seq` = 33 AND `kind` = 'move' AND ABS(`x` - (19.4)) < 0.05 AND ABS(`y` - (412.267)) < 0.05)
  OR (`leg` = 5 AND `seq` = 34 AND `kind` = 'move' AND ABS(`x` - (22.067)) < 0.05 AND ABS(`y` - (453.333)) < 0.05))) = 177, 1, 0);
-- the new rows, parked at leg 100 + N under their final seq
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('dire_maul_west', 100, 75, 'rest', 0, -62.467, 491.2, -3.475, 0, 0, 1048576, 0, '', 'full rest before the walk to pull group 14: it followed pull group 13 with no rest (healer ended it at 1-5 % mana); NOT PROVEN'),
('dire_maul_west', 102, 19, 'move', 0, 22.295, 374.852, -3.518, 0, 0, 0, 0, '', 'to the east stairs, not through the Eldreth hall (dmw-eldreth-1222)'),
('dire_maul_west', 102, 20, 'move', 0, 34.4, 373, -3.518, 0, 0, 0, 0, '', 'to the east stairs, not through the Eldreth hall (dmw-eldreth-1222)'),
('dire_maul_west', 102, 21, 'move', 0, 71.281, 411.895, -3.518, 0, 0, 0, 0, '', 'to the east stairs, not through the Eldreth hall (dmw-eldreth-1222)'),
('dire_maul_west', 102, 22, 'move', 0, 74.867, 433.333, -3.518, 0, 0, 0, 0, '', 'to the east stairs, not through the Eldreth hall (dmw-eldreth-1222)'),
('dire_maul_west', 103, 1, 'move', 0, 66.881, 538.626, 28.682, 0, 0, 0, 0, '', 'gallery south line, no trip down to the hall (dmw-eldreth-1222)'),
('dire_maul_west', 103, 2, 'move', 0, 118.067, 539.2, 29.51, 0, 0, 0, 0, '', 'gallery south line (dmw-eldreth-1222)'),
('dire_maul_west', 103, 34, 'move', 0, 6.215, 368.695, -3.176, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 35, 'move', 0, -10.733, 376.267, -3.518, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 36, 'move', 0, -19, 388.8, -3.518, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 37, 'move', 0, -21.333, 405.333, -3.518, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 38, 'move', 0, -45.438, 412.985, -3.518, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 39, 'move', 0, -47.4, 472, -3.518, 0, 0, 0, 0, '', 'west way to Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 103, 40, 'pull', 0, -95.44, 474.43, -4.4, 12.2, 0, 0, 0, '11475,11472,11471', 'west pack leftovers, dead since leg 0 as a rule (old leg 2 seq 46) (dmw-eldreth-1222)'),
('dire_maul_west', 103, 41, 'pull', 0, -88.24, 517.88, -4.4, 18.4, 0, 0, 0, '11471,11472,11475', 'west pack leftovers, dead since leg 0 as a rule (old leg 2 seq 45) (dmw-eldreth-1222)'),
('dire_maul_west', 103, 42, 'rest', 0, -50, 470, -3, 0, 0, 1048576, 0, '', 'rest behind the wall, no sight of the hall (dmw-eldreth-1222)'),
('dire_maul_west', 103, 43, 'move', 0, -65, 480, -3.8, 0, 0, 0, 0, '', 'west way to Kalendris: the stand the party walked to live (dmw-eldreth-1222)'),
('dire_maul_west', 103, 44, 'rest', 0, -50, 470, -3, 0, 0, 1048576, 0, '', 'rest behind the wall (dmw-eldreth-1222)'),
('dire_maul_west', 103, 45, 'move', 0, -62.467, 491.2, -3.475, 0, 0, 0, 0, '', 'to the corridor (dmw-eldreth-1222)'),
('dire_maul_west', 103, 46, 'move', 0, -67, 512, -4.318, 0, 0, 0, 0, '', 'to the corridor (dmw-eldreth-1222)'),
('dire_maul_west', 103, 47, 'move', 0, -61.067, 525.933, -4.182, 0, 0, 0, 0, '', 'to the corridor (dmw-eldreth-1222)'),
('dire_maul_west', 103, 48, 'move', 0, -35, 525.6, -4.191, 0, 0, 0, 0, '', 'stand W: 25.6 yd from Spirit 20300071 (dmw-eldreth-1222)'),
('dire_maul_west', 103, 49, 'pull', 0, -13.58, 549.78, -4.4, 17.5, 25, 8192, 0, '11471,11472', 'the west hall pack, stand pull from W, the old leg 2 row walked past it at 13.8 yd (dmw-eldreth-1222)'),
('dire_maul_west', 103, 50, 'rest', 0, -35, 525.6, -4.191, 0, 0, 1048576, 0, '', 'rest at W (dmw-eldreth-1222)'),
('dire_maul_west', 103, 51, 'move', 0, 13.519, 525.007, -3.228, 0, 0, 0, 0, '', 'corridor (dmw-eldreth-1222)'),
('dire_maul_west', 103, 52, 'rest', 0, 13.519, 525.007, -3.228, 0, 0, 1048576, 0, '', 'full rest in the corridor before pull group 12 (healer at 18 % there in one try); NOT PROVEN'),
('dire_maul_west', 103, 53, 'move', 0, 27, 529, -3.9, 0, 0, 0, 0, '', 'stand E: 27.5 yd from Phantasm 20300074, 38.7 yd from the four-pack (dmw-eldreth-1222)'),
('dire_maul_west', 103, 54, 'pull', 0, 39.31, 558.45, -4.39, 14.3, 25, 8192, 0, '11475,11472,11471', 'pull group 12, stand pull from E (dmw-eldreth-1222)'),
('dire_maul_west', 103, 55, 'rest', 0, 27, 529, -3.9, 0, 0, 1048576, 0, '', 'rest at E before Kalendris (dmw-eldreth-1222)'),
('dire_maul_west', 104, 0, 'move', 0, 27, 529, -3.9, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 1, 'move', 0, 13.519, 525.007, -3.228, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 2, 'move', 0, -35, 525.6, -4.191, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 3, 'move', 0, -61.067, 525.933, -4.182, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 4, 'move', 0, -67, 512, -4.318, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 5, 'move', 0, -62.467, 491.2, -3.475, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 6, 'move', 0, -47.4, 472, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 7, 'move', 0, -45.438, 412.985, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 8, 'move', 0, -21.333, 405.333, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 9, 'move', 0, -19, 388.8, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 10, 'move', 0, -10.733, 376.267, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 11, 'move', 0, 6.215, 368.695, -3.176, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)'),
('dire_maul_west', 104, 12, 'move', 0, 18.333, 384, -3.518, 0, 0, 0, 0, '', 'out by the west way, the east packs are alive (dmw-eldreth-1222)')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`) VALUES
('dire_maul_west', 103, 40, 0, 11472, -99.754, 478.879, -4.398, 'pack'),
('dire_maul_west', 103, 40, 1, 11471, -89.142, 476.422, -4.399, 'pack'),
('dire_maul_west', 103, 41, 0, 11472, -87.375, 518.146, -4.398, 'pack'),
('dire_maul_west', 103, 41, 1, 11471, -101.06, 516.332, -4.397, 'pack'),
('dire_maul_west', 103, 49, 0, 11472, -13.326, 548.144, -4.395, 'pack'),
('dire_maul_west', 103, 49, 1, 11472, -13.394, 539.4, -4.395, 'pack'),
('dire_maul_west', 103, 49, 2, 11471, -14.018, 561.8, -4.395, 'pack'),
('dire_maul_west', 103, 54, 0, 11472, 43.815, 564.199, -4.39, 'pack'),
('dire_maul_west', 103, 54, 1, 11471, 30.666, 560.197, -4.395, 'pack'),
('dire_maul_west', 103, 54, 2, 11475, 43.435, 550.968, -4.391, 'pack')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
-- old rows that go (unit rows first)
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` IN (173, 176) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` IN (173, 176) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 1 AND `seq` IN (12, 15, 17, 20, 22, 25, 27, 30) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 1 AND `seq` IN (1, 2, 3, 4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` IN (8, 44, 45, 46, 95, 96, 100, 168) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 95, 96, 100, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` IN (1, 17, 18, 19, 20, 23, 60) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` IN (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 23, 53, 54, 55, 56, 57, 58, 59, 60) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` IN (23, 24) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` IN (13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34) AND @dmw_ok = 1;
-- Tendris straight to the lower hall
UPDATE `ai_dungeon_step` SET `x` = 22.067, `y` = 453.333, `z` = -23.057, `comment` = 'Tendris to the lower hall, no Eldreth hall loop (dmw-eldreth-1222)'
  WHERE `plan` = 'dire_maul_west' AND `leg` = 1 AND `seq` = 0 AND ABS(`x` - (18.333)) < 0.05 AND ABS(`y` - (405.333)) < 0.05 AND @dmw_ok = 1;
-- the kept rows close up (values untouched, only seq); rows moving up go last-first, rows moving down first-first
UPDATE `ai_dungeon_step` SET `seq` = 173 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 172 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 172 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 171 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 172 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 171 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 171 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 170 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 170 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 169 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 170 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 169 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 169 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 168 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 168 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 167 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 167 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 166 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 167 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 166 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 166 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 165 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 165 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 164 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 164 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 163 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 164 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 163 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 163 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 162 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 162 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 161 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 161 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 160 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 161 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 160 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 160 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 159 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 159 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 158 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 158 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 157 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 158 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 157 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 157 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 156 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 156 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 155 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 155 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 154 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 155 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 154 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 154 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 153 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 153 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 152 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 152 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 151 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 151 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 150 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 150 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 149 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 149 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 148 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 148 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 147 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 148 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 147 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 147 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 146 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 146 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 145 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 145 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 144 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 145 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 144 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 144 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 143 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 143 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 142 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 142 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 141 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 142 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 141 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 141 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 140 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 140 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 139 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 140 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 139 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 139 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 138 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 138 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 137 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 137 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 136 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 137 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 136 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 136 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 135 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 135 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 134 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 135 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 134 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 134 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 133 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 133 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 132 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 132 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 131 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 132 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 131 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 131 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 130 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 130 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 129 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 130 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 129 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 129 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 128 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 128 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 127 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 127 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 126 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 127 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 126 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 126 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 125 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 125 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 124 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 125 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 124 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 124 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 123 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 123 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 122 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 122 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 121 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 121 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 120 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 121 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 120 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 120 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 119 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 119 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 118 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 119 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 118 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 118 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 117 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 117 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 116 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 116 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 115 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 115 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 114 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 114 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 113 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 113 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 112 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 112 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 111 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 112 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 111 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 111 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 110 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 110 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 109 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 109 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 108 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 108 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 107 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 107 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 106 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 106 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 105 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 105 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 104 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 104 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 103 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 103 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 102 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 102 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 101 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 101 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 100 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 101 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 100 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 100 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 99 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 99 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 98 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 98 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 97 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 97 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 96 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 96 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 95 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 95 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 94 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 94 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 93 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 93 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 92 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 92 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 91 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 91 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 90 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 90 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 89 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 89 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 89 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 88 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 87 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 87 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 86 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 86 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 85 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 86 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 85 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 85 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 84 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 84 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 83 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 83 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 82 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 82 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 81 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 81 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 80 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 80 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 79 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 79 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 78 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 79 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 78 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 78 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 77 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 77 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 76 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 77 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 76 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 76 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 75 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 176 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 177 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 177 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 178 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 178 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 179 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 179 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 180 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 180 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 181 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 181 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 182 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 182 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 183 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 183 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 184 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 184 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 185 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 185 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 186 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 186 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 187 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 187 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 188 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 187 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 188 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 188 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 189 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 189 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 190 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 190 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 191 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 191 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 192 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 191 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 192 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 192 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 193 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 193 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 194 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 194 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 195 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 195 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 196 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 196 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 197 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 197 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 198 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 198 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 199 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 199 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 200 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 199 WHERE `plan` = 'dire_maul_west' AND `leg` = 0 AND `seq` = 200 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 0 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 18 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 1 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 19 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 2 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 20 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 2 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 20 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 3 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 21 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 4 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 22 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 5 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 23 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 6 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 24 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 6 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 24 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 7 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 25 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 8 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 26 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 9 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 27 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 27 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 10 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 28 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 11 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 29 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 12 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 30 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 13 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 31 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 14 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 32 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 15 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 33 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 16 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 34 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 35 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 36 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 23 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 53 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 24 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 54 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 25 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 55 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 26 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 56 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 27 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 57 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 28 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 58 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 59 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 59 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 30 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 60 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 31 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 61 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 32 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 62 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 33 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 63 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 33 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 63 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 34 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 64 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 35 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 65 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 36 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 66 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 36 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 66 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 37 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 67 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 38 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 68 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 39 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 69 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 39 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 69 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 40 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 70 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 41 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 71 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 42 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 72 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 43 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 73 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 44 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 74 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 45 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 75 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 46 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 76 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 46 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 76 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 47 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 77 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 48 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 78 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 49 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 79 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 49 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 79 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 50 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 80 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 51 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 81 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 52 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 82 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 52 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 82 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 53 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 83 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 54 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 84 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 55 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 85 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 55 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 85 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 86 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 57 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 87 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 58 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 58 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 59 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 89 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 60 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 90 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 60 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 90 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 61 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 91 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 62 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 92 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 63 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 93 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 63 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 93 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 64 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 94 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 65 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 97 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 66 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 98 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 66 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 98 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 67 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 99 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 68 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 101 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 69 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 102 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 70 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 103 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 71 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 104 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 72 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 122 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 73 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 123 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 74 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 124 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 74 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 124 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 75 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 125 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 76 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 126 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 76 WHERE `plan` = 'dire_maul_west' AND `leg` = 2 AND `seq` = 126 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 3 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 21 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 3 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 21 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 4 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 22 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 4 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 22 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 5 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 24 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 6 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 25 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 7 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 26 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 8 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 27 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 9 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 28 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 10 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 29 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 11 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 30 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 12 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 31 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 13 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 32 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 14 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 33 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 15 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 34 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 16 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 35 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 36 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 37 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 19 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 38 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 20 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 39 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 21 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 40 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 22 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 41 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 23 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 42 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 24 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 43 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 25 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 44 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 25 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 44 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 26 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 45 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 27 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 46 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 28 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 47 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 48 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 30 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 49 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 31 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 50 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 32 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 51 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 33 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 52 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 61 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 61 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 13 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 16 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 14 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 17 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 15 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 18 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 16 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 19 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 20 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 21 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 19 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 22 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 20 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 23 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 21 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 24 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 22 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 25 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 23 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 26 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 24 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 27 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 25 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 28 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 26 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 29 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 27 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 30 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 28 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 31 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 32 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 30 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 33 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 31 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 34 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 32 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 35 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 33 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 36 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 33 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 36 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 34 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 37 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 35 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 38 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 36 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 39 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 36 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 39 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 37 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 40 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 38 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 41 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 39 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 42 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 39 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 42 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 40 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 43 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 41 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 44 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 42 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 45 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 42 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 45 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 43 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 46 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 44 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 47 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 45 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 48 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 45 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 48 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 46 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 49 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 47 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 50 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 47 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 50 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 48 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 51 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 49 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 52 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 50 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 53 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 51 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 54 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 52 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 55 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 53 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 56 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 54 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 57 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 54 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 57 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 55 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 58 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 56 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 59 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 57 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 60 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 57 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 60 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 58 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 61 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 59 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 62 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 60 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 63 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 60 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 63 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 61 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 64 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 62 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 65 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 62 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 65 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 63 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 66 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 64 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 67 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 65 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 68 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 65 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 68 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 66 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 69 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 67 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 70 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 68 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 71 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 69 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 72 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 70 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 73 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 71 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 74 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 71 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 74 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 72 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 75 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 73 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 76 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 74 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 77 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 75 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 78 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 76 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 79 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 77 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 80 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 78 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 81 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 79 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 82 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 80 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 83 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 81 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 84 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 82 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 85 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 83 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 86 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 84 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 87 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 85 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 85 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 88 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 86 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 89 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 87 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 90 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 88 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 91 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 89 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 92 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 90 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 93 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 91 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 94 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 91 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 94 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 92 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 95 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 93 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 96 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 94 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 97 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 94 WHERE `plan` = 'dire_maul_west' AND `leg` = 4 AND `seq` = 97 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 13 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 35 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 14 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 36 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 15 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 37 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 16 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 38 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 17 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 39 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 18 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 40 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 19 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 41 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 20 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 42 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 21 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 43 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 22 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 44 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 23 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 45 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 24 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 46 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 25 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 47 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 26 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 48 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 27 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 49 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 28 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 50 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 51 AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 29 WHERE `plan` = 'dire_maul_west' AND `leg` = 5 AND `seq` = 51 AND @dmw_ok = 1;
-- the parked rows to their legs, then whatever a second run parked goes again
UPDATE `ai_dungeon_step` SET `leg` = 0 WHERE `plan` = 'dire_maul_west' AND `leg` = 100 AND `seq` IN (75) AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `leg` = 2 WHERE `plan` = 'dire_maul_west' AND `leg` = 102 AND `seq` IN (19, 20, 21, 22) AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `leg` = 3 WHERE `plan` = 'dire_maul_west' AND `leg` = 103 AND `seq` IN (1, 2, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55) AND @dmw_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `leg` = 3 WHERE `plan` = 'dire_maul_west' AND `leg` = 103 AND `seq` IN (40, 41, 49, 54) AND @dmw_ok = 1;
UPDATE `ai_dungeon_step` SET `leg` = 4 WHERE `plan` = 'dire_maul_west' AND `leg` = 104 AND `seq` IN (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12) AND @dmw_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'dire_maul_west' AND `leg` IN (100, 102, 103, 104);
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_west' AND `leg` IN (100, 102, 103, 104);
COMMIT;
