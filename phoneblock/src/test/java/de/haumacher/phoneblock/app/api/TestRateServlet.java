/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.api;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import org.junit.jupiter.api.Test;

/**
 * Test for {@link RateServlet}.
 */
class TestRateServlet {

	private static final String DONGLE = "PhoneBlock-Dongle/2.0.3 (11111111-2222-3333-4444-555555555555)";

	/** The log explains a rejected number, but contains neither the number nor the device ID. */
	@Test
	void rejectionIsDescribedWithoutNumber() {
		String tooShort = RateServlet.describeRejection("+493212345678", "+49", DONGLE);
		assertTrue(tooShort.startsWith("TOO_SHORT_FOR_PREFIX, 12 digits, country +49, area code 032 needs "), tooShort);
		assertTrue(tooShort.endsWith(", client PhoneBlock-Dongle"), tooShort);
		assertFalse(tooShort.contains("12345678"), tooShort);

		String trunk = RateServlet.describeRejection("+49030123456", "+49", DONGLE);
		assertEquals("TRUNK_PREFIX_AFTER_COUNTRY_CODE, 11 digits, country +49, client PhoneBlock-Dongle", trunk);
	}

	@Test
	void clientNameIsSafeForTheLog() {
		assertTrue(RateServlet.describeRejection("", "+49", null).endsWith("NO_NUMBER, 0 digits, client unknown"));
		assertTrue(RateServlet.describeRejection("", "+49", "a\nb/1").endsWith(", client ab"));
		assertTrue(RateServlet.describeRejection("", "+49", "/1").endsWith(", client unknown"));
		assertTrue(RateServlet.describeRejection("", "+49", "x".repeat(200)).endsWith(", client " + "x".repeat(40)));
	}

}
