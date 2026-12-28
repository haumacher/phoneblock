/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

/**
 * The sink a {@link DiagnosticsMatcher} routes a confirmed, thresholded match to.
 * The matcher owns detection and the latch; the notifier owns the actual side
 * effect (mail, dev digest) and its own guards (kill switch, caps). Only invoked
 * for {@code LIVE} rules — {@code SHADOW} matches are recorded as dry-run
 * projections without touching the notifier.
 */
public interface Notifier {

	/**
	 * Reports a problem for a {@code USER}-actor rule.
	 *
	 * <p>
	 * Nothing is sent at once: the problems of a user go into one mail at the end of the run. Until
	 * the mail is sent, there is no case, so a problem whose mail is held back (kill switch, cap, no
	 * address) is reported again by the next run.
	 * </p>
	 */
	void notifyUser(UserProblem problem);

	/** Emits a developer alert for a {@code DEV}-actor rule (firmware/server bugs). */
	void notifyDev(DiagRule rule, String source, String originId, String userId);
}
