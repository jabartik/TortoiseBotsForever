-- TortoiseBotsForever: Dire Maul North after its regression run on core 0.1.43 (#1265)
-- Two changes: the Wandering Eye 14386 goes on the plan's kill_first list (it summons Netherwalkers), and Captain
-- Kromcrush 14325's kill_first row names himself instead of the two Gordok Reavers 11450 he calls below 50 %.
--
-- PROVEN (live segments, two tries each):
--   * steps 138-146 with the Eye on the list: 2 of 2 without a death. The rule "the Eye dies first" was NOT seen to act
--     (the Eye walked into step 142 and died, no sample showed a bot targeting it), so its effect is unproven.
--   * step 184, Captain Kromcrush first: 2 of 2 tries that reached it, no wipe at the step, 1 and 3 deaths.
-- NOT PROVEN / OPEN: step 182 (three Gordok Reavers, one of them a spawn no row owns) FAILS, both tries that reached it
-- wiped the party; nothing here changes it. No full run with these rows. Both tries ran with the interrupt and aura
-- order keys off.
-- Guards carry the old value of each row, so a second run changes nothing. One transaction; never edit once applied.
START TRANSACTION;
UPDATE `ai_dungeon_plan` SET `kill_first` = '14386'
  WHERE `plan` = 'dire_maul_north' AND `kill_first` = '';
UPDATE `ai_boss_tactic` SET `target_entry` = 14325, `comment` = 'Captain Kromcrush dies before the two Gordok Reavers 11450 he calls below 50 percent'
  WHERE `map` = 429 AND `boss_entry` = 14325 AND `kind` = 'kill_first' AND `target_entry` = 11450;
COMMIT;
