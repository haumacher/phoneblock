/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.security.SecureRandom;
import java.sql.Connection;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.time.LocalDateTime;
import java.time.ZoneId;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterAll;
import org.junit.jupiter.api.BeforeAll;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.config.DBConfig;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.diag.NotificationService.CheckResult;
import de.haumacher.phoneblock.diag.NotificationService.Reason;
import de.haumacher.phoneblock.diag.NotificationService.Result;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.mail.DummyMailService;
import de.haumacher.phoneblock.mail.MailService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the daily run of the {@link NotificationService} with all its checks.
 */
public class TestNotificationService {

	private static final long HOUR = 3_600_000L;
	private static final long DAY = 24 * HOUR;

	/** 2027-01-15, 18:00 in the time zone of the server, in which the mails show times. */
	private static final long NOW = LocalDateTime.of(2027, 1, 15, 18, 0).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli();

	private static final String FRITZBOX = "FRITZOS_CardDAV_Client/1.0";

	/** The names of all checks. */
	private static final String[] ALL = {
		"dongle-exposed", "address-book", "answerbot-disabled", "dongle-rejected", "dongle-silent" };

	private static final String DEVICE_1 = "aaaaaaaa-1111-1111-1111-111111111111";
	private static final String DEVICE_2 = "bbbbbbbb-2222-2222-2222-222222222222";
	private static final String DEVICE_3 = "cccccccc-3333-3333-3333-333333333333";

	private record Sent(String to, String subject, String html) {}

	/** The notification mails sent. */
	private static final List<Sent> MAILS = new CopyOnWriteArrayList<>();

	/** The receivers of the welcome mails sent. */
	private static final List<String> WELCOME = new CopyOnWriteArrayList<>();

	/** Addresses for which sending fails. */
	private static final List<String> BROKEN = new CopyOnWriteArrayList<>();

	private static final MailService MAIL = new DummyMailService() {
		@Override
		public boolean sendNotificationMail(UserSettings settings, String subject, String html) {
			if (BROKEN.contains(settings.getEmail())) {
				return false;
			}
			MAILS.add(new Sent(settings.getEmail(), subject, html.replaceAll(" data-tx=\"[^\"]*\"", "")));
			return true;
		}

		@Override
		public void sendWelcomeMail(UserSettings settings) {
			WELCOME.add(settings.getEmail());
		}
	};

	private static SchedulerService _scheduler;
	private static DataSource _dataSource;
	private static DB _db;

