/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.List;

import org.apache.ibatis.session.SqlSession;

import de.haumacher.phoneblock.db.settings.UserSettings;

/**
 * Finds one kind of problem that users are told about by mail, see {@link NotificationService}.
 */
public interface ProblemCheck {

	/**
	 * The name of this check: identifies its cases in {@code DIAG_NOTIFICATION}, its section and
	 * its subject in the mail template.
	 */
	String name();

	/** Where the problem was observed, for the audit of the cases. */
	String source();

	/** Whether mails about this kind of problem are switched on: {@code diagnostics/mails/<name>}. */
	boolean enabled();

	/** All current problems, also those the user was already told about. Changes nothing. */
	List<Problem> find(SqlSession session, long now);

	/**
	 * The number of new problems in one run up to which they are believed. More of them at once are
	 * a fault of the server, not of the users.
	 */
	default int outageLimit() {
		return Integer.MAX_VALUE;
	}

	/** Called in the transaction that records that the given user got a mail about this problem. */
	default void onSent(SqlSession session, UserSettings user) {
		// Nothing else to record.
	}
}
