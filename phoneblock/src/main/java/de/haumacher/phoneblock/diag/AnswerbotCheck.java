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
 */
public record AnswerbotCheck() implements ProblemCheck {

	@Override
	public String name() {
		return "answerbot-disabled";
	}

	@Override
	public String source() {
		return "ANSWERBOT";
	}

	@Override
	public boolean enabled() {
		return true;
	}

	@Override
	public List<Problem> find(SqlSession session, long now) {
		return session.getMapper(Users.class).getFailedAnswerBots();
	}
}
