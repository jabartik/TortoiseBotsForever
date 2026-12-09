-- Issue #1071: remove the four ai_dungeon_boss rows that name Turtle-only bosses. On Forever these entries are
-- retail NPCs with no spawns (Razorfen Kraul 62503, Blackfathom Deeps 62530 Velthelaxx, Scarlet Monastery Armory
-- 61982 and Library 61983), so a row would only mark an unrelated creature as a boss if one were ever spawned.
-- The plan sources no longer name them; the export only upserts boss rows, so this DELETE is the cleanup.
-- Idempotent: a second run deletes nothing.
DELETE FROM `ai_dungeon_boss` WHERE (`map`, `entry`) IN ((47, 62503), (48, 62530), (189, 61982), (189, 61983));
