/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.analysis;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;

import java.util.List;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.CsvSource;

import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.location.Countries;
import de.haumacher.phoneblock.location.model.Country;

/**
 * Test for the national spellings and the country-specific international prefixes accepted by
 * {@link NumberAnalyzer} (#432).
 */
class TestNationalSpelling {

	@ParameterizedTest
	@CsvSource({
		// +1: The trunk prefix 1 is optional for a complete 10-digit number.
		"'202-555-0123', +1, +12025550123",
		"'(202) 555-0123', +1, +12025550123",
		"'202 555 0123', +1, +12025550123",
		"'1 202 555 0123', +1, +12025550123",
		"'+1 202 555 0123', +1, +12025550123",
		"'011 1 202 555 0123', +1, +12025550123",
		"'011 49 30 12345678', +1, +493012345678",
		"'00 49 30 12345678', +1, +493012345678",

		// Germany
		"'030 12345678', +49, +493012345678",
		"'+49 30 12345678', +49, +493012345678",
		"'0049 30 12345678', +49, +493012345678",

		// Italy (no trunk prefix, the 0 belongs to the area code)
		"'06 12345678', +39, +390612345678",
		"'+39 06 12345678', +39, +390612345678",
		"'0039 06 12345678', +39, +390612345678",

		// Russia (trunk prefix 8, international prefix 810)
		"'8 495 123 45 67', +7, +74951234567",
		"'+7 495 123 45 67', +7, +74951234567",
		"'007 495 123 45 67', +7, +74951234567",
		"'810 7 495 123 45 67', +7, +74951234567",
		"'810 49 30 12345678', +7, +493012345678",

		// Japan (trunk prefix 0, international prefix 010)
		"'03 1234 5678', +81, +81312345678",
		"'+81 3 1234 5678', +81, +81312345678",
		"'0081 3 1234 5678', +81, +81312345678",
		"'010 81 3 1234 5678', +81, +81312345678",
		"'010 49 30 12345678', +81, +493012345678",

		// International prefixes extending 00 win over 00 (Australia 0011, Brazil 0014).
		"'0011 49 30 12345678', +61, +493012345678",
		"'00 49 30 12345678', +61, +493012345678",
		"'0014 49 30 12345678', +55, +493012345678",

		// Kenya: 000 is the international prefix there, not "no number".
		"'000 49 30 12345678', +254, +493012345678",

		// Samoa: international prefix 0, numbers without trunk prefix.
		"'0 49 30 12345678', +685, +493012345678",
		"'00 49 30 12345678', +685, +493012345678",
	})
	void testAccepted(String input, String dialPrefix, String expectedPlus) {
		PhoneNumer number = NumberAnalyzer.extractNumber(input, dialPrefix);
		assertNotNull(number, input + " with dial prefix " + dialPrefix);
		assertEquals(expectedPlus, number.getPlus());
		assertNull(NumberAnalyzer.diagnose(input, dialPrefix));
	}

	@ParameterizedTest
	@CsvSource({
		// +1: 7-digit local numbers (the area code is not known).
		"'555 0123', +1, TOO_SHORT",
		// +1: 10 digits starting with 1 (trunk prefix and only 9 digits).
		"'120 255 5012', +1, TOO_SHORT",
		// +1: 10 digits starting with 0.
		"'020 255 5012', +1, MISSING_TRUNK_PREFIX",
		// +1: More than 10 digits without trunk prefix.
		"'202 555 01234', +1, NO_NUMBER",
		// Germany: national number without the leading 0.
		"'30 12345678', +49, MISSING_TRUNK_PREFIX",
		// A country code never starts with 0.
		"'000 49 30 12345678', +49, NO_NUMBER",
	})
	void testRejected(String input, String dialPrefix, NumberRejection.Reason expected) {
		assertNull(NumberAnalyzer.extractNumber(input, dialPrefix));
		assertEquals(expected, NumberAnalyzer.diagnose(input, dialPrefix).getReason());
	}

	@ParameterizedTest
	@CsvSource({
		"'030 12345678', +49",
		"'+1 202 555 0123', +49",
		"'202 555 0123', +1",
		"'+49 30 12345678', +1",
		"'06 12345678', +39",
		"'+49 30 12345678', +39",
		"'8 495 123 45 67', +7",
		"'+49 30 12345678', +7",
		"'03 1234 5678', +81",
		"'+49 30 12345678', +81",
	})
	void testDialCanBeParsedAgain(String input, String dialPrefix) {
		PhoneNumer number = NumberAnalyzer.extractNumber(input, dialPrefix);
		assertNotNull(number);
		PhoneNumer again = NumberAnalyzer.extractNumber(number.getDial(), dialPrefix);
		assertNotNull(again, "Dial format " + number.getDial() + " not accepted.");
		assertEquals(number.getPlus(), again.getPlus());
	}

	/**
	 * The dial format of every country (its first international prefix) can be parsed again by a
	 * user of that country.
	 */
	@Test
	void testDialCanBeParsedAgainInAllCountries() {
		for (List<Country> countries : Countries.BY_DIAL_PREFIX.values()) {
			for (String dialPrefix : countries.get(0).getDialPrefixes()) {
				for (String plus : List.of("+493012345678", "+12025550123", "+390612345678")) {
					PhoneNumer number = NumberAnalyzer.analyze(plus, dialPrefix);
					assertNotNull(number);
					PhoneNumer again = NumberAnalyzer.analyze(number.getDial(), dialPrefix);
					assertNotNull(again, "Dial format " + number.getDial() + " not accepted for " + dialPrefix);
					assertEquals(plus, again.getPlus(), "Dial format " + number.getDial() + " for " + dialPrefix);
				}
			}
		}
	}

	@ParameterizedTest
	@CsvSource({
		// +1: national prefix with and without trunk prefix, international prefix 011.
		"'202 555', +1, 001202555",
		"'1 202 555', +1, 001202555",
		"'011 49 30', +1, 030",
		"'00 49 30', +1, 030",
		// Russia: trunk prefix 8 and international prefix 810.
		"'8 495', +7, 007495",
		"'810 49 30', +7, 030",
		// Japan: international prefix 010.
		"'010 49 30', +81, 030",
		"'03 1234', +81, 008131234",
		// Italy: no trunk prefix, the 0 belongs to the area code.
		"'06 1234', +39, 0039061234",
	})
	void testWildcardId(String input, String dialPrefix, String expected) {
		assertEquals(expected, NumberAnalyzer.toWildcardId(input, dialPrefix));
	}

	@ParameterizedTest
	@CsvSource({
		// +1: Neither trunk prefix nor area code.
		"'0202', +1",
		// Germany: national prefix without the leading 0.
		"'30 1234', +49",
	})
	void testWildcardIdRejected(String input, String dialPrefix) {
		assertNull(NumberAnalyzer.toWildcardId(input, dialPrefix));
	}

}
