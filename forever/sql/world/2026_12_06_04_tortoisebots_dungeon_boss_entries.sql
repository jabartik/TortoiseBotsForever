-- TortoiseBots on ForeverCore: four dungeon bosses that carry ai_boss_tactic rows but are named by no plan boss step
-- and no ai_dungeon_boss row, so DungeonPlanTable::IsBossEntry (ai/playerbot/DungeonPlanPolicy.h, read from
-- ai_dungeon_boss by DungeonPlanMgr.cpp and from the plans' boss steps at the seal) did not know them (TBF #955):
-- Sneed 643 and Cookie 645 (Deadmines, map 36; the plan's boss step is his Shredder 642), Lady Anacondra 3671
-- (Wailing Caverns, map 43) and Archaedas 2748 (Uldaman, map 70; the plan only holds at him).
--
-- Idempotent: INSERT IGNORE on the primary key (map, entry).

INSERT IGNORE INTO `ai_dungeon_boss` (`map`, `entry`, `name`) VALUES
(36, 643, 'Sneed'),
(36, 645, 'Cookie'),
(43, 3671, 'Lady Anacondra'),
(70, 2748, 'Archaedas');
