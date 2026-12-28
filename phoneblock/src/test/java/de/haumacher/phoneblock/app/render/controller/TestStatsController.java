/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render.controller;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import org.junit.jupiter.api.Test;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;

/**
 * Test case for {@link StatsController}.
 */
public class TestStatsController {

	/**
	 * The agent map is built when the class loads: a duplicate key would break the statistics page.
	 */
	@Test
	void testRegisteredAgentLabels() {
		assertEquals("MySci_Fi_Phone_App", StatsController.KNOWN_AGENTS.get("MySciFiPhoneApp"));
		assertEquals("Telqivo", StatsController.KNOWN_AGENTS.get("Telqivo"));
		assertEquals("Phony", StatsController.KNOWN_AGENTS.get("Phony"));
		assertEquals("Smart Call Shield", StatsController.KNOWN_AGENTS.get("SmartCallShield"));
		assertEquals("Spam-Ident", StatsController.KNOWN_AGENTS.get("SpamIdent"));
		assertEquals("CallGate", StatsController.KNOWN_AGENTS.get("CallGate"));
	}

	/**
	 * With all clients turned on in the legend, no two lines look the same.
	 */
	@Test
	void testEveryClientHasItsOwnColor() throws Exception {
		Map<String, List<Integer>> perAgent = new LinkedHashMap<>();
		for (String agent : StatsController.KNOWN_AGENTS.keySet()) {
			perAgent.put(agent, List.of(1, 2));
		}

		JsonNode datasets = new ObjectMapper()
			.readTree(StatsController.installationDatasets(perAgent, List.of(1, 2), "Answerbots"));

		Set<String> colors = new HashSet<>();
		for (JsonNode dataset : datasets) {
			String color = dataset.get("borderColor").asText();
			assertTrue(colors.add(color), dataset.get("label").asText() + ": " + color);
		}
	}

	/**
	 * The five biggest clients and the answerbots are visible, the others only in the legend.
	 */
	@Test
	void testSmallerClientsHidden() throws Exception {
		Map<String, List<Integer>> perAgent = new LinkedHashMap<>();
		perAgent.put("FRITZOS_CardDAV_Client", List.of(8, 9));
		perAgent.put("PhoneBlockMobile", List.of(7, 8));
		perAgent.put("SpamBlocker", List.of(6, 7));
		perAgent.put("PhoneBlock-Dongle", List.of(5, 6));
		perAgent.put("AntiScam", List.of(4, 5));
		perAgent.put("kallm", List.of(3, 4));
		perAgent.put("Telqivo", List.of(2, 3));

		JsonNode datasets = new ObjectMapper()
			.readTree(StatsController.installationDatasets(perAgent, List.of(1, 2), "Answerbots"));

		List<String> labels = new ArrayList<>();
		List<String> hidden = new ArrayList<>();
		for (JsonNode dataset : datasets) {
			String label = dataset.get("label").asText();
			labels.add(label);
			if (dataset.path("hidden").asBoolean()) {
				hidden.add(label);
			}
		}
		assertEquals(List.of("Fritz!Box", "PhoneBlock Mobile", "SpamBlocker", "PhoneBlock Dongle",
			"Anti Scam", "Kallm", "Telqivo", "Answerbots"), labels);
		assertEquals(List.of("Kallm", "Telqivo"), hidden);
		assertEquals("[3,4]", datasets.get(5).get("data").toString());
	}

	@Test
	void testNoClients() throws Exception {
		JsonNode datasets = new ObjectMapper()
			.readTree(StatsController.installationDatasets(Map.of(), List.of(0, 0), "Answerbots"));

		assertEquals(1, datasets.size());
		assertEquals("Answerbots", datasets.get(0).get("label").asText());
	}

	/**
	 * The template embeds the chart data unescaped: a label must not break the JSON or the page.
	 */
	@Test
	void testLabelEscaping() throws Exception {
		String label = "a \"quoted\" \\ back</pre><script>&amp;";

		StringBuilder js = new StringBuilder();
		StatsController.jsString(js, label);

		assertEquals(label, new ObjectMapper().readTree(js.toString()).asText());
		assertFalse(js.toString().matches(".*[<>&].*"), js.toString());
	}

}