	@BeforeAll
	static void openDb() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(new SecureRandom(), DBConfig.create().setSendWelcomeMails(true), _dataSource,
			IndexUpdateService.NONE, _scheduler, MAIL);
	}

	@AfterAll
	static void closeDb() throws Exception {
		_db.shutdown();
		execute("SHUTDOWN");
		_scheduler.contextDestroyed(null);
	}

	@BeforeEach
	void clean() throws Exception {
		for (String table : List.of("USERS", "DIAG_NOTIFICATION", "DIAG_SIGNATURE", "DIAG_ORIGIN_SIGNATURE", "DIAG_SAMPLE")) {
			execute("DELETE FROM " + table);
		}
		MAILS.clear();
		WELCOME.clear();
		BROKEN.clear();
	}

	// ---- Opt-out ----

	/** Who has turned the mails off gets none, whatever the problem, but still the others. */
	@Test
	void testOptOut() throws Exception {
		allProblems("a");
		_db.setMailNotifications("a", false);

		Result result = run(NOW);
		assertEquals(0, result.mails());
		assertEquals(Map.of("a", Reason.OPTED_OUT), result.withheld());
		assertEquals(List.of(), MAILS);
		assertEquals(0, count("DIAG_NOTIFICATION"));
		assertFalse(notified("a"));

		// The welcome mail does not depend on it.
		user("new");
		_db.setMailNotifications("new", false);
		_db.updateLastAccess("new", NOW, FRITZBOX, _db.getSettings("new"));
		drainMails();
		assertEquals(List.of("new@example.com"), WELCOME);

		// Turned on again: what still exists is reported.
		_db.setMailNotifications("a", true);
		assertEquals(1, run(NOW + DAY).mails());
		assertEquals("a@example.com", MAILS.get(0).to());
		assertTrue(MAILS.get(0).html().contains("(ID aaaaaaaa)"));
	}

	/** On by default, and not touched by saving the other settings with an outdated copy. */
	@Test
	void testSwitch() {
		_db.createUser("a", "a", "de", "+49");
		UserSettings session = _db.getSettings("a");
		assertTrue(session.isMailNotifications());

		_db.setMailNotifications("a", false);
		session.setMinVotes(10);
		_db.updateSettings(session);

		assertFalse(_db.getSettings("a").isMailNotifications());
		assertEquals(10, _db.getSettings("a").getMinVotes());
		try (SqlSession tx = _db.openSession()) {
			assertFalse(tx.getMapper(Users.class).getSettingsById(session.getId()).isMailNotifications());
		}
	}

	// ---- Cases ----

	/** One mail for a problem, however long it lasts; another one only if it was gone in between. */
	@Test
	void testAddressBookCase() throws Exception {
		addressBookUser("a", NOW - 10 * DAY);
		assertEquals(1, mailsInDays(NOW, 90));
		assertTrue(notified("a"));

		// Works again: the welcome mail tells, and the case is closed.
		long back = NOW + 90 * DAY;
		_db.updateLastAccess("a", back, FRITZBOX, _db.getSettings("a"));
		drainMails();
		assertEquals(List.of("a@example.com"), WELCOME);
		assertEquals(0, mailsInDays(back + HOUR, 3));
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'CLEARED' AND CLEARED_AT > 0"));

		assertEquals(1, mailsInDays(back + 3 * DAY, 90));
	}

	/** Working again and failing again between two runs is a new case, too. */
	@Test
	void testReturnBetweenRuns() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 12 * DAY);
		assertEquals(1, run(NOW).mails());
		execute("UPDATE TOKENS SET LASTACCESS = " + (NOW + DAY));
		assertEquals(1, run(NOW + 20 * DAY).mails());
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'SENT'"));
		assertEquals(1, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'CLEARED'"));
	}

	@Test
	void testDongleSilenceCase() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 100 * DAY);
		dongle("a", DEVICE_2, "Keller", NOW - DAY);
		assertEquals(1, run(NOW).mails());
		assertEquals(DEVICE_1, text("SELECT ORIGIN_ID FROM DIAG_NOTIFICATION"));
		execute("UPDATE TOKENS SET LASTACCESS = " + (NOW + 500 * DAY) + " WHERE USERAGENT LIKE '%" + DEVICE_2 + "%'");
		assertEquals(0, mailsInDays(NOW + DAY, 200));

		long back = NOW + 201 * DAY;
		execute("UPDATE TOKENS SET LASTACCESS = " + back + " WHERE USERAGENT LIKE '%" + DEVICE_1 + "%'");
		assertEquals(0, mailsInDays(back, 10));
		assertEquals("CLEARED", text("SELECT STATE FROM DIAG_NOTIFICATION"));
		assertEquals(1, mailsInDays(back + 11 * DAY, 100));
	}

	/** A rejected registration counts after 5 events on 2 days, until it is quiet for 3 days. */
	@Test
	void testRegistrationRejectedCase() throws Exception {
		user("a");
		ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_1, 9, NOW - HOUR);
		assertEquals(0, run(NOW).mails(), "on a single day");
		ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_1, 1, NOW + DAY - HOUR);
		ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_2, 2, NOW - HOUR);
		ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_2, 2, NOW + DAY - HOUR);
		assertEquals(1, run(NOW + DAY).mails());
		assertTrue(MAILS.get(0).html().contains(DEVICE_1));
		assertFalse(MAILS.get(0).html().contains(DEVICE_2), "only 4 events");
		assertEquals("Dein PhoneBlock-Dongle kann sich nicht anmelden", MAILS.get(0).subject());

		assertEquals(0, mailsInDays(NOW + 2 * DAY, 5));
		assertEquals("CLEARED", text("SELECT STATE FROM DIAG_NOTIFICATION"));
		ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_1, 1, NOW + 8 * DAY - HOUR);
		assertEquals(1, run(NOW + 8 * DAY).mails());
	}

	/**
	 * A check matches two messages of a dongle, one long over and one recent: the case stays open,
	 * whichever of them is evaluated first (#937).
	 */
	@Test
	void testOldSignatureDoesNotCloseCase() throws Exception {
		user("a");
		// Signatures are evaluated by number of events: device 1 has the old one first, device 2 the recent one.
		for (long day : new long[] {NOW - 2 * DAY, NOW - DAY}) {
			ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_1, 9, day);
			ingest("a", "sip", "sip: REGISTER rejected by the proxy", DEVICE_2, 5, day);
		}
		assertEquals(1, run(NOW).mails());
		assertEquals(2, count("DIAG_NOTIFICATION"));

		long later = NOW + 5 * DAY;
		for (long day : new long[] {later - 2 * DAY, later - DAY}) {
			ingest("a", "sip", "sip: REGISTER rejected by the proxy", DEVICE_1, 3, day);
			ingest("a", "sip", "sip: REGISTER rejected: 400", DEVICE_2, 3, day);
		}
		assertEquals(0, run(later).mails());
		assertEquals(2, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'SENT'"));
	}

	/**
	 * The report of a dongle about a refused request from the internet (#476), as uploaded, counts on
	 * its first occurrence. Parser errors of scanners do not.
	 */
	@Test
	void testInternetExposedOnFirstEvent() throws Exception {
		user("a");
		ingest("a", "httpd_parse", "httpd_parse: parse_block: incomplete (1/9) with parser error = 16", DEVICE_1, 1, NOW);
		ingest("a", "httpd_uri", "httpd_uri: Method '3' not allowed for URI '/HNAP1/'", DEVICE_1, 1, NOW);
		assertEquals(0, run(NOW).mails());

		DiagEvent event = new DongleRecognizer().recognize(TinylogLine.parse(
			"[2026-12-12 10:00:00] WARN: [de.haumacher.phoneblock.dongle.logreport.LogReportServlet]: "
			+ "Dongle error [user=a, agent=PhoneBlock-Dongle/2.0.3 (00000000-0000-4000-8000-000000000476)]: "
			+ "E +86412s web_auth: request from the internet refused: check the port forwarding in your router"));
		assertNotNull(event);
		ingest(event.userId(), event.tag(), event.message(), event.originId(), 1, NOW);
		assertEquals(1, run(NOW).mails());
		assertEquals("Sicherheitshinweis: Dein PhoneBlock-Dongle ist aus dem Internet erreichbar", MAILS.get(0).subject());
		assertEquals("00000000-0000-4000-8000-000000000476", text("SELECT ORIGIN_ID FROM DIAG_NOTIFICATION"));
	}

	// ---- Address book ----

	/** Only users who may be waiting for the address book are told. */
	@Test
	void testAddressBookSelection() throws Exception {
		addressBookUser("silent", NOW - 10 * DAY);
		addressBookUser("active", NOW - 2 * DAY);
		addressBookUser("long-gone", NOW - 50 * DAY);
		addressBookUser("other-client", NOW - 10 * DAY);
		execute("UPDATE USERS SET USERAGENT = 'DAVx5' WHERE LOGIN = 'other-client'");
		addressBookUser("api-user", NOW - 10 * DAY);
		_db.createAPIToken("api-user", NOW - 10 * DAY, "curl", "key");
		addressBookUser("answerbot-user", NOW - 10 * DAY);
		answerbot("answerbot-user", "bot", true, NOW - HOUR);
		addressBookUser("never-fetched", 0);
		execute("UPDATE USERS SET USERAGENT = NULL, REGISTERED = " + (NOW - 10 * DAY) + " WHERE LOGIN = 'never-fetched'");
		// Was told by an earlier version, which recorded no case.
		addressBookUser("told", NOW - 10 * DAY);
		execute("UPDATE USERS SET NOTIFIED = TRUE WHERE LOGIN = 'told'");

		Result result = run(NOW);
		assertEquals(List.of("never-fetched@example.com", "silent@example.com"), receivers());
		assertEquals(Map.of("told", Reason.ALREADY_NOTIFIED), result.withheld());
		assertTrue(html("never-fetched").contains("noch nie abgerufen"));
		assertTrue(html("silent").contains("Der letzte Abruf der Blocklist war am: <code>05.01.2027, 18:00:00"), html("silent"));
	}

	/** So many at once are a fault of the server. The guard counts also those who would get no mail. */
	@Test
	void testAddressBookOutage() throws Exception {
		for (int n = 0; n < 51; n++) {
			addressBookUser("u" + n, NOW - 10 * DAY);
		}
		_db.setMailNotifications("u0", false);
		failedAnswerbot("b", "bot", NOW - 4 * DAY);
		ingest("u1", "web_auth", "web_auth: request from the internet refused", DEVICE_1, 1, NOW);

		Result result = run(NOW);
		assertEquals(List.of("b@example.com", "u1@example.com"), receivers());
		assertFalse(html("u1").contains("Abruf der Blocklist"));
		assertEquals(51, check(result, "address-book").newUsers());
		assertEquals(Reason.OUTAGE, result.withheld().get("u2"));
		assertEquals(0, scalar("SELECT COUNT(*) FROM USERS WHERE NOTIFIED"));

		// One less is no outage.
		execute("DELETE FROM USERS WHERE LOGIN = 'u50'");
		assertEquals(49, run(NOW + HOUR).mails());
	}

	// ---- Answerbot ----

	@Test
	void testAnswerbot() throws Exception {
		failedAnswerbot("failed", "bot1", NOW - 4 * DAY);

		user("off");
		answerbot("off", "bot2", true, NOW - 4 * DAY);
		switchBot("bot2", false);

		user("never");
		answerbot("never", "bot3", true, 0);
		switchBot("bot3", false);

		failedAnswerbot("fixed", "bot4", NOW - 4 * DAY);
		switchBot("bot4", true);

		failedAnswerbot("gave-up", "bot5", NOW - 4 * DAY);
		switchBot("bot5", false);

		assertEquals(1, run(NOW).mails());
		assertEquals(List.of("failed@example.com"), receivers());
		assertEquals("PhoneBlock: Dein Anrufbeantworter", MAILS.get(0).subject());
		String html = MAILS.get(0).html();
		assertTrue(html.contains("<code>bot1</code>") && html.contains("<code>11.01.2027, 18:00:00</code>")
			&& html.contains("<code>408 Request Timeout</code>"), html);

		assertEquals(0, mailsInDays(NOW + DAY, 30));

		// Enabled again and worked for a while before it failed again.
		switchBot("bot1", true);
		execute("UPDATE ANSWERBOT_SIP SET LAST_SUCCESS = " + (NOW + 40 * DAY) + " WHERE USERNAME = 'bot1'");
		failBot("bot1");
		assertEquals(1, mailsInDays(NOW + 44 * DAY, 30));
	}

	// ---- One mail ----

	/** All problems of all kinds and dongles of a user go into one mail with one greeting and one footer. */
	@Test
	void testOneMailPerUser() throws Exception {
		allProblems("a");
		dongle("a", DEVICE_3, "Dach & <b>Keller</b>", NOW - 20 * DAY);
		dongle("b", "dddddddd-4444-4444-4444-444444444444", "Flur", NOW - 20 * DAY);

		assertEquals(2, run(NOW).mails());
		assertEquals("Meldet sich Dein PhoneBlock-Dongle noch?", mail("b").subject());
		assertEquals("PhoneBlock: Hinweise zu Deiner Installation", mail("a").subject());
		String html = html("a");
		for (String once : List.of("Hallo <span>A</span>", "Viele Grüße", "Hinweise zu Deiner Installation bekommen",
				"Dongle aus dem Internet erreichbar", "Dongle kann sich nicht anmelden", "Dongle meldet sich nicht mehr",
				"<h3>Anrufbeantworter ausgeschaltet", "<ul>")) {
			assertEquals(1, html.split(java.util.regex.Pattern.quote(once), -1).length - 1, once + " in " + html);
		}
		assertFalse(html.contains("dddddddd"));
		assertTrue(html.contains("<b>&quot;Dach &amp; &lt;b&gt;Keller&lt;/b&gt;&quot;:</b>"), html);
		assertFalse(html.contains("<b>Keller"), html);
		// Internet, registration, silence of two dongles, answerbot.
		assertEquals(5, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE USER_ID = 'a'"));
	}

	/** A later mail is only about what is new since the one before, also after a time without mails. */
	@Test
	void testOnlyNewProblemsInNextMail() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		assertEquals(1, run(NOW).mails());
		MAILS.clear();

		// The second problem comes while the mails are turned off, a dry run in between changes nothing.
		_db.setMailNotifications("a", false);
		failedAnswerbot("a", "bot-a", NOW - 4 * DAY);
		assertEquals(Map.of("a", Reason.OPTED_OUT), run(NOW + DAY).withheld());
		_db.setMailNotifications("a", true);
		assertEquals("PhoneBlock: Dein Anrufbeantworter",
			service(100, ALL).dryRun(NOW + 2 * DAY, "a").preview().subject());

		assertEquals(1, mailsInDays(NOW + 2 * DAY, 5));
		assertEquals("PhoneBlock: Dein Anrufbeantworter", mail("a").subject());
		assertFalse(html("a").contains("Flur"), html("a"));
		MAILS.clear();

		// The dongle was back and is lost again, the answerbot is still disabled.
		execute("UPDATE TOKENS SET LASTACCESS = " + (NOW + 7 * DAY));
		assertEquals(1, mailsInDays(NOW + 7 * DAY, 30));
		assertEquals("Meldet sich Dein PhoneBlock-Dongle noch?", mail("a").subject());
	}

	/** A dongle given to someone else: the new user is told, not the one before. */
	@Test
	void testDonglePassedOn() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		assertEquals(1, run(NOW).mails());
		MAILS.clear();

		user("b");
		_db.createAuthToken(token("b", DEVICE_1, "Keller", NOW + DAY, NOW + 2 * DAY));
		assertEquals(1, mailsInDays(NOW + 3 * DAY, 30));
		assertEquals(List.of("b@example.com"), receivers());
		assertTrue(html("b").contains("Keller"));
		assertFalse(html("b").contains("Flur"));
	}

	/** A dongle is called by its name; the user is told how to find out which one has none. */
	@Test
	void testDongleNames() throws Exception {
		dongle("a", DEVICE_1, "PhoneBlock-Dongle", NOW - 12 * DAY);
		run(NOW);
		String single = MAILS.get(0).html();
		assertTrue(plain(single).contains("(ID aaaaaaaa): Dein PhoneBlock-Dongle hat sich seit mehreren Tagen nicht mehr bei PhoneBlock gemeldet. Letzter Kontakt: 3. Januar 2027"), single);
		assertFalse(single.contains("<li>"), "nothing to choose from");

		dongle("a", DEVICE_2, "Zuhause", NOW);
		execute("DELETE FROM DIAG_NOTIFICATION");
		run(NOW);
		String several = MAILS.get(1).html();
		assertEquals(List.of("\"Zuhause\": 15. Januar 2027", "PhoneBlock-Dongle (ID aaaaaaaa): 3. Januar 2027"),
			org.jsoup.Jsoup.parse(several).select("li").eachText());
		assertTrue(several.contains("/settings#myAPIKeys\">Einstellungen</a>"), several);

		// The name of an older token of the same dongle counts, too. Two dongles with the same name
		// are told apart by their ID.
		_db.createAuthToken(token("a", DEVICE_1, "Zuhause", NOW - 50 * DAY, NOW - 41 * DAY));
		execute("DELETE FROM DIAG_NOTIFICATION");
		run(NOW);
		String named = MAILS.get(2).html();
		assertTrue(plain(named).contains("\"Zuhause\" (ID aaaaaaaa): Dein PhoneBlock-Dongle hat sich"), named);
		assertFalse(named.contains("<li>"), named);
	}

	// ---- Who gets no mail ----

	/** The limit counts the mails of each kind in one run; the rest follows on the next days, nobody twice. */
	@Test
	void testLimit() throws Exception {
		for (String user : List.of("a", "b", "c", "d", "e")) {
			addressBookUser(user, NOW - 10 * DAY);
		}
		failedAnswerbot("f", "bot", NOW - 4 * DAY);
		dongle("g", DEVICE_1, "Flur", NOW - 20 * DAY);

		NotificationService service = service(2, ALL);
		Result first = service.run(NOW);
		// Many address books do not delay the mails about something else.
		assertEquals(Set.of("a@example.com", "b@example.com", "f@example.com", "g@example.com"), Set.copyOf(receivers()));
		assertEquals(4, first.mails());
		assertEquals(3, first.waiting());
		assertEquals(4, count("DIAG_NOTIFICATION"));
		assertEquals(2, service.run(NOW + DAY).mails());
		assertEquals(1, service.run(NOW + 2 * DAY).mails());
		assertEquals(0, service.run(NOW + 3 * DAY).mails());
		assertEquals(7, receivers().stream().distinct().count());
		assertEquals(7, MAILS.size());
	}

	/** Whoever gets a mail anyway is told everything new, also what is over its own limit. */
	@Test
	void testLimitWithSeveralProblems() throws Exception {
		String refused = "web_auth: request from the internet refused";
		user("a");
		addressBookUser("b", NOW - 10 * DAY);
		user("c");
		ingest("a", "web_auth", refused, "device-a", 1, NOW);
		ingest("b", "web_auth", refused, "device-b", 1, NOW);
		ingest("c", "web_auth", refused, "device-c", 1, NOW);

		NotificationService service = service(1, ALL);
		Result first = service.run(NOW);
		assertEquals(List.of("a@example.com", "b@example.com"), receivers());
		assertEquals(1, first.waiting());
		assertEquals(3, count("DIAG_NOTIFICATION"));
		assertTrue(html("b").contains("Internet erreichbar"), html("b"));
		assertEquals(1, service.run(NOW + DAY).mails());
		assertEquals(3, MAILS.size());
	}

	/** With the mails about dongles off, the user is told about the address book only. */
	@Test
	void testSwitches() throws Exception {
		addressBookUser("a", NOW - 10 * DAY);
		ingest("a", "web_auth", "web_auth: request from the internet refused", DEVICE_1, 1, NOW);
		dongle("b", DEVICE_2, "Flur", NOW - 20 * DAY);
		failedAnswerbot("c", "bot", NOW - 4 * DAY);

		Result result = service(100, AddressBookCheck.NAME, AnswerbotCheck.NAME).run(NOW);
		assertEquals(List.of("a@example.com", "c@example.com"), receivers());
		assertFalse(html("a").contains("Internet erreichbar"), html("a"));
		assertEquals(Map.of("b", Reason.SWITCHED_OFF), result.withheld());
		assertEquals(0, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE CHECK_NAME LIKE 'dongle%'"));

		// Switched on: what was held back follows.
		assertEquals(2, run(NOW + DAY).mails());

		clean();
		addressBookUser("a", NOW - 10 * DAY);
		dongle("b", DEVICE_2, "Flur", NOW - 20 * DAY);
		assertEquals(Map.of("a", Reason.SWITCHED_OFF), service(100, DongleSilenceCheck.NAME).run(NOW).withheld());
		assertEquals(List.of("b@example.com"), receivers());
	}

	/** Each kind of mail has its own setting. Without any, only the mails about answerbots are on. */
	@Test
	void testSettingPerCheck() {
		assertEquals(List.of("answerbot-disabled"), switchedOn());
		for (String check : ALL) {
			String property = "diagnostics.mails." + check;
			try {
				System.setProperty(property, "true");
				assertEquals(new HashSet<>(List.of(check, "answerbot-disabled")), Set.copyOf(switchedOn()));
				System.setProperty(property, "false");
				assertEquals(check.equals("answerbot-disabled") ? List.of() : List.of("answerbot-disabled"), switchedOn());
			} finally {
				System.clearProperty(property);
			}
		}
	}

	private static List<String> switchedOn() {
		return NotificationService.checks(NotificationService::mailsEnabled, 3, 10).stream()
			.filter(ProblemCheck::enabled).map(ProblemCheck::name).toList();
	}

	/** Mails about one problem of a dongle are sent, those about another one wait. */
	@Test
	void testDongleMailsOneByOne() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		user("b");
		ingest("b", "web_auth", "web_auth: request from the internet refused", DEVICE_2, 1, NOW);

		Result result = service(100, DongleLogCheck.EXPOSED).run(NOW);
		assertEquals(List.of("b@example.com"), receivers());
		assertEquals(Map.of("a", Reason.SWITCHED_OFF), result.withheld());
		assertEquals(1, check(result, "dongle-silent").newUsers());
	}

	/** No address, sending fails, no mail service: no case, so that the mail follows. */
	@Test
	void testMailNotPossible() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		dongle("b", DEVICE_2, "Flur", NOW - 20 * DAY);
		dongle("c", DEVICE_3, "Flur", NOW - 20 * DAY);
		execute("UPDATE USERS SET EMAIL = NULL WHERE LOGIN = 'a'");
		BROKEN.add("b@example.com");

		Result result = run(NOW);
		assertEquals(Map.of("a", Reason.NO_ADDRESS, "b", Reason.FAILED), result.withheld());
		assertEquals(List.of("c@example.com"), receivers());
		assertEquals("c", text("SELECT USER_ID FROM DIAG_NOTIFICATION"));

		address("a");
		BROKEN.clear();
		assertEquals(0, new NotificationService(() -> _db, () -> null, NotificationService.checks(name -> true, 3, 10), 100)
			.run(NOW).mails());
		assertEquals(2, run(NOW + DAY).mails());
	}

	/** A failing check stops neither the other checks nor touches its own cases. */
	@Test
	void testFailingCheck() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		assertEquals(1, run(NOW).mails());
		failedAnswerbot("b", "bot", NOW - 4 * DAY);

		ProblemCheck broken = new ProblemCheck() {
			@Override public String name() { return "dongle-silent"; }
			@Override public String source() { return "X"; }
			@Override public boolean enabled() { return true; }
			@Override public List<Problem> find(SqlSession session, long now) { throw new IllegalStateException("Test."); }
		};
		Result result = new NotificationService(() -> _db, () -> MAIL, List.of(broken, new AnswerbotCheck(true)), 100).run(NOW + DAY);
		assertTrue(check(result, "dongle-silent").failed());
		assertEquals(1, result.mails());
		assertEquals(2, scalar("SELECT COUNT(*) FROM DIAG_NOTIFICATION WHERE STATE = 'SENT'"));
	}

	/** Two runs at the same time send each mail once. */
	@Test
	void testConcurrentRuns() throws Exception {
		for (int n = 0; n < 20; n++) {
			addressBookUser("u" + n, NOW - 10 * DAY);
		}
		NotificationService service = service(100, ALL);
		ExecutorService threads = Executors.newFixedThreadPool(4);
		for (int n = 0; n < 4; n++) {
			threads.submit(() -> service.run(NOW));
		}
		threads.shutdown();
		assertTrue(threads.awaitTermination(30, TimeUnit.SECONDS));
		assertEquals(20, MAILS.size());
	}

	// ---- Dry run ----

	/** The dry run tells what the real run then does, and changes nothing. */
	@Test
	void testDryRun() throws Exception {
		allProblems("a");
		addressBookUser("b", NOW - 10 * DAY);
		failedAnswerbot("c", "bot-c", NOW - 4 * DAY);
		addressBookUser("off", NOW - 10 * DAY);
		_db.setMailNotifications("off", false);
		addressBookUser("no-address", NOW - 10 * DAY);
		execute("UPDATE USERS SET EMAIL = '' WHERE LOGIN = 'no-address'");
		// Told yesterday: one problem still exists, one is over.
		dongle("told", "eeeeeeee-5555-5555-5555-555555555555", "Flur", NOW - 20 * DAY);
		dongle("back", DEVICE_3, "Keller", NOW - 20 * DAY);
		try (SqlSession session = _db.openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			mapper.openCase("DONGLE-LIVENESS", "eeeeeeee-5555-5555-5555-555555555555", "told", "dongle-silent", NOW - DAY);
			mapper.openCase("DONGLE-LIVENESS", DEVICE_3, "back", "dongle-silent", NOW - DAY);
			session.commit();
		}
		execute("UPDATE TOKENS SET LASTACCESS = " + NOW + " WHERE LABEL = 'Keller'");

		NotificationService service = service(2, ALL);
		String before = dump();
		Result dry = service.dryRun(NOW, "b");
		assertEquals(before, dump());
		assertEquals(List.of(), MAILS);

		assertEquals("PhoneBlock: Deine Installation", dry.preview().subject());
		assertEquals(Reason.OPTED_OUT, dry.withheld().get("off"));
		assertEquals(Reason.NO_ADDRESS, dry.withheld().get("no-address"));
		assertEquals(Reason.ALREADY_NOTIFIED, dry.withheld().get("told"));

		Result real = service.run(NOW);
		assertEquals(dry.checks(), real.checks());
		assertEquals(dry.mails(), real.mails());
		assertEquals(dry.waiting(), real.waiting());
		assertEquals(dry.withheld(), real.withheld());
		assertEquals(dry.mails(), MAILS.size());
		assertFalse(before.equals(dump()));
	}

	/** Also with the switches off, the mail of a user can be looked at. */
	@Test
	void testPreviewWhileSwitchedOff() throws Exception {
		dongle("a", DEVICE_1, "Flur", NOW - 20 * DAY);
		NotificationService service = service(100);
		Result result = service.dryRun(NOW, "a");
		assertEquals(0, result.mails());
		assertEquals(Map.of("a", Reason.SWITCHED_OFF), result.withheld());
		CheckResult silent = check(result, "dongle-silent");
		assertEquals(new CheckResult("dongle-silent", false, 1, 1, 1, false), silent);
		assertTrue(result.preview().html().contains("&quot;Flur&quot;"));

		assertNull(service.dryRun(NOW, "nobody").preview());
		assertNull(service.dryRun(NOW, null).preview());
	}

	/** One mail per kind of problem, to the admin only, and nothing recorded. */
	@Test
	void testSamples() throws Exception {
		allProblems("a");
		user("admin");
		String before = dump();
		assertEquals(5, service(0).sendSamples(_db.getSettings("admin"), NOW));
		assertEquals(before, dump());
		assertEquals(List.of("admin@example.com"), receivers().stream().distinct().toList());
		assertEquals(5, MAILS.stream().map(Sent::subject).distinct().count());
		assertFalse(MAILS.stream().anyMatch(mail -> mail.html().contains("aaaaaaaa")));
	}

	// ---- Helpers ----

	/** The service with only the given mails switched on. */
	private static NotificationService service(int limit, String... enabled) {
		return new NotificationService(() -> _db, () -> MAIL,
			NotificationService.checks(List.of(enabled)::contains, 3, 10), limit);
	}

	private static Result run(long now) {
		return service(100, ALL).run(now);
	}

	/** The number of mails sent by one run a day. */
	private static int mailsInDays(long start, int days) {
		int result = 0;
		for (int day = 0; day < days; day++) {
			result += run(start + day * DAY).mails();
		}
		return result;
	}

	/** Everything but the address book: a user with an answerbot is not told about that. */
	private void allProblems(String user) throws Exception {
		addressBookUser(user, NOW - 10 * DAY);
		failedAnswerbot(user, "bot-" + user, NOW - 4 * DAY);
		dongle(user, DEVICE_1, "PhoneBlock-Dongle", NOW - 20 * DAY);
		ingest(user, "web_auth", "web_auth: request from the internet refused", DEVICE_2, 1, NOW - HOUR);
		ingest(user, "sip", "sip: REGISTER rejected: 400", DEVICE_2, 5, NOW - DAY);
		ingest(user, "sip", "sip: REGISTER rejected: 400", DEVICE_2, 5, NOW - HOUR);
		dongle(user, DEVICE_2, "Flur", NOW - HOUR);
	}

	/** A user who fetched the address book the last time at the given time. */
	private static void addressBookUser(String user, long lastAccess) throws Exception {
		user(user);
		execute("UPDATE USERS SET LASTACCESS = " + lastAccess + ", USERAGENT = '" + FRITZBOX + "' WHERE LOGIN = '" + user + "'");
	}

	/** A user who registered long ago and never fetched the address book. */
	private static void user(String user) throws Exception {
		_db.createUser(user, user, "de", "+49");
		address(user);
		execute("UPDATE USERS SET REGISTERED = " + (NOW - 100 * DAY) + " WHERE LOGIN = '" + user + "'");
	}

	private static void address(String user) throws Exception {
		execute("UPDATE USERS SET EMAIL = '" + user + "@example.com' WHERE LOGIN = '" + user + "'");
	}

	private static void dongle(String user, String deviceId, String label, long lastAccess) throws Exception {
		if (scalar("SELECT COUNT(*) FROM USERS WHERE LOGIN = '" + user + "'") == 0) {
			user(user);
		}
		_db.createAuthToken(token(user, deviceId, label, NOW - 40 * DAY, lastAccess));
	}

	private static AuthToken token(String user, String deviceId, String label, long created, long lastAccess) {
		return AuthToken.create().setUserName(user).setLabel(label).setCreated(created).setImplicit(false)
			.setUserAgent("PhoneBlock-Dongle/2.0.3 (esp32s3) (" + deviceId + ")").setLastAccess(lastAccess);
	}

	private static void answerbot(String user, String bot, boolean enabled, long lastSuccess) throws Exception {
		execute("INSERT INTO ANSWERBOT_SIP (USERNAME, PASSWD, USERID, ENABLED, LAST_SUCCESS, REGISTER_MSG) SELECT '" + bot
			+ "', 'secret', ID, " + enabled + ", " + lastSuccess + ", '408 Request Timeout' FROM USERS WHERE LOGIN = '" + user + "'");
	}

	private static void failedAnswerbot(String user, String bot, long lastSuccess) throws Exception {
		if (scalar("SELECT COUNT(*) FROM USERS WHERE LOGIN = '" + user + "'") == 0) {
			user(user);
		}
		answerbot(user, bot, true, lastSuccess);
		failBot(bot);
	}

	private static void failBot(String bot) {
		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			assertEquals(1, users.disableFailedAnswerBot(users.getAnswerBotId(bot), NOW));
			session.commit();
		}
	}

	/** What the user does with the answerbot. */
	private static void switchBot(String bot, boolean enabled) {
		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			users.switchAnswerBotState(users.getAnswerBotId(bot), enabled, NOW);
			session.commit();
		}
	}

	private static void ingest(String user, String tag, String message, String origin, int count, long ts) {
		DiagnosticsAggregator aggregator = new DiagnosticsAggregator(20);
		try (SqlSession session = _db.openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			for (int i = 0; i < count; i++) {
				aggregator.apply(mapper, new DiagEvent("DONGLE", origin, user, "E", 1L, tag, message, ts + i));
			}
			session.commit();
		}
	}

	private static boolean notified(String user) throws Exception {
		return scalar("SELECT COUNT(*) FROM USERS WHERE NOTIFIED AND LOGIN = '" + user + "'") == 1;
	}

	private static List<String> receivers() {
		return MAILS.stream().map(Sent::to).sorted().toList();
	}

	private static Sent mail(String user) {
		return MAILS.stream().filter(mail -> mail.to().equals(user + "@example.com")).findFirst().orElseThrow();
	}

	private static String html(String user) {
		return mail(user).html();
	}

	/** The text of the given HTML with normalized space. */
	private static String plain(String html) {
		return org.jsoup.Jsoup.parse(html).text();
	}

	private static CheckResult check(Result result, String name) {
		return result.checks().stream().filter(check -> check.name().equals(name)).findFirst().orElseThrow();
	}

	/** Waits for the mails sent in the background. */
	private static void drainMails() throws Exception {
		for (int n = 0; n < 100 && WELCOME.isEmpty(); n++) {
			Thread.sleep(20);
		}
	}

	/** The content of the whole database. */
	private static String dump() throws SQLException {
		List<String> lines = new ArrayList<>();
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement();
				ResultSet rs = s.executeQuery("SCRIPT NOPASSWORDS NOSETTINGS")) {
			while (rs.next()) {
				lines.add(rs.getString(1));
			}
		}
		return String.join("\n", lines);
	}

	private static void execute(String sql) throws SQLException {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute(sql);
		}
	}

	private static long count(String table) throws SQLException {
		return scalar("SELECT COUNT(*) FROM " + table);
	}

	private static long scalar(String sql) throws SQLException {
		return Long.parseLong(text(sql));
	}

	private static String text(String sql) throws SQLException {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement(); ResultSet rs = s.executeQuery(sql)) {
			return rs.next() ? rs.getString(1) : null;
		}
	}
}
