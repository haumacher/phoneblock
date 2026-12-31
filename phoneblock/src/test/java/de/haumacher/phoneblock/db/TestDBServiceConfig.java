/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.HashMap;
import java.util.Map;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.config.DBConfig;

/**
 * Tests the settings {@link DBService} reads from system properties.
 */
public class TestDBServiceConfig {

	private final Map<String, String> _before = new HashMap<>();

	@AfterEach
	void restoreProperties() {
		_before.forEach((name, value) -> {
			if (value == null) {
				System.clearProperty(name);
			} else {
				System.setProperty(name, value);
			}
		});
	}

	@Test
	void testEveryProperty() {
		DBConfig config = config();
		for (String property : config.properties()) {
			Object expected = otherValue(config.get(property));
			setProperty(property, expected.toString());

			assertTrue(DBService.setFromSystemProperty(config, property), property);
			assertEquals(expected, config.get(property), property);
		}
	}

	@Test
	void testInvalidValueKeepsDefault() {
		DBConfig config = config();
		for (String value : new String[] {"", "none", "90 95", "99999999999"}) {
			setProperty(DBConfig.PORT__PROP, value);
			assertTrue(DBService.setFromSystemProperty(config, DBConfig.PORT__PROP));
			assertEquals(9095, config.getPort(), value);
		}

		config.setSendWelcomeMails(true);
		setProperty(DBConfig.SEND_WELCOME_MAILS__PROP, "yes");
		assertTrue(DBService.setFromSystemProperty(config, DBConfig.SEND_WELCOME_MAILS__PROP));
		assertTrue(config.isSendWelcomeMails());
	}

	@Test
	void testNotSet() {
		DBConfig config = config();
		setProperty(DBConfig.PORT__PROP, null);
		assertFalse(DBService.setFromSystemProperty(config, DBConfig.PORT__PROP));
		assertEquals(9095, config.getPort());
	}

	private static DBConfig config() {
		return DBConfig.create().setUrl("jdbc:h2:mem:test").setUser("phone").setPassword("block").setPort(9095);
	}

	/** A value of the same type that differs from the given one. */
	private static Object otherValue(Object value) {
		Object result;
		if (value instanceof Integer) {
			result = ((Integer) value) + 1;
		} else if (value instanceof Boolean) {
			result = !((Boolean) value);
		} else {
			result = value + "-other";
		}
		assertNotEquals(value, result);
		return result;
	}

	private void setProperty(String property, String value) {
		String name = "db." + property;
		_before.putIfAbsent(name, System.getProperty(name));
		if (value == null) {
			System.clearProperty(name);
		} else {
			System.setProperty(name, value);
		}
	}

}
