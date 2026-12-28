/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.List;

import org.apache.ibatis.session.SqlSession;

import de.haumacher.phoneblock.db.Users;

/**
 * Finds answerbots the server has switched off, because they could no longer be registered at the
 * box of their user.
 *
 * @param enabled See {@link ProblemCheck#enabled()}.
 */
public record AnswerbotCheck(boolean enabled) implements ProblemCheck {

	/** See {@link ProblemCheck#name()}. */
	public static final String NAME = "answerbot-disabled";

	@Override
	public String name() {
		return NAME;
	}

	@Override
	public String source() {
		return "ANSWERBOT";
	}

	@Override
	public List<Problem> find(SqlSession session, long now) {
		return session.getMapper(Users.class).getFailedAnswerBots();
	}
}
