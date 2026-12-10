SELECT entry,name FROM item_template WHERE entry IN (17202,21038,35557,900001,900002,900003);
SELECT entry,name,displayId,size FROM gameobject_template WHERE entry IN (178609,900004);
SELECT * FROM gameobject_loot_template WHERE Entry=900004;

SELECT * FROM spell_script_names WHERE spell_id IN (90001,90002,90003,-90001,-90002,-90003) OR ScriptName='Throw';
SELECT * FROM gameobject_template_addon WHERE entry=900004;
SELECT entry,spellid_1,spellcategory_1 FROM item_template WHERE spellid_1 IN (90001,90002,90003) OR spellcategory_1=9000;
