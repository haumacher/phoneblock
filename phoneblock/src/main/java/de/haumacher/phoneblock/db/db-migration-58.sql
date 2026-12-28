-- One diagnostics mail about all problems of a user: the greeting and the closing move from the
-- templates of the problems to the template 'help-frame'. Texts changed through the API keep
-- their changes.
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(REPLACE(BODY, '<p>Hallo,</p>', ''), '<p>Viele Gruesse<br/>Dein PhoneBlock-Team</p>', '') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(REPLACE(BODY, '<p>Hello,</p>', ''), '<p>Best regards,<br/>Your PhoneBlock team</p>', '') WHERE LANG = 'en';
-- The German texts were written without umlauts.
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'Geraet', 'Gerät') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'geraete', 'geräte') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'pruefe', 'prüfe') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'fuer', 'für') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'oberflaeche', 'oberfläche') WHERE LANG = 'de';
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'ausser ', 'außer ') WHERE LANG = 'de';
INSERT INTO DIAG_TEMPLATE (TEMPLATE_KEY, LANG, SUBJECT, BODY, UPDATED) VALUES
	('help-frame', 'de', 'Hinweise zu deinem PhoneBlock-Dongle',
	 '<p>Hallo,</p>{problems}<p>Viele Grüße<br/>Dein PhoneBlock-Team</p>', 0),
	('help-frame', 'en', 'Notes on your PhoneBlock dongle',
	 '<p>Hello,</p>{problems}<p>Best regards,<br/>Your PhoneBlock team</p>', 0);
