/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.net.URI;
import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;

import org.junit.jupiter.api.Test;

/**
 * Test case for the redirect URIs of registered third-party apps in {@link CreateAuthTokenServlet}.
 */
public class TestAppRegistration {

	@Test
	void testMySciFiPhoneApp() {
		assertRedirect("MySciFiPhoneApp", "myscifiphone", "phoneblock-auth");
	}

	@Test
	void testPhony() {
		assertRedirect("phony", "phony", "phoneblock-auth");
	}

	@Test
	void testSmartCallShield() {
		assertRedirect("SmartCallShield", "smartcallshield", "auth");
	}

	@Test
	void testSpamIdent() {
		assertRedirect("SpamIdent", "spamident", "phoneblock-auth");
	}

	@Test
	void testCallGate() {
		assertRedirect("CallGate", "callgate", "phoneblock-auth");
	}

	private static void assertRedirect(String appId, String scheme, String host) {
		// A state with characters that need encoding must arrive unchanged after decoding (#840).
		String state = "a1/b2+c3=&x y";
		String url = CreateAuthTokenServlet.redirectUrl(appId, "token-A", state, null, "/phoneblock");

		URI uri = URI.create(url);
		assertEquals(scheme, uri.getScheme());
		assertEquals(host, uri.getHost());
		assertEquals(Map.of("loginToken", "token-A", "state", state), query(uri));
	}

	@Test
	void testWithoutState() {
		String url = CreateAuthTokenServlet.redirectUrl("MySciFiPhoneApp", "token-A", null, null, "/phoneblock");
		assertEquals("myscifiphone://phoneblock-auth?loginToken=token-A", url);
	}

	@Test
	void testUnknownAppGetsMobileResponse() {
		String url = CreateAuthTokenServlet.redirectUrl("SomeUnregisteredApp", "token-A", "s", null, "/phoneblock");
		assertEquals("/phoneblock/mobile/response?loginToken=token-A", url);
	}

	private static Map<String, String> query(URI uri) {
		Map<String, String> result = new LinkedHashMap<>();
		for (String pair : uri.getRawQuery().split("&")) {
			int eq = pair.indexOf('=');
			result.put(pair.substring(0, eq), URLDecoder.decode(pair.substring(eq + 1), StandardCharsets.UTF_8));
		}
		return result;
	}

}
