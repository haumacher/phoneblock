/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Map;

import jakarta.servlet.http.HttpSession;

/**
 * An {@link HttpSession} for tests that only stores attributes.
 */
public final class FakeSession {

	private FakeSession() {
		// Factory.
	}

	/**
	 * Creates a session with attribute storage only.
	 */
	public static HttpSession create() {
		Map<String, Object> attributes = new HashMap<>();
		return (HttpSession) Proxy.newProxyInstance(FakeSession.class.getClassLoader(),
			new Class<?>[] { HttpSession.class }, (proxy, method, args) -> {
				switch (method.getName()) {
					case "getAttribute": return attributes.get(args[0]);
					case "setAttribute": attributes.put((String) args[0], args[1]); return null;
					case "removeAttribute": attributes.remove(args[0]); return null;
					case "getId": return "test-session";
					default: throw new UnsupportedOperationException(method.getName());
				}
			});
	}
}
