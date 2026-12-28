/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

/**
 * A problem of a device that its user should get a mail about.
 *
 * @param rule The {@code LIVE} rule that found the problem.
 * @param source The source of the notification.
 * @param originId The device.
 * @param userId The login name of the user owning the device.
 */
public record UserProblem(DiagRule rule, String source, String originId, String userId) {

	/** Records that the user got a mail about this problem, so that no other one follows while it lasts. */
	void recordSent(DiagnosticsMapper mapper, long now) {
		// A case that was only recorded in SHADOW is replaced.
		mapper.clearNotifications(rule.getId(), originId, now);
		mapper.insertNotification(source, originId, userId, rule.getId(), "SENT", false, now, now);
	}
}
