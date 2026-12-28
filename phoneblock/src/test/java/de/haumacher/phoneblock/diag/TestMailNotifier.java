/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.sql.Connection;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.List;

import javax.sql.DataSource;

import org.apache.ibatis.jdbc.ScriptRunner;
import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.mail.DummyMailService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the mails of {@link MailNotifier}: one per user and run, with working caps.
 */
public class TestMailNotifier {

	private static final long HOUR = 3_600_000L;
	private static final long DAY = 24 * HOUR;
	private static final long NOW = 1_800_000_000_000L;

	private record Sent(String user, String subject, String body) {}

	private final List<Sent> _mails = new ArrayList<>();

	private final DummyMailService _mail = new DummyMailService() {
		@Override
		public boolean sendDiagnosticsMail(UserSettings settings, String subject, String body) {
			_mails.add(new Sent(settings.getEmail(), subject, body));
			return true;
		}
	};

	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private DB _db;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
		for (String user : List.of("a", "b", "c")) {
			_db.createUser(user, user, "a".equals(user) ? "de" : "fr", "+49");
			execute("UPDATE USERS SET EMAIL = '" + user + "@example.com' WHERE LOGIN = '" + user + "'");
		}
		execute("UPDATE PROPERTIES SET VAL = 'true' WHERE NAME = 'diag.mail.enabled'");
	}

	@AfterEach
	public void tearDown() throws Exception {
		_db.shutdown();
		_scheduler.contextDestroyed(null);
	}

	private void execute(String sql) throws Exception {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute(sql);
		}
	}

	private interface Report {
		void to(MailNotifier notifier, DiagRule silent, DiagRule exposed, DiagRule rejected);
	}

	private int run(long now, int userCap, int globalCap, Report report) {
		try (SqlSession session = _db.openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			MailNotifier notifier = new MailNotifier(session, _mail, userCap, globalCap);
			report.to(notifier, mapper.getRuleByName(DongleSilenceDetector.RULE_NAME),
				mapper.getRuleByName("Dongle web UI internet-exposed"), mapper.getRuleByName("SIP registration rejected"));
			return notifier.sendMails(now);
		}
	}

	private static UserProblem problem(DiagRule rule, String device, String user) {
		return new UserProblem(rule, "DONGLE", device, user);
	}

	/** All problems of all devices of a user go into one mail with one greeting. */
	@Test
	public void testProblemsOfUserAreBatched() {
		assertEquals(2, run(NOW, 1, 100, (notifier, silent, exposed, rejected) -> {
			notifier.notifyUser(problem(exposed, "dev-1", "a"));
			notifier.notifyUser(problem(silent, "dev-2", "a"));
			notifier.notifyUser(problem(silent, "dev-9", "b"));
			notifier.notifyUser(problem(silent, "dev-3", "a"));
		}));

		Sent a = _mails.get(0);
		assertEquals("Hinweise zu deinem PhoneBlock-Dongle", a.subject());
		assertEquals(1, count(a.body(), "<p>Hallo,</p>"));
		assertEquals(1, count(a.body(), "Dein PhoneBlock-Team"));
		assertTrue(a.body().contains("(Gerät dev-1) aus dem Internet erreichbar"), a.body());
		assertTrue(a.body().contains("(Gerät dev-2, dev-3) hat sich seit mehreren Tagen"), a.body());
		assertFalse(a.body().contains("dev-9") || a.body().contains("{"), a.body());

		// A single kind of problem keeps its own subject; other languages fall back to English.
		Sent b = _mails.get(1);
		assertEquals("Is your PhoneBlock dongle still there?", b.subject());
		assertTrue(b.body().startsWith("<p>Hello,</p><p>your PhoneBlock dongle (device dev-9)"), b.body());

		try (SqlSession session = _db.openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			assertEquals(2, mapper.mailsSentSince(NOW - DAY).size(), "counts mails, not problems");
			assertEquals(3, mapper.sentNotificationOrigins(
				mapper.getRuleByName(DongleSilenceDetector.RULE_NAME).getId()).size());
		}
	}

	/** A problem found after the mail of the day waits for the next day, also if the first one is over. */
	@Test
	public void testOneMailPerUserAndDay() throws Exception {
		assertEquals(1, run(NOW, 1, 100, (notifier, silent, exposed, rejected) ->
			notifier.notifyUser(problem(silent, "dev-1", "a"))));
		execute("UPDATE DIAG_NOTIFICATION SET STATE = 'CLEARED'");

		Report later = (notifier, silent, exposed, rejected) -> {
			notifier.notifyUser(problem(exposed, "dev-2", "a"));
			notifier.notifyUser(problem(rejected, "dev-3", "a"));
		};
		assertEquals(0, run(NOW + HOUR, 1, 100, later));
		assertEquals(0, run(NOW + DAY - 1, 1, 100, later));
		assertEquals(1, run(NOW + DAY, 1, 100, later));
		assertEquals(2, _mails.size());
		assertTrue(_mails.get(1).body().contains("dev-2") && _mails.get(1).body().contains("dev-3"));
	}

	/** The global cap holds within a run and over several ones, and is not used up by alerts for developers. */
	@Test
	public void testGlobalCap() throws Exception {
		execute("INSERT INTO DIAG_NOTIFICATION (SOURCE, ORIGIN_ID, USER_ID, RULE_ID, STATE, DRY_RUN, SENT_AT) "
			+ "SELECT 'DONGLE', 'dev-1', 'a', ID, 'SENT', FALSE, " + (NOW - HOUR) + " FROM DIAG_RULE WHERE ACTOR = 'DEV'");
		Report all = (notifier, silent, exposed, rejected) -> {
			for (String user : List.of("a", "b", "c")) {
				notifier.notifyUser(problem(silent, "dev-" + user, user));
			}
		};
		assertEquals(2, run(NOW, 1, 2, all));
		assertEquals(0, run(NOW + HOUR, 1, 2, all));
		assertEquals(List.of("a@example.com", "b@example.com"), _mails.stream().map(Sent::user).toList());
	}

	@Test
	public void testNothingSentWhenSwitchedOffOrWithoutAddress() throws Exception {
		Report report = (notifier, silent, exposed, rejected) -> notifier.notifyUser(problem(silent, "dev-1", "a"));
		execute("UPDATE PROPERTIES SET VAL = 'false' WHERE NAME = 'diag.mail.enabled'");
		assertEquals(0, run(NOW, 1, 100, report));
		execute("UPDATE PROPERTIES SET VAL = 'true' WHERE NAME = 'diag.mail.enabled'");
		execute("UPDATE USERS SET EMAIL = NULL");
		assertEquals(0, run(NOW, 1, 100, report));
		assertEquals(0, _mails.size());

		execute("UPDATE USERS SET EMAIL = 'a@example.com' WHERE LOGIN = 'a'");
		assertEquals(1, run(NOW, 1, 100, report), "sent as soon as it is possible");
	}

	/** The real migration script turns the old texts, also changed ones, into the new ones. */
	@Test
	public void testMigration() throws Exception {
		List<String> expected = bodies();
		execute("DELETE FROM DIAG_TEMPLATE WHERE TEMPLATE_KEY = 'help-frame'");
		for (String[] word : new String[][] {{"Gerät", "Geraet"}, {"geräte", "geraete"}, {"prüfe", "pruefe"}, {"für", "fuer"},
				{"oberfläche", "oberflaeche"}, {"außer", "ausser"}}) {
			execute("UPDATE DIAG_TEMPLATE SET BODY = REPLACE(BODY, '" + word[0] + "', '" + word[1] + "') WHERE LANG = 'de'");
		}
		execute("UPDATE DIAG_TEMPLATE SET BODY = '<p>Hallo,</p>' || BODY || '<p>Viele Gruesse<br/>Dein PhoneBlock-Team</p>' WHERE LANG = 'de'");
		execute("UPDATE DIAG_TEMPLATE SET BODY = '<p>Hello,</p>' || BODY || '<p>Best regards,<br/>Your PhoneBlock team</p>' WHERE LANG = 'en'");
		assertFalse(expected.equals(bodies()));

		try (Connection c = _dataSource.getConnection();
				InputStreamReader in = new InputStreamReader(
					DB.class.getResourceAsStream("db-migration-58.sql"), StandardCharsets.UTF_8)) {
			ScriptRunner runner = new ScriptRunner(c);
			runner.setLogWriter(null);
			runner.setStopOnError(true);
			runner.runScript(in);
		}
		assertEquals(expected, bodies());
	}

	private List<String> bodies() {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(DiagnosticsMapper.class).listTemplates(null).stream()
				.map(t -> t.getTemplateKey() + "/" + t.getLang() + ": " + t.getSubject() + "\n" + t.getBody()).toList();
		}
	}

	private static int count(String text, String part) {
		return (text.length() - text.replace(part, "").length()) / part.length();
	}
}
