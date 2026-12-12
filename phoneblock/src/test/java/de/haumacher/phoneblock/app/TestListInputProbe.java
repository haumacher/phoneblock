/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.util.List;
import java.util.Locale;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.ListInput.Reason;
import de.haumacher.phoneblock.app.ListInput.Rejection;

/**
 * Review probe for {@link ListInput} (#848): a user outside Germany, prefixes written with spaces,
 * stray stars, and the feedback message in another locale.
 */
public class TestListInputProbe {

	private static final String CH = "+41";

	@Test
	void testSwissUserNationalAndForeignEntries() {
		ListInput.Result result = ListInput.parse("044 123 45*\n+49 30 1234*\n044 765 43 21\n0049 40 1234567", CH, true);

		// National entries are interpreted with the user's dial prefix, not the German one.
		assertEquals(List.of(NumberAnalyzer.toId("+41 44 765 43 21", CH), NumberAnalyzer.toId("+49 40 1234567", CH)),
			result.numbers());
		assertEquals(List.of(NumberAnalyzer.toWildcardId("+41 44 123 45", CH), NumberAnalyzer.toWildcardId("+49 30 1234", CH)),
			result.wildcards());
		assertEquals(List.of(), result.rejected());

		// The stored prefix keeps its country: the same wildcard read with a German dial prefix is
		// still the Swiss one.
		String swiss = result.wildcards().get(0);
		assertEquals(swiss, NumberAnalyzer.toWildcardId(NumberAnalyzer.toInternationalFormat(swiss), NumberAnalyzer.GERMAN_DIAL_PREFIX));
	}

	@Test
	void testStrayStars() {
		ListInput.Result result = ListInput.parse("*, **, 0301234**, *0301234", NumberAnalyzer.GERMAN_DIAL_PREFIX, true);
		assertEquals(List.of(), result.numbers());
		assertEquals(List.of(), result.wildcards());
		assertEquals(List.of(
			new Rejection("*", Reason.WILDCARD_INVALID, null),
			new Rejection("**", Reason.WILDCARD_POSITION, null),
			new Rejection("0301234**", Reason.WILDCARD_POSITION, null),
			new Rejection("*0301234", Reason.WILDCARD_POSITION, null)),
			result.rejected());
	}

	@Test
	void testWhitelistRejectsEveryStarButKeepsNumbers() {
		ListInput.Result result = ListInput.parse("0301234*;030 1234567;0301*", NumberAnalyzer.GERMAN_DIAL_PREFIX, false);
		assertEquals(List.of("0301234567"), result.numbers());
		assertEquals(List.of(), result.wildcards());
		assertEquals(List.of(
			new Rejection("0301234*", Reason.WILDCARD_NOT_ALLOWED, null),
			new Rejection("0301*", Reason.WILDCARD_NOT_ALLOWED, null)),
			result.rejected());

		// No wildcard suggestion on a page that has no wildcards.
		ListInput.Result shortOnWhitelist = ListInput.parse("0301", NumberAnalyzer.GERMAN_DIAL_PREFIX, false);
		assertEquals(Reason.TOO_SHORT, shortOnWhitelist.rejected().get(0).reason());
	}

	@Test
	void testMessageInOtherLocaleNamesEveryEntry() {
		ListInput.Result result = ListInput.parse("030 1234567, 0402222*, 0301, 0301*234", NumberAnalyzer.GERMAN_DIAL_PREFIX, true);
		String message = SettingsServlet.listMessage(Locale.US, result);
		for (String expected : List.of("+49301234567", "+49402222*", "0301*", "0301*234")) {
			assertEquals(true, message.contains(expected), () -> "Missing '" + expected + "' in: " + message);
		}
		// One line each for numbers, wildcards and the rejected header, plus one per rejected entry.
		assertEquals(5, message.split("\n").length, message);
	}
}
