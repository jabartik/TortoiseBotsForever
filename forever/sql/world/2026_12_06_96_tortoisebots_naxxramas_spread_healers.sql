-- These Naxxramas spacing rules include healers; AQ spacing deliberately leaves them on their seats.
UPDATE `ai_boss_tactic` SET `tactic_mode`='with_healers'
WHERE `map`=533 AND `boss_entry` IN (15989,15990) AND `kind`='spread'
 AND `target_entry`=0 AND `spell_id`=0 AND `tactic_mode`='';
