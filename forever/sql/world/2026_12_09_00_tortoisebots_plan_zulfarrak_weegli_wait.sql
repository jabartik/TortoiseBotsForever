-- zulfarrak: step 263 of the thirteenth live run (TBF #1008). After the pyramid event the plan's gossip with Weegli Blastfuse
-- (7607, leg 15 seq 2) paused the run: "cmd gossip 7607 refused: no-npc: No living NPC of entry 7607 is within 40 yd". The
-- order went out in the same second the instance phase (data 1) read 8: classic_instance_zulfarrak then walks him (a forced
-- walk) from the foot of the stairs (1878 1227.7 9.5), or from where he stood in the wave, to this row's point (1877.52 1199.63
-- 8.87), 28 yd or more at walking speed, and the module searches only 40 yd around the bot. The row now carries flag 4194304
-- (kPlanFlagWaitForNpc): a "no-npc" answer that is not the dead-NPC wording is asked again every 5 s for the row's
-- timeout, set to 90 s; a Weegli who died in the waves still pauses, after the 90 s, naming what was waited for (the door cannot
-- be opened without him).
--
-- Idempotent: one UPDATE of the plan's own row. Never edit this file once applied; add a newer migration.

UPDATE `ai_dungeon_step` SET `flags` = 4194304, `timeout_s` = 90,
`comment` = 'talk to 7607, menu index 0 (cmd gossip option 1): Weegli walks here from the stairs'' foot once data 1 reads 8, so a no-npc answer is retried for 90 s; no door blast without him'
WHERE `plan` = 'zulfarrak' AND `leg` = 15 AND `seq` = 2 AND `kind` = 'gossip';
