-- Execute in world database. Plain INSERT intentionally rejects existing IDs.
-- Run preflight first. Do not use on production.
DELIMITER $$
CREATE PROCEDURE festival_snowballs_install_900001()
BEGIN
DECLARE EXIT HANDLER FOR SQLEXCEPTION BEGIN ROLLBACK; RESIGNAL; END;
START TRANSACTION;
IF EXISTS (SELECT 1 FROM item_template WHERE entry BETWEEN 900001 AND 900004) OR EXISTS (SELECT 1 FROM gameobject_template WHERE entry BETWEEN 900001 AND 900004) OR EXISTS (SELECT 1 FROM gameobject_loot_template WHERE Entry=900004) OR EXISTS (SELECT 1 FROM gameobject_template_addon WHERE entry=900004) OR EXISTS (SELECT 1 FROM spell_script_names WHERE spell_id IN (90001,90002,90003,-90001,-90002,-90003) OR ScriptName='Throw') OR NOT EXISTS (SELECT 1 FROM gameobject_template WHERE entry=178609) THEN
 SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Festival ID collision or missing source pile';
END IF;
INSERT INTO `item_template` (`entry`,`class`,`subclass`,`name`,`displayid`,`Quality`,`Flags`,`BuyCount`,`BuyPrice`,`SellPrice`,`AllowableClass`,`AllowableRace`,`ItemLevel`,`stackable`,`bonding`,`spellid_1`,`spelltrigger_1`,`spellcharges_1`,`spellcooldown_1`,`spellcategory_1`,`spellcategorycooldown_1`,`ScriptName`,`VerifiedBuild`) VALUES
(900001,15,3,'Festival Snowball',29169,1,64,1,0,0,-1,-1,5,200,1,90001,0,-1,1000,9000,1000,'',12340),
(900002,15,3,'Festival Hardpacked Snowball',29169,1,64,1,0,0,-1,-1,5,200,1,90002,0,-1,3000,9000,1000,'',12340),
(900003,15,3,'Festival Huge Snowball',29169,1,64,1,0,0,-1,-1,5,200,1,90003,0,-1,5000,9000,1000,'',12340);
INSERT INTO `gameobject_template` (`entry`,`type`,`displayId`,`name`,`size`,`Data0`,`Data1`,`Data3`,`ScriptName`,`VerifiedBuild`)
SELECT 900004,3,`displayId`,'Festival Snow Pile',`size`,0,900004,1,'go_festival_snow_pile',12340 FROM `gameobject_template` WHERE `entry`=178609;
INSERT INTO `gameobject_template_addon` (`entry`,`faction`,`flags`,`mingold`,`maxgold`,`artkit0`,`artkit1`,`artkit2`,`artkit3`)
SELECT 900004,`faction`,`flags`,0,0,`artkit0`,`artkit1`,`artkit2`,`artkit3` FROM `gameobject_template_addon` WHERE entry=178609;
INSERT INTO `gameobject_loot_template` (`Entry`,`Item`,`Reference`,`Chance`,`QuestRequired`,`LootMode`,`GroupId`,`MinCount`,`MaxCount`,`Comment`) VALUES
(900004,900001,0,100,0,1,0,3,5,'Festival Snowball'),
(900004,900002,0,30,0,1,0,3,5,'Festival Hardpacked Snowball'),
(900004,900003,0,10,0,1,0,3,5,'Festival Huge Snowball');
INSERT INTO spell_script_names (spell_id, ScriptName) VALUES (90001,'Throw'),(90002,'Throw'),(90003,'Throw');
COMMIT;
END$$
DELIMITER ;
CALL festival_snowballs_install_900001();
DROP PROCEDURE festival_snowballs_install_900001;
