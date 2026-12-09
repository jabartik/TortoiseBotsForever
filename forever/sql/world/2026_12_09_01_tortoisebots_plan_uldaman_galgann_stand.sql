-- uldaman (map 70), leg 7 galgann, TBF #1037 (dev run uld-dev-2-2004: the pull of group 4 (7290, step 82) wiped the party).
--
-- Group 4 stands at (3.4 383.6) and (-5.0 389.7); Galgann Firehammer 7291 and the Shadowforge Geologists 7030 (casters) stand 22-28 yd
-- north of it at y 411-418. The old row pulled from the pack's own footprint (-0.8 386.6), so the fight stood 22 yd from the nearest
-- Geologist and Galgann's group joined it. The pull is now a stand pull (flag 8192) from the row-9 stand (-4.4 365.0 -42.8, a point
-- the plan already walks, on the navmesh): 20 yd from the pack it owns, 46 yd from the Geologists, 38 yd from the 4848/4849 patrol.
-- Only two rows change (seq 7's point and seq 8's flag); no step is added or removed, the counts of the plan are unchanged.
-- Idempotent: both updates write fixed values. Never edit this file once applied; add a newer migration.

START TRANSACTION;
UPDATE `ai_dungeon_step` SET `x` = -4.400, `y` = 365.000, `z` = -42.800, `comment` = 'pull group 4 stand'
    WHERE `plan` = 'uldaman' AND `leg` = 7 AND `seq` = 7 AND `kind` = 'move';
UPDATE `ai_dungeon_step` SET `flags` = 8192
    WHERE `plan` = 'uldaman' AND `leg` = 7 AND `seq` = 8 AND `kind` = 'pull';
COMMIT;
