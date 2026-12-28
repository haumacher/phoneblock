/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.sql.Connection;
import java.sql.ResultSet;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.List;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the rule matcher: classification, thresholds, SHADOW vs LIVE routing, the
 * one-shot latch and rearm.
 */
public class TestDiagnosticsMatcher {

	private static final long DAY_MS = 86_400_000L;
	private static final long T0 = 1_700_000_000_000L;

	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private DB _db;
	private DiagRule _seededExposed;

	/** Records notifier calls; whether the mails are sent is configurable. */
	private static class CapturingNotifier implements Notifier {
		final List<String> userCalls = new ArrayList<>();
		final List<String> devCalls = new ArrayList<>();
		boolean userResult = false;

		final List<UserProblem> pending = new ArrayList<>();

		@Override public void notifyUser(UserProblem problem) {
			userCalls.add(problem.originId());
			pending.add(problem);
		}

		void sendMails(DiagnosticsMapper mapper, long now) {
			if (userResult) {
				pending.forEach(problem -> problem.recordSent(mapper, now));
			}
			pending.clear();
		}
		@Override public void notifyDev(DiagRule rule, String source, String originId, String userId) {
			devCalls.add(originId);
		}
	}

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
		// Start from a clean rule set (drop the seeded SHADOW rules), keeping a
		// copy of the seeded internet-exposure rule for the test of its pattern.
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			try (ResultSet rs = s.executeQuery("SELECT MATCH_TAG, MATCH_REGEX, STATE, MIN_EVENTS, "
					+ "MIN_DISTINCT_DAYS FROM DIAG_RULE WHERE NAME = 'Dongle web UI internet-exposed'")) {
				assertTrue(rs.next(), "internet-exposure rule should be seeded");
				_seededExposed = new DiagRule();
				_seededExposed.setName("exposed");
				_seededExposed.setSource("DONGLE");
				_seededExposed.setMatchTag(rs.getString(1));
				_seededExposed.setMatchRegex(rs.getString(2));
				_seededExposed.setState(rs.getString(3));
				_seededExposed.setMinEvents(rs.getInt(4));
				_seededExposed.setMinDistinctDays(rs.getInt(5));
				_seededExposed.setCategory("security-exposed");
				_seededExposed.setActor(DiagRule.ACTOR_USER);
			}
			s.execute("DELETE FROM DIAG_RULE");
		}
	}

	@AfterEach
	public void tearDown() throws Exception {
		_db.shutdown();
		_db = null;
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute("SHUTDOWN");
		}
		_scheduler.contextDestroyed(null);
		_scheduler = null;
	}

	private DiagRule rule(String tag, String regex, String actor, String state, int minEvents) {
		DiagRule r = new DiagRule();
		r.setName(tag + "-rule");
		r.setSource("DONGLE");
		r.setMatchTag(tag);
		r.setMatchRegex(regex);
		r.setCategory("cat-" + tag);
		r.setActor(actor);
		r.setState(state);
		r.setMinEvents(minEvents);
		r.setMinDistinctDays(1);
		return r;
	}

	private void insertRule(DiagRule r) {
		try (SqlSession s = _db.openSession()) {
			s.getMapper(DiagnosticsMapper.class).insertRule(r);
			s.commit();
		}
	}

	private void ingest(String tag, String message, String origin, int count, long ts) {
		DiagnosticsAggregator agg = new DiagnosticsAggregator(20);
		try (SqlSession s = _db.openSession()) {
			DiagnosticsMapper m = s.getMapper(DiagnosticsMapper.class);
			for (int i = 0; i < count; i++) {
				agg.apply(m, new DiagEvent("DONGLE", origin, "user-1", "E", 1L, tag, message, ts + i));
			}
			s.commit();
		}
	}

	private DiagnosticsMatcher.MatchStats runMatcher(CapturingNotifier notifier, long now) {
		DiagnosticsMatcher matcher = new DiagnosticsMatcher(3);
		try (SqlSession s = _db.openSession()) {
			DiagnosticsMapper mapper = s.getMapper(DiagnosticsMapper.class);
			DiagnosticsMatcher.MatchStats stats = matcher.run(mapper, notifier, now);
			notifier.sendMails(mapper, now);
			s.commit();
			return stats;
		}
	}

	private long scalar(String sql) throws Exception {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement();
				ResultSet rs = s.executeQuery(sql)) {
			rs.next();
			return rs.getLong(1);
		}
	}

	private String text(String sql) throws Exception {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement();
				ResultSet rs = s.executeQuery(sql)) {
			return rs.next() ? rs.getString(1) : null;
		}
	}

	@Test
	public void testShadowProjectsWithoutClassifying() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.SHADOW, 2));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 3, T0);

		CapturingNotifier notifier = new CapturingNotifier();
		runMatcher(notifier, T0 + 1000);

		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION"));
		assertEquals("PENDING", text("SELECT STATE FROM DIAG_NOTIFICATION"));
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE DRY_RUN = TRUE"));
		assertEquals(0, notifier.userCalls.size()); // SHADOW never calls the notifier
		assertNull(text("SELECT CATEGORY FROM DIAG_SIGNATURE")); // SHADOW does not classify
	}

	@Test
	public void testLiveDevClassifiesAndAlerts() throws Exception {
		insertRule(rule("api", "rate: HTTP", DiagRule.ACTOR_DEV, DiagRule.LIVE, 2));
		ingest("api", "api: rate: HTTP 500 for x", "dev-a", 3, T0);

		CapturingNotifier notifier = new CapturingNotifier();
		runMatcher(notifier, T0 + 1000);

		assertEquals("cat-api", text("SELECT CATEGORY FROM DIAG_SIGNATURE")); // LIVE classifies
		assertEquals(1, notifier.devCalls.size());
		assertEquals("SENT", text("SELECT STATE FROM DIAG_NOTIFICATION"));
	}

	@Test
	public void testLiveUserSuppressedLeavesNoLatch() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.LIVE, 2));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 3, T0);

		CapturingNotifier notifier = new CapturingNotifier();
		notifier.userResult = false; // simulates kill switch / cap / no address
		runMatcher(notifier, T0 + 1000);

		assertEquals(1, notifier.userCalls.size());
		assertEquals(0, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION")); // unlatched -> retry later
		assertEquals("cat-sip", text("SELECT CATEGORY FROM DIAG_SIGNATURE")); // still classified
	}

	@Test
	public void testThresholdNotMet() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.SHADOW, 5));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 2, T0); // only 2 < 5
		runMatcher(new CapturingNotifier(), T0 + 1000);
		assertEquals(0, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION"));
	}

	@Test
	public void testLatchNoDuplicate() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.SHADOW, 2));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 3, T0);
		runMatcher(new CapturingNotifier(), T0 + 1000);
		runMatcher(new CapturingNotifier(), T0 + 2000);
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION"));
	}

	@Test
	public void testSecurityRuleFiresOnFirstEvent() throws Exception {
		// The seeded internet-exposed rule matches the dongle's own report of a
		// refused internet client (#476), as uploaded, on its first occurrence;
		// it stays in SHADOW.
		assertEquals(DiagRule.SHADOW, _seededExposed.getState());
		assertEquals(1, _seededExposed.getMinEvents());
		insertRule(_seededExposed);

		// The old trigger, parser errors of scanners, no longer counts.
		ingest("httpd_parse", "httpd_parse: parse_block: incomplete (1/9) with parser error = 16", "dev-y", 1, T0);
		ingest("httpd_uri", "httpd_uri: Method '3' not allowed for URI '/HNAP1/'", "dev-y", 1, T0);

		DiagEvent e = new DongleRecognizer().recognize(TinylogLine.parse(
			"[2026-12-12 10:00:00] WARN: [de.haumacher.phoneblock.dongle.logreport.LogReportServlet]: "
			+ "Dongle error [user=user-1, agent=PhoneBlock-Dongle/2.0.3 (00000000-0000-4000-8000-000000000476)]: "
			+ "E +86412s web_auth: request from the internet refused: check the port forwarding in your router"));
		assertNotNull(e);
		ingest(e.tag(), e.message(), e.originId(), 1, T0);
		assertEquals("web_auth: request from the internet refused: check the port forwarding in your router",
			text("SELECT SIGNATURE FROM DIAG_SIGNATURE WHERE TAG = 'web_auth'"));

		runMatcher(new CapturingNotifier(), T0 + 1000);

		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION"));
		assertEquals("00000000-0000-4000-8000-000000000476", text("SELECT ORIGIN_ID FROM DIAG_NOTIFICATION"));
		assertEquals("PENDING", text("SELECT STATE FROM DIAG_NOTIFICATION"));
	}

	@Test
	public void testEnglishTemplatesSeeded() throws Exception {
		try (SqlSession s = _db.openSession()) {
			DiagnosticsMapper m = s.getMapper(DiagnosticsMapper.class);
			DiagTemplate en = m.getTemplate("help-internet-exposed", "en");
			assertNotNull(en, "English template should be seeded");
			assertTrue(en.getSubject().startsWith("Security notice"));
			assertNotNull(m.getTemplate("help-device-silent", "en"));
			assertNotNull(m.getTemplate("help-register-rejected", "en"));
		}
	}

	@Test
	public void testDryRunProjectsWithoutWriting() throws Exception {
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 3, T0);
		ingest("sip", "sip: REGISTER rejected: 401", "dev-b", 3, T0);
		try (SqlSession s = _db.openSession()) {
			DiagnosticsMatcher.DryRun dr = DiagnosticsMatcher.dryRun(
				s.getMapper(DiagnosticsMapper.class), "DONGLE", "sip", "REGISTER rejected", 1, 2);
			assertEquals(1, dr.matchingSignatures()); // 400/401 -> <N> -> one signature
			assertEquals(2, dr.matchingOrigins());
			assertEquals(1, dr.matchingUsers());       // both use user-1
		}
		assertEquals(0, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION")); // no side effects
	}

	@Test
	public void testRearmWhenQuiet() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.SHADOW, 2));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 3, T0);
		runMatcher(new CapturingNotifier(), T0 + 1000);                 // recent -> PENDING
		runMatcher(new CapturingNotifier(), T0 + 5 * DAY_MS);           // quiet -> cleared
		assertEquals("CLEARED", text("SELECT STATE FROM DIAG_NOTIFICATION"));
	}

	/**
	 * A rule matches two messages of a dongle, one long over and one recent: the case stays open,
	 * whichever of them is evaluated first (#937).
	 */
	@Test
	public void testOldSignatureDoesNotCloseCase() throws Exception {
		insertRule(rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.LIVE, 2));
		// Signatures are evaluated by number of events: dev-a has the old one first, dev-b the recent one.
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 9, T0);
		ingest("sip", "sip: REGISTER rejected by the proxy", "dev-b", 5, T0);
		CapturingNotifier notifier = new CapturingNotifier();
		notifier.userResult = true;
		runMatcher(notifier, T0 + 1000);
		assertEquals(2, notifier.userCalls.size());

		long later = T0 + 5 * DAY_MS;
		ingest("sip", "sip: REGISTER rejected by the proxy", "dev-a", 2, later);
		ingest("sip", "sip: REGISTER rejected: 400", "dev-b", 2, later);
		for (int hour = 0; hour < 5; hour++) {
			runMatcher(notifier, later + 1000 + hour * 3_600_000L);
		}
		assertEquals(2, notifier.userCalls.size(), "no further mail while the problem lasts");
		assertEquals(2, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'SENT'"));
		assertEquals(2, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION"));

		// Both messages are over: closed, and a recurrence is a new case.
		runMatcher(notifier, later + 5 * DAY_MS);
		assertEquals(2, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'CLEARED'"));
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 1, later + 6 * DAY_MS);
		runMatcher(notifier, later + 6 * DAY_MS + 1000);
		assertEquals(List.of("dev-a"), notifier.userCalls.subList(2, notifier.userCalls.size()));
	}

	/**
	 * After a change of the rule, the cases of dongles it no longer matches are closed; a dongle it
	 * still matches keeps its case and gets no second mail (#937).
	 */
	@Test
	public void testChangedRuleClosesCasesItNoLongerMatches() throws Exception {
		DiagRule rule = rule("sip", "rejected|timeout", DiagRule.ACTOR_USER, DiagRule.LIVE, 1);
		insertRule(rule);
		ingest("sip", "sip: REGISTER rejected: 400", "dev-old", 1, T0);
		ingest("sip", "sip: REGISTER timeout", "dev-both", 1, T0);
		CapturingNotifier notifier = new CapturingNotifier();
		notifier.userResult = true;
		runMatcher(notifier, T0 + 1000);
		assertEquals(2, notifier.userCalls.size());

		try (SqlSession s = _db.openSession()) {
			DiagnosticsMapper m = s.getMapper(DiagnosticsMapper.class);
			DiagRule stored = m.getRuleByName(rule.getName());
			stored.setMatchRegex("timeout");
			m.updateRule(stored);
			s.commit();
		}
		runMatcher(notifier, T0 + 2000);
		assertEquals("CLEARED", text("SELECT STATE FROM DIAG_NOTIFICATION WHERE ORIGIN_ID = 'dev-old'"));
		assertEquals("SENT", text("SELECT STATE FROM DIAG_NOTIFICATION WHERE ORIGIN_ID = 'dev-both'"));
		assertEquals(2, notifier.userCalls.size());

		ingest("sip", "sip: REGISTER timeout", "dev-old", 1, T0 + 3000);
		runMatcher(notifier, T0 + 4000);
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE ORIGIN_ID = 'dev-old' AND STATE = 'SENT'"));
		assertEquals(3, notifier.userCalls.size());
	}

	/**
	 * A case only recorded in SHADOW does not keep the user from getting the mail, once, after the
	 * rule was set to LIVE. Back in SHADOW, the mail sent still counts (#937).
	 */
	@Test
	public void testRecordedCaseDoesNotBlockMail() throws Exception {
		DiagRule rule = rule("sip", "REGISTER rejected", DiagRule.ACTOR_USER, DiagRule.SHADOW, 1);
		insertRule(rule);
		ingest("sip", "sip: REGISTER rejected: 400", "dev-a", 1, T0);
		CapturingNotifier notifier = new CapturingNotifier();
		notifier.userResult = true;
		runMatcher(notifier, T0 + 1000);
		assertEquals(0, notifier.userCalls.size());

		String[] states = {DiagRule.LIVE, DiagRule.LIVE, DiagRule.SHADOW, DiagRule.LIVE};
		for (int n = 0; n < states.length; n++) {
			execute("UPDATE DIAG_RULE SET STATE = '" + states[n] + "'");
			runMatcher(notifier, T0 + 2000 + n);
			assertEquals(1, notifier.userCalls.size(), "after run " + n);
		}
		assertEquals("SENT", text("SELECT STATE FROM DIAG_NOTIFICATION WHERE NOT DRY_RUN"));
		assertEquals("CLEARED", text("SELECT STATE FROM DIAG_NOTIFICATION WHERE DRY_RUN"));
	}

	/**
	 * The cases of the silence rule belong to {@link DongleSilenceDetector}: no message matches that
	 * rule, which must not close them.
	 */
	@Test
	public void testSilenceCasesAreLeftAlone() throws Exception {
		DiagRule rule = rule("x", "(?!)", DiagRule.ACTOR_USER, DiagRule.LIVE, 1);
		rule.setName(DongleSilenceDetector.RULE_NAME);
		rule.setSource("DONGLE-LIVENESS");
		rule.setMatchTag(null);
		insertRule(rule);
		try (SqlSession s = _db.openSession()) {
			DiagnosticsMapper m = s.getMapper(DiagnosticsMapper.class);
			long id = m.getRuleByName(rule.getName()).getId();
			m.insertNotification("DONGLE-LIVENESS", "dev-a", "user-1", id, "SENT", false, T0, T0);
			m.insertNotification("DONGLE-LIVENESS", "dev-b", "user-1", id, "PENDING", true, T0, null);
			s.commit();
		}
		runMatcher(new CapturingNotifier(), T0 + 30 * DAY_MS);
		assertEquals(0, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'CLEARED'"));
	}

	private void execute(String sql) throws Exception {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute(sql);
		}
	}
}
