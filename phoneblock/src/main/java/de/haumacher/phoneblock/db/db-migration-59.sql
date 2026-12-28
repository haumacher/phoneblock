-- The diagnostics mails call a dongle by the name its user gave it, instead of its device ID, and say
-- when it had contact for the last time.
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, '(Gerät {deviceId})', '{device}');
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, '(device {deviceId})', '{device}');
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'hat sich seit mehreren Tagen nicht mehr bei PhoneBlock', 'hat sich seit dem {lastContact} nicht mehr bei PhoneBlock');
UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, 'has not contacted PhoneBlock for several days', 'has not contacted PhoneBlock since {lastContact}');
INSERT INTO DIAG_TEMPLATE (TEMPLATE_KEY, LANG, SUBJECT, BODY, UPDATED) VALUES
	('help-devices', 'de', 'Deine PhoneBlock-Dongles',
	 '<p>Deine Dongles und ihr letzter Kontakt zu PhoneBlock:</p><ul>{devices}</ul><p>In deinen <a href="{settingsUrl}">Einstellungen</a> kannst du jedem Dongle einen Namen geben, der dann in solchen Mails steht.</p>', 0),
	('help-devices', 'en', 'Your PhoneBlock dongles',
	 '<p>Your dongles and their last contact with PhoneBlock:</p><ul>{devices}</ul><p>In your <a href="{settingsUrl}">settings</a> you can give each dongle a name, which is then used in mails like this one.</p>', 0);
