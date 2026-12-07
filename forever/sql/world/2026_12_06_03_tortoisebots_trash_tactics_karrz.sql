-- Trash tactics for Gnomeregan (90), Blackrock Depths (230), Wailing Caverns (43) and Ragefire Chasm (389) (TBF #955),
-- ported from Karrz's ForeverCore branch `forever-bots` (DungeonTacticsData_gnomer.cpp, _brd.cpp, _wc.cpp and _rfc.cpp
-- at c34ff4b395), GPL-2.0-or-later, used with credit. Data rows and mapping only, no donor C++.
--
-- The rows key a trash creature (boss_entry) the way the boss rows key a boss: `interrupt` names the cast the party
-- must kick (read by the interrupt rotation, AiPlayerbot.DungeonRunInterruptOrder), `dispel_priority` ranks a cleanse
-- (AiPlayerbot.DungeonRunAuraTactics, severity 2 or more, priority 4 - severity). Every spell is one the creature casts
-- in the Forever world AI and the core can kick (data/boss/karrz_trash_import.csv lists every candidate and the
-- reason for each drop).
--
-- The Druid of the Fang's three interrupts (8040, 5187, 9532) already ship in 2026_11_22_30_tortoisebots_boss_tactics_wc.sql
-- and are not repeated; this file adds its Druid's Slumber cleanse.
--
-- Idempotent: INSERT IGNORE, so an operator row on the same key keeps its values. Never edit this file once applied;
-- add a newer migration.

INSERT IGNORE INTO `ai_boss_tactic`
(`map`, `boss_entry`, `kind`, `target_entry`, `spell_id`, `priority`, `param`, `hp_min`, `hp_max`, `comment`)
VALUES
(43, 3840, 'dispel_priority', 0, 8040, 1, 0, 0, 100, 'Druid of the Fang: Druid''s Slumber 8040 (dispel, severity 3)'),
(43, 5056, 'dispel_priority', 0, 7399, 2, 0, 0, 100, 'Deviate Dreadfang: Terrify 7399 (dispel, severity 2)'),
(90, 6329, 'interrupt', 0, 9771, 0, 0, 0, 100, 'Irradiated Pillager: Radiation Bolt 9771 (interrupt, severity 2)'),
(90, 6392, 'interrupt', 0, 22167, 0, 0, 0, 100, 'Holdout Medic: Heal 22167 (interrupt, severity 3)'),
(230, 8895, 'interrupt', 0, 13952, 0, 0, 0, 100, 'Anvilrage Officer: Holy Light 13952 (interrupt, severity 3)'),
(230, 8896, 'interrupt', 0, 9053, 0, 0, 0, 100, 'Shadowforge Peasant: Fireball 9053 (interrupt, severity 1)'),
(230, 8896, 'interrupt', 0, 11642, 0, 0, 0, 100, 'Shadowforge Peasant: Heal 11642 (interrupt, severity 3)'),
(230, 8898, 'interrupt', 0, 15493, 0, 0, 0, 100, 'Anvilrage Marshal: Holy Light 15493 (interrupt, severity 3)'),
(230, 8900, 'interrupt', 0, 13748, 0, 0, 0, 100, 'Doomforge Arcanasmith: Arcane Bolt 13748 (interrupt, severity 2)'),
(230, 8902, 'interrupt', 0, 9613, 0, 0, 0, 100, 'Shadowforge Citizen: Shadow Bolt 9613 (interrupt, severity 1)'),
(230, 8904, 'interrupt', 0, 12471, 0, 0, 0, 100, 'Shadowforge Senator: Shadow Bolt 12471 (interrupt, severity 2)'),
(230, 8904, 'interrupt', 0, 14034, 0, 0, 0, 100, 'Shadowforge Senator: Fireball 14034 (interrupt, severity 2)'),
(230, 8904, 'interrupt', 0, 15498, 0, 0, 0, 100, 'Shadowforge Senator: Holy Smite 15498 (interrupt, severity 1)'),
(230, 8909, 'interrupt', 0, 15242, 0, 0, 0, 100, 'Fireguard: Fireball 15242 (interrupt, severity 2)'),
(230, 8910, 'interrupt', 0, 12742, 0, 0, 0, 100, 'Blazing Fireguard: Immolate 12742 (interrupt, severity 1)'),
(230, 8913, 'interrupt', 0, 12466, 0, 0, 0, 100, 'Twilight Emissary: Fireball 12466 (interrupt, severity 1)'),
(230, 8913, 'interrupt', 0, 13748, 0, 0, 0, 100, 'Twilight Emissary: Arcane Bolt 13748 (interrupt, severity 2)'),
(230, 8913, 'interrupt', 0, 15043, 0, 0, 0, 100, 'Twilight Emissary: Frostbolt 15043 (interrupt, severity 2)'),
(230, 8915, 'interrupt', 0, 12466, 0, 0, 0, 100, 'Twilight''s Hammer Ambassador: Fireball 12466 (interrupt, severity 1)'),
(230, 8915, 'interrupt', 0, 13748, 0, 0, 0, 100, 'Twilight''s Hammer Ambassador: Arcane Bolt 13748 (interrupt, severity 2)'),
(230, 8915, 'interrupt', 0, 15043, 0, 0, 0, 100, 'Twilight''s Hammer Ambassador: Frostbolt 15043 (interrupt, severity 2)'),
(389, 11319, 'interrupt', 0, 9532, 0, 0, 0, 100, 'Ragefire Shaman: Lightning Bolt 9532 (interrupt, severity 2)'),
(389, 11319, 'interrupt', 0, 11986, 0, 0, 0, 100, 'Ragefire Shaman: Healing Wave 11986 (interrupt, severity 3)'),
(389, 11324, 'interrupt', 0, 20791, 0, 0, 0, 100, 'Searing Blade Warlock: Shadow Bolt 20791 (interrupt, severity 2)');
