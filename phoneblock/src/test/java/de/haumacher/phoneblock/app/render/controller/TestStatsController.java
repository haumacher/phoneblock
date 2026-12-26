/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render.controller;

import static org.junit.jupiter.api.Assertions.assertEquals;

import org.junit.jupiter.api.Test;

/**
 * Test case for {@link StatsController}.
 */
public class TestStatsController {

	/**
	 * The agent map is built when the class loads: a duplicate key would break the statistics page.
	 */
	@Test
	void testRegisteredAgentLabels() {
		assertEquals("MySci_Fi_Phone_App", StatsController.DEFAULT_VISIBLE_AGENTS.get("MySciFiPhoneApp"));
		assertEquals("Telqivo", StatsController.DEFAULT_VISIBLE_AGENTS.get("Telqivo"));
		assertEquals("Phony", StatsController.DEFAULT_VISIBLE_AGENTS.get("Phony"));
		assertEquals("Smart Call Shield", StatsController.DEFAULT_VISIBLE_AGENTS.get("SmartCallShield"));
	}

}
