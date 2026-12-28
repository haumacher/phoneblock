/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import de.haumacher.phoneblock.db.DongleNames;

/**
 * A dongle of a user as it is named in a mail.
 */
public class UserDongle {
	private String deviceId;
	private String label;
	private long lastAccess;

	public String getDeviceId() { return deviceId; }
	public void setDeviceId(String deviceId) { this.deviceId = deviceId; }

	/** The label of its API token. */
	public String getLabel() { return label; }
	public void setLabel(String label) { this.label = label; }

	/** Time of the last contact, 0 if there was none. */
	public long getLastAccess() { return lastAccess; }
	public void setLastAccess(long lastAccess) { this.lastAccess = lastAccess; }

	/** Whether the user gave the dongle a name. */
	public boolean hasName() {
		return DongleNames.isName(label);
	}

	/** The start of the device ID: enough to tell the dongles of a user apart. */
	public String shortId() {
		return deviceId.length() > 8 ? deviceId.substring(0, 8) : deviceId;
	}
}
