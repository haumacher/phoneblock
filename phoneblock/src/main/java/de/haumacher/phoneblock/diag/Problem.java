/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

/**
 * A problem found by a {@link ProblemCheck}.
 *
 * @param originId What has the problem: the device ID of a dongle, the user name of an answerbot, or
 *        the login name of the user for the address book.
 * @param userId The login name of the user concerned, <code>null</code> if unknown.
 * @param lastContact The last time it worked, 0 if never or unknown. A mail sent before that was
 *        about an earlier problem.
 * @param message The technical error message, <code>null</code> if there is none.
 * @param reported Whether the user is known to have been told, even if there is no case for it.
 */
public record Problem(String originId, String userId, long lastContact, String message, boolean reported) {
	// Pure data.
}
