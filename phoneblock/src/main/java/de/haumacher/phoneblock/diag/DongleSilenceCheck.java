/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.List;

import org.apache.ibatis.session.SqlSession;

/**
 * Finds dongles that have gone <em>silent</em>: their token was not used (daily self-test) for
 * several days, so the device is out of service or needs a look of its user. An absence leaves no
 * line in the log, so this check looks at {@code TOKENS}.
 *
 * @param enabled See {@link ProblemCheck#enabled()}.
 * @param silenceDays The number of days without contact after which a dongle counts as silent.
 */
public record DongleSilenceCheck(boolean enabled, int silenceDays) implements ProblemCheck {

	/** See {@link ProblemCheck#name()}. */
	public static final String NAME = "dongle-silent";

	private static final long DAY_MS = 86_400_000L;

	@Override
	public String name() {
		return NAME;
	}

	@Override
	public String source() {
		return "DONGLE-LIVENESS";
	}

	@Override
	public List<Problem> find(SqlSession session, long now) {
		return session.getMapper(DiagnosticsMapper.class).findSilentDongles(now - silenceDays * DAY_MS);
	}
}
