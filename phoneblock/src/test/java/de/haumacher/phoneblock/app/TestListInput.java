/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.List;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.ListInput.Reason;
import de.haumacher.phoneblock.app.ListInput.Rejection;

/**
 * Test case for {@link ListInput} (#848).
 */
public class TestListInput {

	private static final String DE = NumberAnalyzer.GERMAN_DIAL_PREFIX;

	@Test
	void testMixedInputAllSeparators() {
		ListInput.Result result = ListInput.parse("030 1234567\n+49301234*, ;\n\n0401111*;0221 9876543", DE, true);

		assertEquals(List.of(NumberAnalyzer.toId("030 1234567", DE), NumberAnalyzer.toId("0221 9876543", DE)),
			result.numbers());
		assertEquals(List.of("0301234567", "02219876543"), result.numbers());
		assertEquals(List.of("0301234", "0401111"), result.wildcards());
		assertEquals(List.of(), result.rejected());
	}

	@Test
	void testWindowsLineBreaksAndDuplicates() {
		ListInput.Result result = ListInput.parse("030 1234567\r\n+49 30 1234567\r\n0401111*\r\n+49401111*", DE, true);
		assertEquals(List.of("0301234567"), result.numbers());
		assertEquals(List.of("0401111"), result.wildcards());
		assertEquals(List.of(), result.rejected());
	}

	@Test
	void testBlankInput() {
		assertTrue(ListInput.parse(null, DE, true).isEmpty());
		assertTrue(ListInput.parse("", DE, true).isEmpty());
		assertTrue(ListInput.parse(" ,; \n\n ", DE, true).isEmpty());
	}

	@Test
	void testRejectedEntriesKeepValidOnes() {
		ListInput.Result result = ListInput.parse("0301*234, 0301, abc, 03*, 0402222*, 040 7654321", DE, true);

		assertEquals(List.of("0407654321"), result.numbers());
		assertEquals(List.of("0402222"), result.wildcards());
		assertEquals(List.of(
			new Rejection("0301*234", Reason.WILDCARD_POSITION, null),
			new Rejection("0301", Reason.TOO_SHORT_USE_WILDCARD, "0301*"),
			new Rejection("abc", Reason.INVALID_NUMBER, null),
			new Rejection("03*", Reason.WILDCARD_INVALID, null)),
			result.rejected());
	}

	/**
	 * A misplaced '*' must be rejected, although number normalization would silently drop it and
	 * turn the entry into a valid number.
	 */
	@Test
	void testMisplacedStarNotTakenAsNumber() {
		ListInput.Result result = ListInput.parse("030*1234567, **, 0301234**", DE, true);
		assertEquals(List.of(), result.numbers());
		assertEquals(List.of(), result.wildcards());
		assertEquals(List.of(
			new Rejection("030*1234567", Reason.WILDCARD_POSITION, null),
			new Rejection("**", Reason.WILDCARD_POSITION, null),
			new Rejection("0301234**", Reason.WILDCARD_POSITION, null)),
			result.rejected());
	}

	@Test
	void testWhitelistRejectsWildcards() {
		ListInput.Result result = ListInput.parse("0401111*, 0301*234, 0301, 040 7654321", DE, false);
		assertEquals(List.of("0407654321"), result.numbers());
		assertEquals(List.of(), result.wildcards());
		assertEquals(List.of(
			new Rejection("0401111*", Reason.WILDCARD_NOT_ALLOWED, null),
			new Rejection("0301*234", Reason.WILDCARD_NOT_ALLOWED, null),
			// No wildcard suggestion where wildcards are not possible.
			new Rejection("0301", Reason.TOO_SHORT, null)),
			result.rejected());
	}

}
