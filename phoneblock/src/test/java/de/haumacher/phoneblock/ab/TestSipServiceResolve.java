/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.ab;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;

import org.junit.jupiter.api.Test;
import org.zoolu.net.AddressType;

/**
 * Tests which hosts {@link SipService} uses as IPv4 address without a DNS lookup.
 */
public class TestSipServiceResolve {

	@Test
	void testAddressIsNotLookedUp() {
		for (String address : new String[] {
			"203.0.113.7", "10.0.0.1", "198.51.100.0", "0.0.0.0", "192.0.2.10", "198.51.100.23", "255.255.255.255"
		}) {
			assertEquals(address, SipService.resolve(AddressType.IP4, address));
		}
	}

	@Test
	void testHostNameIsNoAddress() {
		for (String name : new String[] {
			"", "example.com", "203.0.113", "203.0.113.7.", "203.0.113.7.example.com", "203.0.113.7.1", "203.0.113.x",
			"203-0-113-7", "a203.0.113.7", "203..113.7", "256.0.113.7", "203.0.113.1000", "203.00.113.7", "203.0.113.07"
		}) {
			assertFalse(SipService.isIPv4Address(name), name);
		}
	}

}
