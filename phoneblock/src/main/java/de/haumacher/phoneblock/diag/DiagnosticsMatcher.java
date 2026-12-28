/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.regex.Pattern;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

/**
 * Evaluates the active ({@code SHADOW}/{@code LIVE}) rules against the current
 * aggregates and drives classification + notification:
 *
 * <ul>
 *   <li>a {@code LIVE} rule <b>classifies</b> its matching signatures (sets
 *       {@code CATEGORY}), removing them from the "unmatched" feed;</li>
 *   <li>for each origin over the rule's persistence threshold that is still
 *       <b>recently active</b>, a one-shot notification is created per
 *       {@code (rule, origin)} — {@code SHADOW} → a dry-run projection,
 *       {@code LIVE}+{@code USER} → a help mail (via {@link Notifier}),
 *       {@code LIVE}+{@code DEV} → a dev alert;</li>
 *   <li>a latched match whose origin has gone <b>quiet</b> (no events within the
 *       rearm window) is cleared, so a genuine recurrence re-notifies.</li>
 * </ul>
 *
 * <p>Rules are read fresh each run, so edits take effect without a redeploy. The
 * caller owns the session/transaction.</p>
 */
public class DiagnosticsMatcher {

	private static final Logger LOG = LoggerFactory.getLogger(DiagnosticsMatcher.class);

	private final long _quietMs;

	/**
	 * @param quietDays after this many days without a new event, a latched match
	 *        is cleared (rearmed).
	 */
	public DiagnosticsMatcher(int quietDays) {
		_quietMs = quietDays * 86_400_000L;
	}

	/** The latest event of an origin that a rule matches, with the source of its signature. */
	private record Match(String source, OriginRow origin) {}

	/** Outcome of one matcher pass. */
	public record MatchStats(int rules, int matched, int notified, int cleared, int classified) {}

	/** Projection of what a candidate rule <em>would</em> match, with no side effects. */
	public record DryRun(int matchingSignatures, int matchingOrigins, int matchingUsers,
			List<String> sampleSignatures) {}

	/**
	 * Evaluates a candidate rule against the current aggregates without writing
	 * anything — the introspection API's "how many would this fire for?".
	 */
	public static DryRun dryRun(DiagnosticsMapper mapper, String source, String matchTag,
			String matchRegex, int minDays, int minEvents) {
		Pattern pattern = Pattern.compile(matchRegex);
		Set<String> origins = new HashSet<>();
		Set<String> users = new HashSet<>();
		List<String> sampleSignatures = new ArrayList<>();
		int matchingSignatures = 0;

		for (SignatureRow sig : mapper.listSignatures(source, false)) {
			if (matchTag != null && !matchTag.equals(sig.getTag())) {
				continue;
			}
			if (!pattern.matcher(sig.getSignature()).find()) {
				continue;
			}
			matchingSignatures++;
			if (sampleSignatures.size() < 10) {
				sampleSignatures.add(sig.getSignature());
			}
			for (OriginRow origin : mapper.originsOverThreshold(sig.getSigId(), minEvents, minDays)) {
				origins.add(origin.getOriginId());
				if (origin.getUserId() != null) {
					users.add(origin.getUserId());
				}
			}
		}
		return new DryRun(matchingSignatures, origins.size(), users.size(), sampleSignatures);
	}

	public MatchStats run(DiagnosticsMapper mapper, Notifier notifier, long now) {
		List<DiagRule> rules = mapper.listActiveRules();
		int matched = 0;
		int notified = 0;
		int cleared = 0;
		int classified = 0;

		for (DiagRule rule : rules) {
			if (rule.pattern() == null) {
				LOG.warn("Diagnostics rule {} ('{}') has an invalid regex — skipped.", rule.getId(), rule.getName());
				continue;
			}
			if (DongleSilenceDetector.RULE_NAME.equals(rule.getName())) {
				continue; // Matches no signature: the detector opens and closes its cases itself.
			}
			boolean live = DiagRule.LIVE.equals(rule.getState());

			// A case belongs to the rule and the origin, not to a single signature: what counts is
			// the latest event of all signatures the rule matches.
			Map<String, Match> latestByOrigin = new LinkedHashMap<>();
			for (SignatureRow sig : mapper.listSignatures(rule.getSource(), false)) {
				if (rule.getMatchTag() != null && !rule.getMatchTag().equals(sig.getTag())) {
					continue;
				}
				if (!rule.matches(sig.getSignature())) {
					continue;
				}
				matched++;

				if (live && !rule.getCategory().isEmpty() && !rule.getCategory().equals(sig.getCategory())) {
					mapper.setSignatureCategory(sig.getSigId(), rule.getCategory());
					classified++;
				}

				for (OriginRow origin : mapper.originsOverThreshold(
						sig.getSigId(), rule.getMinEvents(), rule.getMinDistinctDays())) {
					latestByOrigin.merge(origin.getOriginId(), new Match(sig.getSource(), origin),
						(a, b) -> b.origin().getLastSeen() > a.origin().getLastSeen() ? b : a);
				}
			}
			latestByOrigin.values().removeIf(match -> match.origin().getLastSeen() < now - _quietMs);

			if (live) {
				// What the rule only recorded in SHADOW must not keep the mail from being sent.
				cleared += mapper.clearDryRunNotifications(rule.getId(), now);
			}

			// Close what is quiet, and what a changed rule no longer matches.
			Set<String> active = new HashSet<>(mapper.activeNotificationOrigins(rule.getId()));
			for (String originId : active) {
				if (!latestByOrigin.containsKey(originId)) {
					cleared += mapper.clearNotifications(rule.getId(), originId, now);
				}
			}

			if (DiagRule.ACTOR_NONE.equals(rule.getActor())) {
				continue;
			}
			for (Match match : latestByOrigin.values()) {
				if (!active.contains(match.origin().getOriginId())
						&& handleMatch(mapper, notifier, rule, match.source(), match.origin(), now)) {
					notified++;
				}
			}
		}

		MatchStats stats = new MatchStats(rules.size(), matched, notified, cleared, classified);
		if (notified > 0 || cleared > 0 || classified > 0) {
			LOG.info("Diagnostics matcher: {} rules, {} sig-matches, {} notified, {} cleared, {} classified.",
				stats.rules(), stats.matched(), stats.notified(), stats.cleared(), stats.classified());
		}
		return stats;
	}

	private boolean handleMatch(DiagnosticsMapper mapper, Notifier notifier, DiagRule rule,
			String source, OriginRow origin, long now) {
		if (!DiagRule.LIVE.equals(rule.getState())) {
			// SHADOW: record what LIVE would have done, send nothing.
			mapper.insertNotification(source, origin.getOriginId(), origin.getUserId(), rule.getId(),
				"PENDING", true, now, null);
			return true;
		}

		if (DiagRule.ACTOR_USER.equals(rule.getActor())) {
			boolean sent = notifier.notifyUser(rule, source, origin.getOriginId(), origin.getUserId());
			if (sent) {
				mapper.insertNotification(source, origin.getOriginId(), origin.getUserId(), rule.getId(),
					"SENT", false, now, now);
				return true;
			}
			// Suppressed (kill switch / cap / no address) — leave unlatched to retry.
			return false;
		}

		if (DiagRule.ACTOR_DEV.equals(rule.getActor())) {
			notifier.notifyDev(rule, source, origin.getOriginId(), origin.getUserId());
			mapper.insertNotification(source, origin.getOriginId(), origin.getUserId(), rule.getId(),
				"SENT", false, now, now);
			return true;
		}

		return false;
	}
}
