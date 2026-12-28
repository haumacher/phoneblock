/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.List;

import org.apache.ibatis.session.SqlSession;

import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;

/**
 * Finds users whose Fritz!Box no longer fetches the address book.
 *
 * @param enabled See {@link ProblemCheck#enabled()}.
 */
public record AddressBookCheck(boolean enabled) implements ProblemCheck {

	/** See {@link ProblemCheck#name()}. */
	public static final String NAME = "address-book";

	private static final long HOUR_MS = 3_600_000L;
	private static final long DAY_MS = 24 * HOUR_MS;

	@Override
	public String name() {
		return NAME;
	}

	@Override
	public String source() {
		return "ADDRESS-BOOK";
	}

	@Override
	public int outageLimit() {
		return 50;
	}

	@Override
	public List<Problem> find(SqlSession session, long now) {
		// Users that did not fetch the address book for three days, but did so (or registered) in the
		// month before.
		long inactiveSince = now - now % (12 * HOUR_MS) - HOUR_MS - 3 * DAY_MS;
		return session.getMapper(Users.class).getInactiveUsers(inactiveSince, inactiveSince - 30 * DAY_MS, NAME);
	}

	/** Marks the user, so that the welcome mail tells when fetching works again. */
	@Override
	public void onSent(SqlSession session, UserSettings user) {
		session.getMapper(Users.class).markNotified(user.getId());
	}
}
