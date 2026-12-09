-- Uldaman (map 70), the Archaedas event, TBF #1163 (live run uld-60-1601: three attempts, two wipes after 110-140 s).
-- The only kill_first row kept the damage on the Earthen Guardians while the two Vault Warders woke at 33 % and killed the
-- group, and every healer and ranged seat stood on a Guardian statue (0 yd), 13 yd from the wall line and 18-19 yd from a
-- warder, so a waking add's nearest target was a caster (the tank's hold spot was 6 yd from a Guardian too). Now the
-- Custodians (their Reconstruct 10260 heals him below 50 %) and the Guardians die first, a warder's presence opens a
-- priority-0 row to burn Archaedas (his death despawns the warders and every statue), the seats move east inside the
-- guardian ring, and the tank holds beside his spawn. No C++ change: rows only.
-- Idempotent: the rows are deleted, then inserted, and the hold spot is a fixed UPDATE. Never edit this file once applied.
START TRANSACTION;
DELETE FROM `ai_boss_tactic` WHERE `map` = 70 AND `kind` = 'kill_first'
    AND ((`boss_entry` = 2748 AND `target_entry` IN (7076, 7309)) OR (`boss_entry` = 10120 AND `target_entry` = 2748));
INSERT INTO `ai_boss_tactic`
(`map`, `boss_entry`, `kind`, `target_entry`, `spell_id`, `priority`, `param`, `comment`) VALUES
(70, 2748, 'kill_first', 7309, 0, 1, 0, 'Archaedas: the Earthen Custodians 7309 first, an awake one casts Reconstruct 10260 on him below 50 percent'),
(70, 2748, 'kill_first', 7076, 0, 2, 0, 'Archaedas: the six Earthen Guardians 7076 woken at 66 percent'),
(70, 10120, 'kill_first', 2748, 0, 0, 0, 'Vault Warders 10120 wake at 33 percent: burn Archaedas, his death despawns them and every statue');

DELETE FROM `ai_boss_stand` WHERE `map` = 70 AND `boss_entry` = 2748;
INSERT INTO `ai_boss_stand`
(`map`, `boss_entry`, `anchor`, `anchor_x`, `anchor_y`, `anchor_r`, `role`, `side`, `seq`, `x`, `y`, `z`, `slots`,
 `comment`) VALUES
(70, 2748, 1, 104.34, 272.31, 8, 'healer', 0, 0, 113.0, 277.0, -51.7, 1, 'Archaedas #1163: east of the boss, off the guardian ring, farther from both Vault Warders than the tank'),
(70, 2748, 1, 104.34, 272.31, 8, 'ranged', 0, 0, 112.0, 275.5, -51.7, 1, 'Archaedas #1163: east of the boss, off the guardian ring, farther from both Vault Warders than the tank'),
(70, 2748, 1, 104.34, 272.31, 8, 'ranged', 0, 1, 114.0, 278.0, -51.7, 1, 'Archaedas #1163: east of the boss, off the guardian ring, farther from both Vault Warders than the tank');

UPDATE `ai_dungeon_step` SET `x` = 102.000, `y` = 271.000, `z` = -51.700
    WHERE `plan` = 'uldaman' AND `leg` = 13 AND `seq` = 4 AND `kind` = 'hold';
COMMIT;
