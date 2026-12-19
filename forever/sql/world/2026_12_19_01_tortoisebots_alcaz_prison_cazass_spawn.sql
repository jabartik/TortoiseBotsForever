-- Alcaz Prison (map 2994): the Ca'zass plan step relies on Tidemistress Ca'zass's spawn (guid 48186004, entry
-- 255997 at -8797.0 2965.6 18.7, spawnDifficulties '1,201'), which core 0.1.43 restores from live kills in
-- sql/custom/world/2026_12_13_34_world_forever_alcaz_cazass_spawn.sql. Carry the same row for a world without the
-- core custom file; idempotent INSERT IGNORE on the spawn guid, never deleting an existing row.
INSERT IGNORE INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnDifficulties`, `phaseUseFlags`, `PhaseId`, `PhaseGroup`, `terrainSwapMap`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`, `curHealthPct`, `MovementType`, `npcflag`, `unit_flags`, `unit_flags2`, `unit_flags3`, `ScriptName`, `StringId`, `VerifiedBuild`) VALUES
(48186004, 255997, 2994, 16620, 16620, '1,201', 0, 0, 0, -1, 0, 0, -8797.0, 2965.6, 18.7, 4.712, 86400, 0, 0, NULL, 0, NULL, NULL, NULL, NULL, '', NULL, 0);
