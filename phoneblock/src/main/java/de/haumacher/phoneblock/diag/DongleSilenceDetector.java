/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.HashSet;
import java.util.Set;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.db.Users;

/**
 * Detects dongles that have gone <em>silent</em> — no token use (daily self-test)
 * for several days, so the device is likely decommissioned or the user needs a
 * nudge. An absence signal, invisible to the log-signature matcher, so it runs
 * its own query over {@code TOKENS}; but it reuses the notification ledger
 * (latch, audit), the mail templates and the caps/kill-switch via
 * {@link MailNotifier}.
 *
 * <p>Routing is governed by the seeded carrier rule
 * {@code "Dongle silent (no contact)"} (SHADOW → dry-run projection, LIVE → mail),
 * so it promotes through the same REST flow as every other rule.</p>
 */
public class DongleSilenceDetector {

	private static final Logger LOG = LoggerFactory.getLogger(DongleSilenceDetector.class);

	/** The seeded carrier rule that holds this detector's state/actor/template. */
	public static final String RULE_NAME = "Dongle silent (no contact)";

	private static final long DAY_MS = 86_400_000L;

	/**
	 * A device without contact for longer than this is given up: its user gets no mail any more (e.g.
	 * when the rule is set to {@code LIVE}).
	 */
	static final int MAX_SILENCE_DAYS = 30;

	private final int _silenceDays;

	public DongleSilenceDetector(int silenceDays) {
		_silenceDays = silenceDays;
	}

	/** Outcome of one silence pass: devices newly recorded in SHADOW, and cases closed. */
	public record Stats(int recorded, int cleared) {}

	public Stats run(DiagnosticsMapper mapper, Users users, Notifier notifier, long now) {
		DiagRule rule = mapper.getRuleByName(RULE_NAME);
		if (rule == null || DiagRule.DISABLED.equals(rule.getState()) || DiagRule.DRAFT.equals(rule.getState())) {
			return new Stats(0, 0);
		}

		long cutoff = now - _silenceDays * DAY_MS;
		boolean live = DiagRule.LIVE.equals(rule.getState()) && DiagRule.ACTOR_USER.equals(rule.getActor());

		// The notification's source is the carrier rule's scope by construction, so
		// rule.source == notification.source is an invariant (nothing keys on it — it
		// is audit metadata filterable via GET /notifications?source=). Guard null,
		// since an all-sources rule would violate the NOT NULL column.
		String source = rule.getSource() != null ? rule.getSource() : "DONGLE-LIVENESS";

		// Rearm: a device that has checked in again (last access back within the
		// window) clears its latched silence notification.
		int cleared = mapper.clearReturnedSilentNotifications(rule.getId(), cutoff, now);

		// A case only recorded in SHADOW must not keep the mail from being sent. It stays open until
		// then, so the devices given up remain visible.
		Set<String> known = new HashSet<>(live
			? mapper.sentNotificationOrigins(rule.getId())
			: mapper.activeNotificationOrigins(rule.getId()));

		int recorded = 0;
		for (SilentDongle device : mapper.findSilentDongles(now - MAX_SILENCE_DAYS * DAY_MS, cutoff)) {
			if (known.contains(device.getDeviceId())) {
				continue; // already latched — one nudge per silence period.
			}
			String userName = users.getUserName(device.getUserId());

			if (live) {
				notifier.notifyUser(new UserProblem(rule, source, device.getDeviceId(), userName));
			} else {
				// SHADOW: project what LIVE would do, send nothing.
				mapper.insertNotification(source, device.getDeviceId(), userName, rule.getId(),
					"PENDING", true, now, null);
				recorded++;
			}
		}

		if (recorded > 0 || cleared > 0) {
			LOG.info("Dongle silence check: {} silent device(s) recorded, {} rearmed.", recorded, cleared);
		}
		return new Stats(recorded, cleared);
	}
}
