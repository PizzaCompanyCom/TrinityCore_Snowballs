-- Remove spawned piles and all distributed items from characters first.
START TRANSACTION;
DELETE l FROM gameobject_loot_template l JOIN gameobject_template g ON g.entry=l.Entry WHERE l.Entry=900004 AND l.Item IN (900001,900002,900003) AND g.ScriptName='go_festival_snow_pile';
DELETE a FROM gameobject_template_addon a JOIN gameobject_template g ON g.entry=a.entry WHERE a.entry=900004 AND g.ScriptName='go_festival_snow_pile';
DELETE FROM gameobject_template WHERE entry=900004 AND ScriptName='go_festival_snow_pile';
DELETE FROM item_template WHERE entry IN (900001,900002,900003) AND ScriptName='' AND spellid_1=entry-810000;
DELETE FROM spell_script_names WHERE spell_id IN (90001,90002,90003) AND ScriptName='Throw';
COMMIT;
