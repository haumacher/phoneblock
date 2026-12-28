/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.regex.Pattern;

import org.apache.ibatis.session.SqlSession;

/**
 * Finds dongles that report the same error again and again: evaluates the signatures aggregated from
 * the log ({@code DIAG_SIGNATURE}).
 *
 * @param name See {@link ProblemCheck#name()}.
 * @param enabled See {@link ProblemCheck#enabled()}.
 * @param tag The tag of the matching signatures.
 * @param pattern Found in the text of the matching signatures.
 * @param minEvents The number of events of a dongle that make a problem.
 * @param minDays The number of days with events that make a problem.
 * @param quietDays The number of days without a new event after which the problem is over.
 */
public record DongleLogCheck(String name, boolean enabled, String tag, Pattern pattern, int minEvents, int minDays,
		int quietDays) implements ProblemCheck {

	/** See {@link #registrationRejected(boolean, int)}. */
	public static final String REJECTED = "dongle-rejected";

	/** See {@link #internetExposed(boolean, int)}. */
	public static final String EXPOSED = "dongle-exposed";

	private static final long DAY_MS = 86_400_000L;

	/** The SIP registration at the box is rejected, e.g. because of a wrong user name. */
	public static DongleLogCheck registrationRejected(boolean enabled, int quietDays) {
		return new DongleLogCheck(REJECTED, enabled, "sip", Pattern.compile("REGISTER rejected"), 5, 2, quietDays);
	}

	/**
	 * The web interface is reachable from the internet: the dongle (2.0.3+) has refused a request from
	 * there. Reported on the first event.
	 */
	public static DongleLogCheck internetExposed(boolean enabled, int quietDays) {
		return new DongleLogCheck(EXPOSED, enabled, "web_auth",
			Pattern.compile("request from the internet refused"), 1, 1, quietDays);
	}

	@Override
	public String source() {
		return DongleRecognizer.SOURCE;
	}

	@Override
	public List<Problem> find(SqlSession session, long now) {
		DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);

		// Several signatures may match for the same dongle: what counts is the latest event of all.
		Map<String, OriginRow> latestByOrigin = new LinkedHashMap<>();
		for (SignatureRow signature : mapper.listSignatures(source())) {
			if (tag.equals(signature.getTag()) && pattern.matcher(signature.getSignature()).find()) {
				for (OriginRow origin : mapper.originsOverThreshold(signature.getSigId(), minEvents, minDays)) {
					latestByOrigin.merge(origin.getOriginId(), origin,
						(a, b) -> b.getLastSeen() > a.getLastSeen() ? b : a);
				}
			}
		}
		return latestByOrigin.values().stream()
			.filter(origin -> origin.getLastSeen() >= now - quietDays * DAY_MS)
			.map(origin -> new Problem(origin.getOriginId(), origin.getUserId(), 0, null, false))
			.toList();
	}
}
