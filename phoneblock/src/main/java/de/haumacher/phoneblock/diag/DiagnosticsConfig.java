/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import javax.naming.Context;
import javax.naming.InitialContext;
import javax.naming.NamingException;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

/**
 * Reads the settings {@code java:comp/env/diagnostics/*} from JNDI, or from {@code -Ddiagnostics.*}
 * system properties (with a dot for each further slash of the name); see {@code JNDI-CONFIGURATION.md}.
 */
class DiagnosticsConfig {

	private static final Logger LOG = LoggerFactory.getLogger(DiagnosticsConfig.class);

	static String strProp(String name, String defaultValue) {
		try {
			InitialContext initCtx = new InitialContext();
			Context envCtx = (Context) initCtx.lookup("java:comp/env");
			Object value = envCtx.lookup("diagnostics/" + name);
			if (value != null) {
				return value.toString();
			}
		} catch (NamingException ex) {
			// Fall through to system property / default.
		}
		return System.getProperty("diagnostics." + name.replace('/', '.'), defaultValue);
	}

	static int intProp(String name, int defaultValue) {
		String value = strProp(name, null);
		if (value == null) {
			return defaultValue;
		}
		try {
			return Integer.parseInt(value.trim());
		} catch (NumberFormatException ex) {
			LOG.warn("Invalid integer for diagnostics.{}: '{}' — using {}.", name, value, defaultValue);
			return defaultValue;
		}
	}

	static boolean boolProp(String name, boolean defaultValue) {
		String value = strProp(name, null);
		return value == null ? defaultValue : Boolean.parseBoolean(value.trim());
	}
}
