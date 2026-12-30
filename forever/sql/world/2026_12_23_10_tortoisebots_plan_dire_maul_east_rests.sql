-- TortoiseBotsForever: Dire Maul East, a full rest before pull group 34 (#1265)
-- New row leg 0 seq 132 (step 132), rest to 95 % health and mana for every member; every later leg 0 row moves up by one.
-- 379 -> 380 steps, 94 pull groups and the unit rows unchanged.
--
-- NOT PROVEN: not played with this row. Why: in the full run of 2026-12-23 on core 0.1.43 (379 of 379 steps, 8 deaths),
-- the fight with group 34 (then step 133) took 7 of the deaths and the only wipe; the healer went in with 66 % mana
-- (last reading before the fight) and ended it at 1 %, the party's lowest health 0 %.
-- Where the party rests: where the group 33 fight ends, in that run every member then stood at least 37 yd from group 34; the nearest living
-- unit of another row is 29 yd away (a patrol lane, at its nearest point).
-- Guards: one gate on the old pull row, and each moved row's own values; a second run changes nothing. One transaction;
-- never edit once applied.
START TRANSACTION;
-- the gate: every change below runs only while the pull of group 34 still stands at seq 133
SET @a := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (55.020)) < 0.05 AND ABS(`y` - (-397.990)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '11455,11454,11451');
-- leg 0 from seq 132 moves up by one, highest first
UPDATE `ai_dungeon_step` SET `seq` = 198
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 197 AND `kind` = 'boss' AND `entry` = 11490 AND ABS(`x` - (-34.983)) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-37.879)) < 0.05 AND `flags` = 262144 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-1.440)) < 0.05 AND ABS(`y` - (-435.030)) < 0.05 AND ABS(`z` - (-37.940)) < 0.05 AND `flags` = 0 AND `entries` = '13276,11457' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 196
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 195 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (1.067)) < 0.05 AND ABS(`y` - (-484.000)) < 0.05 AND ABS(`z` - (-36.251)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 195
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 194 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (2.133)) < 0.05 AND ABS(`y` - (-490.133)) < 0.05 AND ABS(`z` - (-36.251)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 194
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 193 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (46.133)) < 0.05 AND ABS(`y` - (-490.400)) < 0.05 AND ABS(`z` - (-38.651)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 193
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 192 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (93.067)) < 0.05 AND ABS(`y` - (-490.400)) < 0.05 AND ABS(`z` - (-44.785)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 192
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 191 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (104.267)) < 0.05 AND ABS(`y` - (-485.867)) < 0.05 AND ABS(`z` - (-47.718)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 191
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 190 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (105.867)) < 0.05 AND ABS(`y` - (-484.267)) < 0.05 AND ABS(`z` - (-47.718)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 190
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 189 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (110.400)) < 0.05 AND ABS(`y` - (-473.067)) < 0.05 AND ABS(`z` - (-50.651)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 189
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 188 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (110.400)) < 0.05 AND ABS(`y` - (-470.133)) < 0.05 AND ABS(`z` - (-50.918)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 188
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 187 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (105.867)) < 0.05 AND ABS(`y` - (-458.933)) < 0.05 AND ABS(`z` - (-53.851)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 187
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 186 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (104.267)) < 0.05 AND ABS(`y` - (-457.333)) < 0.05 AND ABS(`z` - (-53.851)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 186
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 185 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (93.067)) < 0.05 AND ABS(`y` - (-452.800)) < 0.05 AND ABS(`z` - (-56.785)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 185
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 184 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (86.450)) < 0.05 AND ABS(`y` - (-450.510)) < 0.05 AND ABS(`z` - (-56.930)) < 0.05 AND `flags` = 1 AND `entries` = '11456' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 184
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 183 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (55.000)) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-58.400)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (71.050)) < 0.05 AND ABS(`y` - (-426.360)) < 0.05 AND ABS(`z` - (-58.420)) < 0.05 AND `flags` = 0 AND `entries` = '11454,11455,11456,11452,11453' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 182
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 181 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (55.000)) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-58.400)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 181
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 180 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (30.000)) < 0.05 AND ABS(`y` - (-455.000)) < 0.05 AND ABS(`z` - (-58.400)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 180
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 179 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (50.560)) < 0.05 AND ABS(`y` - (-454.020)) < 0.05 AND ABS(`z` - (-58.430)) < 0.05 AND `flags` = 0 AND `entries` = '13197' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-8.510)) < 0.05 AND ABS(`y` - (-456.910)) < 0.05 AND ABS(`z` - (-58.630)) < 0.05 AND `flags` = 8192 AND `entries` = '13276,11457' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 178
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 177 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-36.070)) < 0.05 AND ABS(`y` - (-466.930)) < 0.05 AND ABS(`z` - (-58.440)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 177
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 176 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-31.050)) < 0.05 AND ABS(`y` - (-466.970)) < 0.05 AND ABS(`z` - (-58.440)) < 0.05 AND `flags` = 8192 AND `entries` = '13196,13197' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 176
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 175 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-48.035)) < 0.05 AND ABS(`y` - (-460.965)) < 0.05 AND ABS(`z` - (-58.420)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-69.650)) < 0.05 AND ABS(`y` - (-441.880)) < 0.05 AND ABS(`z` - (-58.610)) < 0.05 AND `flags` = 0 AND `entries` = '13276,11457' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 174
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 173 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-60.000)) < 0.05 AND ABS(`y` - (-455.000)) < 0.05 AND ABS(`z` - (-58.400)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 173
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 172 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-86.660)) < 0.05 AND ABS(`y` - (-463.250)) < 0.05 AND ABS(`z` - (-58.430)) < 0.05 AND `flags` = 0 AND `entries` = '11452,11453' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 172
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 171 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-115.000)) < 0.05 AND ABS(`y` - (-458.500)) < 0.05 AND ABS(`z` - (-58.400)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 171
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 170 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-118.933)) < 0.05 AND ABS(`y` - (-454.667)) < 0.05 AND ABS(`z` - (-58.362)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 170
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 169 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-124.533)) < 0.05 AND ABS(`y` - (-454.400)) < 0.05 AND ABS(`z` - (-58.095)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 169
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 168 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-128.000)) < 0.05 AND ABS(`y` - (-455.200)) < 0.05 AND ABS(`z` - (-55.962)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 168
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 167 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-132.000)) < 0.05 AND ABS(`y` - (-456.267)) < 0.05 AND ABS(`z` - (-53.829)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 167
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 166 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-137.067)) < 0.05 AND ABS(`y` - (-459.733)) < 0.05 AND ABS(`z` - (-50.095)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 166
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 165 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-141.600)) < 0.05 AND ABS(`y` - (-466.667)) < 0.05 AND ABS(`z` - (-45.562)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 165
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 164 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-142.400)) < 0.05 AND ABS(`y` - (-469.333)) < 0.05 AND ABS(`z` - (-44.229)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 164
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 163 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-143.733)) < 0.05 AND ABS(`y` - (-477.067)) < 0.05 AND ABS(`z` - (-40.495)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 163
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 162 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-142.133)) < 0.05 AND ABS(`y` - (-485.600)) < 0.05 AND ABS(`z` - (-36.495)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 162
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 161 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-139.200)) < 0.05 AND ABS(`y` - (-490.667)) < 0.05 AND ABS(`z` - (-33.562)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 161
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 160 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-137.600)) < 0.05 AND ABS(`y` - (-493.067)) < 0.05 AND ABS(`z` - (-32.495)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 160
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 159 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-132.533)) < 0.05 AND ABS(`y` - (-497.333)) < 0.05 AND ABS(`z` - (-29.295)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 159
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 158 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-128.000)) < 0.05 AND ABS(`y` - (-499.467)) < 0.05 AND ABS(`z` - (-26.895)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 158
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 157 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-123.733)) < 0.05 AND ABS(`y` - (-501.067)) < 0.05 AND ABS(`z` - (-24.762)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 157
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 156 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-113.867)) < 0.05 AND ABS(`y` - (-501.067)) < 0.05 AND ABS(`z` - (-20.229)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 156
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 155 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-106.667)) < 0.05 AND ABS(`y` - (-498.400)) < 0.05 AND ABS(`z` - (-16.495)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 155
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 154 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-100.267)) < 0.05 AND ABS(`y` - (-493.333)) < 0.05 AND ABS(`z` - (-12.495)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 154
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 153 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-98.400)) < 0.05 AND ABS(`y` - (-490.667)) < 0.05 AND ABS(`z` - (-11.162)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 153
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 152 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-91.733)) < 0.05 AND ABS(`y` - (-479.733)) < 0.05 AND ABS(`z` - (-5.562)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 152
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 151 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-91.200)) < 0.05 AND ABS(`y` - (-456.533)) < 0.05 AND ABS(`z` - (-3.962)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 151
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 150 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-91.467)) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND ABS(`z` - (-3.962)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 150
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 149 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-91.733)) < 0.05 AND ABS(`y` - (-443.200)) < 0.05 AND ABS(`z` - (-3.962)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 149
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 148 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-97.867)) < 0.05 AND ABS(`y` - (-425.333)) < 0.05 AND ABS(`z` - (-3.962)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 148
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 147 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-100.000)) < 0.05 AND ABS(`y` - (-415.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 147
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 146 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-104.310)) < 0.05 AND ABS(`y` - (-406.740)) < 0.05 AND ABS(`z` - (-4.220)) < 0.05 AND `flags` = 0 AND `entries` = '13196' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 146
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 145 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-82.790)) < 0.05 AND ABS(`y` - (-399.540)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '11451,11454,11455' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 145
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 144 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-68.000)) < 0.05 AND ABS(`y` - (-400.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 144
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 143 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-53.620)) < 0.05 AND ABS(`y` - (-402.890)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '13196' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 143
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 142 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-26.890)) < 0.05 AND ABS(`y` - (-399.320)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '11457,13276,11451' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 142
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 141 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-25.000)) < 0.05 AND ABS(`y` - (-440.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 141
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 140 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-40.280)) < 0.05 AND ABS(`y` - (-423.070)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 1 AND `entries` = '11456' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 140
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 139 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (-20.030)) < 0.05 AND ABS(`y` - (-462.310)) < 0.05 AND ABS(`z` - (-4.110)) < 0.05 AND `flags` = 0 AND `entries` = '11451,11454' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 139
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 138 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (0.000)) < 0.05 AND ABS(`y` - (-460.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 138
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 137 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (25.710)) < 0.05 AND ABS(`y` - (-460.230)) < 0.05 AND ABS(`z` - (-4.060)) < 0.05 AND `flags` = 0 AND `entries` = '13196' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 137
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 136 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (26.930)) < 0.05 AND ABS(`y` - (-433.180)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '11455' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 136
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 135 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (20.000)) < 0.05 AND ABS(`y` - (-425.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 135
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 134 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (16.290)) < 0.05 AND ABS(`y` - (-403.170)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '13197' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 134
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `kind` = 'pull' AND `entry` = 0 AND ABS(`x` - (55.020)) < 0.05 AND ABS(`y` - (-397.990)) < 0.05 AND ABS(`z` - (-4.040)) < 0.05 AND `flags` = 0 AND `entries` = '11455,11454,11451' AND @a = 1;
UPDATE `ai_dungeon_step` SET `seq` = 133
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 132 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (58.000)) < 0.05 AND ABS(`y` - (-420.000)) < 0.05 AND ABS(`z` - (-4.000)) < 0.05 AND `flags` = 0 AND `entries` = '' AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 198
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 197 AND `idx` = 0 AND `entry` = 11490 AND ABS(`x` - (-34.983)) < 0.05 AND ABS(`y` - (-448.000)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 0 AND `entry` = 13276 AND ABS(`x` - (-0.310)) < 0.05 AND ABS(`y` - (-437.867)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 1 AND `entry` = 13276 AND ABS(`x` - (-4.141)) < 0.05 AND ABS(`y` - (-437.184)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 2 AND `entry` = 13276 AND ABS(`x` - (2.824)) < 0.05 AND ABS(`y` - (-436.724)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 3 AND `entry` = 11457 AND ABS(`x` - (-1.570)) < 0.05 AND ABS(`y` - (-434.670)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 4 AND `entry` = 13276 AND ABS(`x` - (-6.084)) < 0.05 AND ABS(`y` - (-433.570)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 5 AND `entry` = 13276 AND ABS(`x` - (1.454)) < 0.05 AND ABS(`y` - (-433.333)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 197
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 196 AND `idx` = 6 AND `entry` = 13276 AND ABS(`x` - (-2.227)) < 0.05 AND ABS(`y` - (-431.869)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 185
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 184 AND `idx` = 0 AND `entry` = 11456 AND ABS(`x` - (86.450)) < 0.05 AND ABS(`y` - (-450.510)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `idx` = 0 AND `entry` = 11454 AND ABS(`x` - (68.800)) < 0.05 AND ABS(`y` - (-428.050)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `idx` = 1 AND `entry` = 11455 AND ABS(`x` - (70.080)) < 0.05 AND ABS(`y` - (-430.550)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `idx` = 2 AND `entry` = 11456 AND ABS(`x` - (72.670)) < 0.05 AND ABS(`y` - (-432.880)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `idx` = 3 AND `entry` = 11452 AND ABS(`x` - (74.955)) < 0.05 AND ABS(`y` - (-417.913)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 183
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 182 AND `idx` = 4 AND `entry` = 11453 AND ABS(`x` - (68.729)) < 0.05 AND ABS(`y` - (-422.430)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 180
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 179 AND `idx` = 0 AND `entry` = 13197 AND ABS(`x` - (50.560)) < 0.05 AND ABS(`y` - (-454.020)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 0 AND `entry` = 13276 AND ABS(`x` - (-13.787)) < 0.05 AND ABS(`y` - (-458.356)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 1 AND `entry` = 13276 AND ABS(`x` - (-10.474)) < 0.05 AND ABS(`y` - (-453.224)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 2 AND `entry` = 13276 AND ABS(`x` - (-11.998)) < 0.05 AND ABS(`y` - (-461.027)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 3 AND `entry` = 11457 AND ABS(`x` - (-7.676)) < 0.05 AND ABS(`y` - (-456.852)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 4 AND `entry` = 13276 AND ABS(`x` - (-3.900)) < 0.05 AND ABS(`y` - (-453.118)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 179
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 178 AND `idx` = 5 AND `entry` = 13276 AND ABS(`x` - (-3.248)) < 0.05 AND ABS(`y` - (-458.904)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 177
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 176 AND `idx` = 0 AND `entry` = 13196 AND ABS(`x` - (-36.070)) < 0.05 AND ABS(`y` - (-466.930)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 177
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 176 AND `idx` = 1 AND `entry` = 13197 AND ABS(`x` - (-26.030)) < 0.05 AND ABS(`y` - (-467.010)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 0 AND `entry` = 13276 AND ABS(`x` - (-60.447)) < 0.05 AND ABS(`y` - (-446.932)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 1 AND `entry` = 13276 AND ABS(`x` - (-64.679)) < 0.05 AND ABS(`y` - (-444.555)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 2 AND `entry` = 13276 AND ABS(`x` - (-74.071)) < 0.05 AND ABS(`y` - (-435.728)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 3 AND `entry` = 13276 AND ABS(`x` - (-72.185)) < 0.05 AND ABS(`y` - (-440.498)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 4 AND `entry` = 11457 AND ABS(`x` - (-70.063)) < 0.05 AND ABS(`y` - (-444.010)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 175
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 174 AND `idx` = 5 AND `entry` = 13276 AND ABS(`x` - (-76.446)) < 0.05 AND ABS(`y` - (-439.563)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 173
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 172 AND `idx` = 0 AND `entry` = 11452 AND ABS(`x` - (-80.410)) < 0.05 AND ABS(`y` - (-463.990)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 173
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 172 AND `idx` = 1 AND `entry` = 11453 AND ABS(`x` - (-86.160)) < 0.05 AND ABS(`y` - (-461.220)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 173
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 172 AND `idx` = 2 AND `entry` = 11452 AND ABS(`x` - (-93.420)) < 0.05 AND ABS(`y` - (-464.540)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 147
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 146 AND `idx` = 0 AND `entry` = 13196 AND ABS(`x` - (-104.311)) < 0.05 AND ABS(`y` - (-406.742)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 146
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 145 AND `idx` = 0 AND `entry` = 11451 AND ABS(`x` - (-77.700)) < 0.05 AND ABS(`y` - (-394.980)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 146
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 145 AND `idx` = 1 AND `entry` = 11454 AND ABS(`x` - (-79.960)) < 0.05 AND ABS(`y` - (-399.070)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 146
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 145 AND `idx` = 2 AND `entry` = 11455 AND ABS(`x` - (-83.360)) < 0.05 AND ABS(`y` - (-400.090)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 146
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 145 AND `idx` = 3 AND `entry` = 11451 AND ABS(`x` - (-90.140)) < 0.05 AND ABS(`y` - (-404.020)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 144
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 143 AND `idx` = 0 AND `entry` = 13196 AND ABS(`x` - (-53.620)) < 0.05 AND ABS(`y` - (-402.890)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 143
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 142 AND `idx` = 0 AND `entry` = 11457 AND ABS(`x` - (-20.190)) < 0.05 AND ABS(`y` - (-400.040)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 143
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 142 AND `idx` = 1 AND `entry` = 13276 AND ABS(`x` - (-27.200)) < 0.05 AND ABS(`y` - (-400.320)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 143
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 142 AND `idx` = 2 AND `entry` = 11451 AND ABS(`x` - (-33.290)) < 0.05 AND ABS(`y` - (-397.610)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 143
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 142 AND `idx` = 3 AND `entry` = 11451 AND ABS(`x` - (-14.498)) < 0.05 AND ABS(`y` - (-399.140)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 141
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 140 AND `idx` = 0 AND `entry` = 11456 AND ABS(`x` - (-40.280)) < 0.05 AND ABS(`y` - (-423.070)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 140
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 139 AND `idx` = 0 AND `entry` = 11451 AND ABS(`x` - (-14.490)) < 0.05 AND ABS(`y` - (-462.124)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 140
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 139 AND `idx` = 1 AND `entry` = 11451 AND ABS(`x` - (-24.980)) < 0.05 AND ABS(`y` - (-463.130)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 140
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 139 AND `idx` = 2 AND `entry` = 11454 AND ABS(`x` - (-20.620)) < 0.05 AND ABS(`y` - (-461.690)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 138
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 137 AND `idx` = 0 AND `entry` = 13196 AND ABS(`x` - (25.710)) < 0.05 AND ABS(`y` - (-460.230)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 137
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 136 AND `idx` = 0 AND `entry` = 11455 AND ABS(`x` - (26.930)) < 0.05 AND ABS(`y` - (-433.180)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 137
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 136 AND `idx` = 1 AND `entry` = 11455 AND ABS(`x` - (24.320)) < 0.05 AND ABS(`y` - (-447.602)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 135
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 134 AND `idx` = 0 AND `entry` = 13197 AND ABS(`x` - (16.290)) < 0.05 AND ABS(`y` - (-403.170)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 134
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `idx` = 0 AND `entry` = 11455 AND ABS(`x` - (50.950)) < 0.05 AND ABS(`y` - (-400.930)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 134
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `idx` = 1 AND `entry` = 11454 AND ABS(`x` - (59.770)) < 0.05 AND ABS(`y` - (-399.490)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 134
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `idx` = 2 AND `entry` = 11451 AND ABS(`x` - (64.730)) < 0.05 AND ABS(`y` - (-396.140)) < 0.05 AND @a = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 134
  WHERE `plan` = 'dire_maul_east' AND `leg` = 0 AND `seq` = 133 AND `idx` = 3 AND `entry` = 11451 AND ABS(`x` - (44.620)) < 0.05 AND ABS(`y` - (-395.410)) < 0.05 AND @a = 1;
-- the full rest where the pull of group 33 ends; if nothing moved above, seq 132 exists and this is a no-op
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `flags`, `timeout_s`, `entries`, `comment`) VALUES
('dire_maul_east', 0, 132, 'rest', 0, 62.180, -444.610, -4.020, 0, 0, 0, 1048576, 0, '', 'full rest before pull group 34')
ON DUPLICATE KEY UPDATE `seq` = `seq`;
COMMIT;
