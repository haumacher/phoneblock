/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import de.haumacher.phoneblock.app.api.DeviceLinks;

/**
 * The names users give their dongles.
 *
 * <p>
 * The name of a dongle is the label of its API token: chosen when linking the dongle, changed in the
 * settings or by the dongle itself.
 * </p>
 */
public class DongleNames {

	/** The label of all dongles whose user did not choose a name. */
	public static final String DEFAULT = DeviceLinks.DEFAULT_LABEL;

	/** Whether the given label was chosen by the user. */
	public static boolean isName(String label) {
		return label != null && !label.isBlank() && !DEFAULT.equalsIgnoreCase(label.strip());
	}

	/** The label for a name entered by the user, {@link #DEFAULT} if there is none. */
	public static String toLabel(String input) {
		return DeviceLinks.cleanLabel(input);
	}

	/** The name for the given label, empty if the user did not choose one. */
	public static String toName(String label) {
		return isName(label) ? label.strip() : "";
	}

}
