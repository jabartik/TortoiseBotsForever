-- The Shadowfang Keep entrance scene figure can be called into combat by nearby worgs.
-- UNIT_FLAG_IMMUNE_TO_NPC (0x200) blocks creature assists. The scene uses dialogue and casts on itself.
-- The update is safe to repeat and preserves the other flags.
UPDATE `creature_template` SET `unit_flags` = `unit_flags` | 0x200 WHERE `entry` = 10000;
