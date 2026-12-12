/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.shared;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNull;

import java.util.List;

import org.junit.jupiter.api.Test;

/**
 * Test for {@link PhoneHash#toInternationalForm(String, String, List, List)}.
 */
class TestPhoneHash {

	/**
	 * The methods without international prefixes keep their behavior (used by the answer bot).
	 */
	@Test
	void testLegacyBehavior() {
		assertEquals("+493012345678", PhoneHash.toInternationalForm("03012345678"));
		assertEquals("+493012345678", PhoneHash.toInternationalForm("00493012345678"));
		assertEquals("+493012345678", PhoneHash.toInternationalForm("+493012345678"));
		assertNull(PhoneHash.toInternationalForm("000493012345678"));
		assertNull(PhoneHash.toInternationalForm("3012345678"));
		assertNull(PhoneHash.toInternationalForm("030123"));

		assertEquals("+74951234567", PhoneHash.toInternationalForm("84951234567", "+7", List.of("8")));
		// Without international prefixes, 810 is read as trunk prefix 8.
		assertEquals("+710493012345678", PhoneHash.toInternationalForm("810493012345678", "+7", List.of("8")));
		assertEquals("+390612345678", PhoneHash.toInternationalForm("0612345678", "+39", List.of("")));
	}

	@Test
	void testNoInternationalPrefixesLikeLegacy() {
		for (String phone : List.of("03012345678", "00493012345678", "+493012345678", "000493012345678", "00", "0")) {
			assertEquals(PhoneHash.toInternationalForm(phone, "+49", List.of("0")),
				PhoneHash.toInternationalForm(phone, "+49", List.of("0"), null), phone);
			assertEquals(PhoneHash.toInternationalForm(phone, "+49", List.of("0")),
				PhoneHash.toInternationalForm(phone, "+49", List.of("0"), List.of()), phone);
		}
	}

	@Test
	void testInternationalPrefixBeforeTrunkPrefix() {
		List<String> trunk = List.of("8");
		List<String> intl = List.of("810");
		assertEquals("+493012345678", PhoneHash.toInternationalForm("810493012345678", "+7", trunk, intl));
		assertEquals("+493012345678", PhoneHash.toInternationalForm("00493012345678", "+7", trunk, intl));
		assertEquals("+74951234567", PhoneHash.toInternationalForm("84951234567", "+7", trunk, intl));
		assertEquals("+74951234567", PhoneHash.toInternationalForm("+74951234567", "+7", trunk, intl));
	}

	@Test
	void testLongestInternationalPrefixWins() {
		// Australia: 0011 before 00.
		assertEquals("+493012345678", PhoneHash.toInternationalForm("0011493012345678", "+61", List.of("0"), List.of("0011")));
		assertEquals("+493012345678", PhoneHash.toInternationalForm("00493012345678", "+61", List.of("0"), List.of("0011")));
		// Samoa: 00 before 0.
		assertEquals("+493012345678", PhoneHash.toInternationalForm("00493012345678", "+685", List.of(""), List.of("0")));
		assertEquals("+493012345678", PhoneHash.toInternationalForm("0493012345678", "+685", List.of(""), List.of("0")));
	}

	@Test
	void testCountryCodeNeverStartsWithZero() {
		// Kenya: 000 is an international prefix.
		assertEquals("+493012345678", PhoneHash.toInternationalForm("000493012345678", "+254", List.of("0"), List.of("000")));
		assertNull(PhoneHash.toInternationalForm("0000493012345678", "+254", List.of("0"), List.of("000")));
		assertNull(PhoneHash.toInternationalForm("000493012345678", "+49", List.of("0"), List.of("00")));
	}

	@Test
	void testMatchInternationalPrefix() {
		assertEquals("011", PhoneHash.matchInternationalPrefix("011493012345678", List.of("011")));
		assertEquals("00", PhoneHash.matchInternationalPrefix("00493012345678", List.of("011")));
		assertEquals("00", PhoneHash.matchInternationalPrefix("00493012345678", null));
		assertNull(PhoneHash.matchInternationalPrefix("03012345678", List.of("011")));
		assertNull(PhoneHash.matchInternationalPrefix("0110493012345678", List.of("011")));
	}

}
