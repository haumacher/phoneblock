/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.exchange;

import static org.junit.jupiter.api.Assertions.*;

import java.io.IOException;
import java.io.StringReader;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.sql.Connection;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.Statement;
import java.time.LocalDate;
import java.time.ZoneOffset;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.msgbuf.json.JsonWriter;
import de.haumacher.msgbuf.server.io.WriterAdapter;
import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.api.model.UserComment;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.ExternalReports;
import de.haumacher.phoneblock.db.FeedReports;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test case for the partner report exchange: {@link PartnerExport} and {@link NizeImportService}.
 */
class TestPartnerExchange {

	private static final long DAY = PartnerExport.DAY_MILLIS;

	/** Start of "today" (UTC) in all tests. */
	private static final long TODAY = LocalDate.of(2026, 11, 20).atStartOfDay().toInstant(ZoneOffset.UTC).toEpochMilli();

	/** The current time in all tests. */
	private static final long NOW = TODAY + 12 * 60 * 60 * 1000L;

	/** Start of the previous day, the default window. */
	private static final long YESTERDAY = TODAY - DAY;

	private static final byte[] SECRET = "test-secret".getBytes(StandardCharsets.UTF_8);

	private DB _db;
	private SchedulerService _scheduler;
	private DataSource _dataSource;

	@BeforeEach
	void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);

		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
	}

	@AfterEach
	void tearDown() throws Exception {
		_db.shutdown();
		_db = null;

		try (Connection connection = _dataSource.getConnection()) {
			try (Statement statement = connection.createStatement()) {
				statement.execute("SHUTDOWN");
			}
		}

		_scheduler.contextDestroyed(null);
		_scheduler = null;
	}

	// ---- export ----

	@Test
	void testExportUserReport() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, "Fake bank hotline", "de", YESTERDAY + 1000);
		corroborate("+493012345671", 1);

		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size());

		PartnerReport report = feed.get(0);
		assertEquals("+493012345671", report.phone());
		assertEquals(1, report.score());
		assertEquals(8, report.typeId());
		assertEquals("Fake bank hotline", report.text());
		assertEquals(YESTERDAY + 1000, report.created());
		assertEquals(32, report.id().length());
		assertEquals(32, report.senderId().length());
		assertNotEquals(report.id(), report.senderId());

		// Stable on a second call.
		List<PartnerReport> again = export(null, null);
		assertEquals(report, again.get(0));

		// Other secret, other ids.
		List<PartnerReport> otherSecret;
		try (SqlSession session = _db.openSession()) {
			otherSecret = PartnerExport.export(session.getMapper(FeedReports.class),
				"other".getBytes(StandardCharsets.UTF_8), PartnerExport.window(null, null, NOW), false).reports();
		}
		assertNotEquals(report.senderId(), otherSecret.get(0).senderId());
		assertNotEquals(report.id(), otherSecret.get(0).id());
	}

	@Test
	void testExportExcludesLegitimateAndImports() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.C_PING, null, "de", YESTERDAY + 1000);

		// Whitelist entry of the same user.
		_db.addRating("alice", number("+493012345672"), "+49", Rating.A_LEGITIMATE, "My dentist", "de", YESTERDAY + 2000);

		// Meta-search comment: SERVICE set, no user.
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			UserComment comment = UserComment.create()
				.setId("meta-1")
				.setPhone(NumberAnalyzer.getPhoneId(number("+493012345673")))
				.setRating(Rating.E_ADVERTISING)
				.setComment("Werbung")
				.setLang("de")
				.setService("tellows")
				.setCreated(YESTERDAY + 3000);
			_db.addRating(reports, number("+493012345673"), "+49", comment, true);

			// FTC-style bare vote on another number.
			_db.processVotesAndPublish(reports, number("+493012345674"), "+49", 1, YESTERDAY + 4000);
			session.commit();
		}

		// All numbers corroborated, so that only the source decides.
		corroborate("+493012345671", 1);
		corroborate("+493012345672", 3);
		corroborate("+493012345673", 1);
		corroborate("+493012345674", 1);

		List<PartnerReport> feed = export(null, null);
		assertEquals(List.of("+493012345671"), phones(feed));
		assertEquals(10, feed.get(0).typeId());
		assertNull(feed.get(0).text(), "No comment text, no text field.");
	}

	@Test
	void testExportWithoutCommentRow() {
		_db.createUser("alice", "Alice", "de", "+49");
		addBlocklistEntry("alice", "+493012345675", YESTERDAY + 1000);
		corroborate("+493012345675", 2);

		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size());
		assertEquals(1, feed.get(0).typeId());
		assertNull(feed.get(0).text());

		String json = toJson(feed);
		assertFalse(json.contains("\"text\""), json);
		assertFalse(json.contains("\"name\""), json);
		assertTrue(json.startsWith("{\"comments\":[{"), json);
	}

	@Test
	void testExportSkipsWildcards() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addWildcard("alice", "+4930123", true, YESTERDAY + 1000);

		assertEquals(List.of(), export(null, null));
	}

	@Test
	void testExportDuplicateComments() {
		_db.createUser("alice", "Alice", "de", "+49");
		addBlocklistEntry("alice", "+493012345676", YESTERDAY + 1000);
		corroborate("+493012345676", 2);

		String phoneId = NumberAnalyzer.getPhoneId(number("+493012345676"));
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("alice");
			SpamReports reports = session.getMapper(SpamReports.class);
			reports.addComment("dup-1", phoneId, Rating.D_POLL, "Umfrage", "de", null, YESTERDAY + 1000, userId);
			reports.addComment("dup-2", phoneId, Rating.F_GAMBLE, "Gewinnspiel", "de", null, YESTERDAY + 2000, userId);
			session.commit();
		}

		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size(), "One entry per block-list entry.");
		assertEquals(3, feed.get(0).typeId(), "The newest comment row wins.");
		assertEquals("Gewinnspiel", feed.get(0).text());
	}

	@Test
	void testExportWindow() {
		_db.createUser("alice", "Alice", "de", "+49");
		addBlocklistEntry("alice", "+493012345671", TODAY - 11 * DAY);
		addBlocklistEntry("alice", "+493012345672", TODAY - 5 * DAY);
		addBlocklistEntry("alice", "+493012345673", YESTERDAY - 1);
		addBlocklistEntry("alice", "+493012345674", YESTERDAY);
		addBlocklistEntry("alice", "+493012345675", TODAY - 1);
		addBlocklistEntry("alice", "+493012345676", TODAY);
		addBlocklistEntry("alice", "+493012345677", TODAY + 1000);
		for (int n = 1; n <= 7; n++) {
			corroborate("+49301234567" + n, 2);
		}

		// Default: previous full UTC day.
		assertEquals(List.of("+493012345674", "+493012345675"), phones(export(null, null)));

		// Clamped to [today - 10 days, today).
		assertEquals(List.of("+493012345672", "+493012345673", "+493012345674", "+493012345675"),
			phones(export(0L, NOW + 100 * DAY)));

		// Explicit window.
		assertEquals(List.of("+493012345672"), phones(export(TODAY - 6 * DAY, TODAY - 4 * DAY)));

		// Empty window.
		assertEquals(List.of(), phones(export(TODAY - 4 * DAY, TODAY - 6 * DAY)));

		PartnerExport.Window window = PartnerExport.window(0L, NOW + 100 * DAY, NOW);
		assertEquals(TODAY - 10 * DAY, window.from());
		assertEquals(TODAY, window.to());
	}

	@Test
	void testExportSenders() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");
		_db.createUser("carol", "Carol", "de", "+49");
		addBlocklistEntry("alice", "+493012345671", YESTERDAY + 1000);
		addBlocklistEntry("bob", "+493012345671", YESTERDAY + 2000);
		addBlocklistEntry("alice", "+493012345672", YESTERDAY + 3000);
		corroborate("+493012345671", 2);
		corroborate("+493012345672", 2);

		List<PartnerReport> feed = export(null, null);
		assertEquals(3, feed.size());
		assertEquals("+493012345671", feed.get(0).phone());
		assertEquals("+493012345671", feed.get(1).phone());
		assertNotEquals(feed.get(0).senderId(), feed.get(1).senderId(), "Different users, different senders.");
		assertEquals(feed.get(0).senderId(), feed.get(2).senderId(), "Same user, same sender.");
		assertEquals(3, feed.stream().map(PartnerReport::id).distinct().count());
	}

	/**
	 * Allow-list entry flipped to the block list is a report at the time of the flip.
	 */
	@Test
	void testExportFlip() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.A_LEGITIMATE, null, "de", YESTERDAY - DAY);
		_db.addRating("alice", number("+493012345671"), "+49", Rating.D_POLL, null, "de", YESTERDAY + 1000);
		corroborate("+493012345671", 2);

		List<PartnerReport> feed = export(null, null);
		assertEquals(List.of("+493012345671"), phones(feed));
		assertEquals(YESTERDAY + 1000, feed.get(0).created());
		assertEquals(6, feed.get(0).typeId());
	}

	// ---- corroboration filter ----

	@Test
	void testUncorroboratedNotExported() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345691"), "+49", Rating.G_FRAUD, "Test", "de", YESTERDAY + 1000);
		assertEquals(1, votes("+493012345691"));

		assertEquals(List.of(), export(null, null));
	}

	@Test
	void testCorroboratedBySecondUser() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");
		_db.addRating("alice", number("+493012345691"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		assertEquals(List.of(), export(null, null));

		// Evaluated when the feed is requested: alice's report shows up once bob corroborates it.
		_db.addRating("bob", number("+493012345691"), "+49", Rating.C_PING, null, "de", YESTERDAY + 2000);
		assertEquals(2, votes("+493012345691"));

		List<PartnerReport> feed = export(null, null);
		assertEquals(List.of("+493012345691", "+493012345691"), phones(feed));
		assertEquals(YESTERDAY + 1000, feed.get(0).created());
		assertEquals(YESTERDAY + 2000, feed.get(1).created());
		assertNotEquals(feed.get(0).senderId(), feed.get(1).senderId());
	}

	@Test
	void testCorroboratedByImport() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345681"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 500);
		assertEquals(List.of(), export(null, null));

		// The fixture holds one counted Nize report for +493012345681.
		service().runImport(_db, fixtureClient(FIXTURE, new ArrayList<>()), NOW);
		assertEquals(2, votes("+493012345681"));

		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size(), "Only the PhoneBlock user's report, never the imported one.");
		assertEquals("+493012345681", feed.get(0).phone());
		assertEquals(YESTERDAY + 500, feed.get(0).created());
		assertEquals(8, feed.get(0).typeId());
	}

	@Test
	void testRemovedBlockNotExported() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");
		_db.addRating("alice", number("+493012345691"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		_db.addRating("bob", number("+493012345691"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 2000);
		assertEquals(2, export(null, null).size());

		// Alice removes her (test) block again.
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("alice");
			assertTrue(session.getMapper(BlockList.class).removePersonalization(userId,
				NumberAnalyzer.getPhoneId(number("+493012345691")), YESTERDAY + 3000));
			session.commit();
		}

		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size());
		assertEquals(YESTERDAY + 2000, feed.get(0).created(), "Only bob's report remains.");
	}

	@Test
	void testCallsDoNotAddVotes() {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");
		_db.addRating("alice", number("+493012345691"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		interceptCall("bob", "+493012345691", YESTERDAY + 2000);
		interceptCall("bob", "+493012345691", YESTERDAY + 3000);
		interceptCall("alice", "+493012345691", YESTERDAY + 4000);

		assertEquals(1, votes("+493012345691"), "Intercepted calls do not add votes.");
	}

	// ---- import ----

	private static final String FIXTURE = """
		{
		  "comments": [
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa01", "phone": "+493012345681", "senderId": "s1",
		     "created": %1$d, "text": "Robocall, bank offer", "score": 1, "name": "Bank XYZ", "typeId": 9},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa02", "phone": "+493012345682", "senderId": "s2",
		     "created": %2$d, "score": 2},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa03", "phone": "+493012345683", "senderId": "s3",
		     "created": %2$d, "text": "Mein Arzt", "score": 1, "typeId": 2},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa04", "phone": "+493012345684", "senderId": "s4",
		     "created": %2$d, "text": "Alles gut", "score": 4},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa05", "phone": "+493012345685", "senderId": "s5",
		     "created": %2$d, "typeId": 1},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa06", "phone": "+493012345686", "senderId": "s6",
		     "created": %2$d, "text": "  ", "typeId": 7},
		    {"id": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa07", "phone": "not-a-number", "senderId": "s7",
		     "created": %2$d, "score": 1}
		  ]
		}
		""".formatted(YESTERDAY + 1000, YESTERDAY + 2000);

	@Test
	void testClassify() {
		assertNull(NizeImportService.classify(1, 2));
		assertNull(NizeImportService.classify(null, 2));
		assertNull(NizeImportService.classify(3, 8));
		assertNull(NizeImportService.classify(5, null));
		assertEquals(Rating.B_MISSED, NizeImportService.classify(1, null));
		assertEquals(Rating.B_MISSED, NizeImportService.classify(2, 1));
		assertEquals(Rating.E_ADVERTISING, NizeImportService.classify(1, 9));
		assertEquals(Rating.E_ADVERTISING, NizeImportService.classify(2, 5));
		assertEquals(Rating.G_FRAUD, NizeImportService.classify(1, 4));
		assertEquals(Rating.G_FRAUD, NizeImportService.classify(null, 7));
		assertEquals(Rating.G_FRAUD, NizeImportService.classify(null, 8));
		assertEquals(Rating.F_GAMBLE, NizeImportService.classify(null, 3));
		assertEquals(Rating.D_POLL, NizeImportService.classify(null, 6));
		assertEquals(Rating.C_PING, NizeImportService.classify(null, 10));
		assertEquals(Rating.B_MISSED, NizeImportService.classify(null, 11));
		assertNull(NizeImportService.classify(null, 1));
		assertNull(NizeImportService.classify(null, null));
		assertNull(NizeImportService.classify(null, 12));
		assertNull(NizeImportService.classify(0, 9));
	}

	@Test
	void testImport() throws Exception {
		List<long[]> requests = new ArrayList<>();
		NizeImportService service = service();
		int counted = service.runImport(_db, fixtureClient(FIXTURE, requests), NOW);

		assertEquals(3, counted);
		assertEquals(1, requests.size());
		assertArrayEquals(new long[] {YESTERDAY, TODAY}, requests.get(0));

		assertImported();

		// The position advanced, a second run on the same day fetches nothing.
		assertEquals(0, service.runImport(_db, fixtureClient(FIXTURE, requests), NOW));
		assertEquals(1, requests.size());

		// Importing the same reports again (e.g. an overlapping window) changes nothing.
		try (SqlSession session = _db.openSession()) {
			int again = service.importReports(_db, session, PartnerReport.parseFeed(new StringReader(FIXTURE)).reports(),
				new ArrayList<>());
			session.commit();
			assertEquals(0, again);
		}
		assertImported();

		// Imported reports never appear in the own feed, even on corroborated numbers.
		corroborate("+493012345681", 2);
		assertEquals(List.of(), export(null, null));
		assertEquals(List.of(), export(0L, NOW));
	}

	@Test
	void testRoundTrip() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, "Fake bank hotline", "de", YESTERDAY + 500);
		corroborate("+493012345671", 1);

		service().runImport(_db, fixtureClient(FIXTURE, new ArrayList<>()), NOW);

		assertEquals(List.of("+493012345671"), phones(export(null, null)));
	}

	private void assertImported() throws Exception {
		assertEquals(1, votes("+493012345681"));
		assertEquals(1, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(List.of("nize|Robocall, bank offer|E_ADVERTISING|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa01"),
			comments("+493012345681"));

		assertEquals(1, votes("+493012345682"));
		assertEquals(List.of(), comments("+493012345682"));

		assertEquals(0, votes("+493012345683"));
		assertEquals(List.of(), comments("+493012345683"));
		assertEquals(0, votes("+493012345684"));
		assertEquals(List.of(), comments("+493012345684"));
		assertEquals(0, votes("+493012345685"));

		assertEquals(1, votes("+493012345686"));
		assertEquals(1, ratingCount("+493012345686", "FRAUD"));
		assertEquals(List.of(), comments("+493012345686"), "Blank text, no comment row.");

		try (SqlSession session = _db.openSession()) {
			ExternalReports ledger = session.getMapper(ExternalReports.class);
			assertEquals(3, ledger.countReports(NizeImportService.SOURCE));
			assertTrue(ledger.hasReport(NizeImportService.SOURCE, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa02"));
			assertFalse(ledger.hasReport(NizeImportService.SOURCE, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa03"));

			// Never a personal entry.
			try (Statement statement = session.getConnection().createStatement();
					ResultSet result = statement.executeQuery("select count(1) from PERSONALIZATION")) {
				result.next();
				assertEquals(0, result.getInt(1));
			}
		}
	}

	@Test
	void testImportRespectsWhitelist() throws Exception {
		String phoneId = NumberAnalyzer.getPhoneId(number("+493012345681"));
		try (SqlSession session = _db.openSession()) {
			try (PreparedStatement statement = session.getConnection().prepareStatement("insert into WHITELIST (PHONE) values (?)")) {
				statement.setString(1, phoneId);
				statement.executeUpdate();
			}
			session.commit();
		}

		assertEquals(2, service().runImport(_db, fixtureClient(FIXTURE, new ArrayList<>()), NOW));
		assertEquals(0, votes("+493012345681"));
		assertEquals(List.of(), comments("+493012345681"));
	}

	@Test
	void testImportCatchUp() throws Exception {
		setNextDay(LocalDate.of(2026, 11, 1));

		List<long[]> requests = new ArrayList<>();
		service().runImport(_db, fixtureClient("{\"comments\": []}", requests), NOW);

		// At most 10 days back, up to yesterday.
		assertEquals(10, requests.size());
		assertEquals(TODAY - 10 * DAY, requests.get(0)[0]);
		assertEquals(YESTERDAY, requests.get(9)[0]);
		assertEquals("2026-11-20", nextDay());
	}

	@Test
	void testImportErrorStops() throws Exception {
		setNextDay(LocalDate.of(2026, 11, 17));

		List<long[]> requests = new ArrayList<>();
		PartnerFeedClient client = (from, to) -> {
			requests.add(new long[] {from, to});
			if (from == TODAY - 2 * DAY) {
				return PartnerReport.parseFeed(new StringReader(
					"{\"comments\": [{\"id\": \"x\", \"phone\": \"+493012345681\", \"created\": 1, \"score\": 1}], \"error\": {\"code\": 500}}"));
			}
			return PartnerReport.parseFeed(new StringReader("{\"comments\": []}"));
		};
		assertEquals(0, service().runImport(_db, client, NOW));

		// 17th imported, 18th failed and stays for the next run.
		assertEquals(2, requests.size());
		assertEquals("2026-11-18", nextDay());
		assertEquals(0, votes("+493012345681"));

		PartnerFeedClient failing = (from, to) -> {
			throw new IOException("HTTP 500");
		};
		assertEquals(0, service().runImport(_db, failing, NOW));
		assertEquals("2026-11-18", nextDay());
	}

	/**
	 * The partner capability is never part of a normally created token, the operator grants it by
	 * a DB update.
	 */
	@Test
	void testPartnerTokenCapability() throws Exception {
		_db.createUser("partner", "Partner", "de", "+49");
		de.haumacher.phoneblock.db.settings.AuthToken token = _db.createAPIToken("partner", NOW, "test", "Nize");
		assertFalse(token.isAccessPartner());
		assertFalse(_db.checkAuthToken(token.getToken(), NOW, "test", false).getAuthorization().isAccessPartner());

		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement("update TOKENS set ACCESS_PARTNER = true where ID = ?")) {
			statement.setLong(1, token.getId());
			assertEquals(1, statement.executeUpdate());
		}

		assertTrue(_db.checkAuthToken(token.getToken(), NOW, "test", false).getAuthorization().isAccessPartner());
	}

	/**
	 * Runs the real {@code db-migration-54.sql} on a schema without its objects.
	 */
	@Test
	void testMigration54() throws Exception {
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("DROP TABLE EXTERNAL_REPORTS");
			statement.execute("DROP INDEX PERSONALIZATION_CREATED_IDX");
			statement.execute("ALTER TABLE TOKENS DROP COLUMN ACCESS_PARTNER");
		}

		try (Connection connection = _dataSource.getConnection();
				java.io.InputStream in = SpamReports.class.getResourceAsStream("db-migration-54.sql")) {
			assertNotNull(in, "db-migration-54.sql must be on the classpath");
			org.apache.ibatis.jdbc.ScriptRunner sr = new org.apache.ibatis.jdbc.ScriptRunner(connection);
			sr.setAutoCommit(true);
			sr.setStopOnError(true);
			sr.setLogWriter(null);
			sr.runScript(new java.io.InputStreamReader(in, StandardCharsets.UTF_8));
		}

		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			try (ResultSet result = statement.executeQuery("select count(1) from TOKENS where ACCESS_PARTNER")) {
				result.next();
				assertEquals(0, result.getInt(1));
			}
		}
		try (SqlSession session = _db.openSession()) {
			ExternalReports ledger = session.getMapper(ExternalReports.class);
			ledger.addReport("test", "1", "030123456789", null, 1, Rating.B_MISSED);
			assertTrue(ledger.hasReport("test", "1"));
		}
	}

	// ---- export ledger: deletions and edits (#863) ----

	@Test
	void testRemoveBeforeDelivery() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		corroborate("+493012345671", 1);
		assertEquals(List.of("alice|+493012345671|" + (YESTERDAY + 1000) + "|report|undelivered"), feedRows());

		removeEntry("alice", "+493012345671", YESTERDAY + 2000);

		assertEquals(List.of(), feedRows(), "The partner never hears about an undelivered report.");
		assertEquals(List.of(), exportFeed(null, null, true).reports());
	}

	@Test
	void testRemoveAfterDelivery() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, "Fake bank", "de", YESTERDAY + 1000);
		corroborate("+493012345671", 1);

		List<PartnerReport> delivered = deliver();
		assertEquals(1, delivered.size());
		PartnerReport report = delivered.get(0);
		assertFalse(report.deleted());
		assertEquals(List.of("alice|+493012345671|" + (YESTERDAY + 1000) + "|report|delivered"), feedRows());

		removeEntry("alice", "+493012345671", YESTERDAY + 5000);
		assertEquals(List.of("alice|+493012345671|" + (YESTERDAY + 5000) + "|deleted|delivered"), feedRows());

		List<PartnerReport> feed = exportFeed(null, null, true).reports();
		assertEquals(1, feed.size());
		PartnerReport deletion = feed.get(0);
		assertTrue(deletion.deleted());
		assertEquals(report.id(), deletion.id(), "A deletion carries the id of the report.");
		assertEquals(report.senderId(), deletion.senderId());
		assertEquals("+493012345671", deletion.phone());
		assertEquals(YESTERDAY + 5000, deletion.created());
		assertNull(deletion.text());
		assertNull(deletion.score());
		assertNull(deletion.typeId());

		String json = toJson(feed);
		assertEquals("{\"comments\":[{\"id\":\"" + report.id() + "\",\"phone\":\"+493012345671\",\"senderId\":\""
			+ report.senderId() + "\",\"created\":" + (YESTERDAY + 5000) + ",\"deleted\":true}]}", json);

		// The deletion is parsed back by the import's reader.
		PartnerReport parsed = PartnerReport.parseFeed(new StringReader(json)).reports().get(0);
		assertEquals(deletion, parsed);
	}

	/**
	 * Without <code>includeDeleted</code>, the feed contains active reports only, in today's format.
	 */
	@Test
	void testFeedWithoutIncludeDeleted() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		_db.addRating("alice", number("+493012345672"), "+49", Rating.C_PING, null, "de", YESTERDAY + 2000);
		corroborate("+493012345671", 1);
		corroborate("+493012345672", 1);
		deliver();

		removeEntry("alice", "+493012345671", YESTERDAY + 3000);

		List<PartnerReport> feed = export(null, null);
		assertEquals(List.of("+493012345672"), phones(feed));
		assertFalse(toJson(feed).contains("deleted"), toJson(feed));

		assertEquals(2, exportFeed(null, null, true).reports().size());
	}

	@Test
	void testMoveToWhitelist() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		corroborate("+493012345671", 3);
		String id = deliver().get(0).id();

		_db.addRating("alice", number("+493012345671"), "+49", Rating.A_LEGITIMATE, "My dentist", "de", YESTERDAY + 5000);

		List<PartnerReport> feed = exportFeed(null, null, true).reports();
		assertEquals(1, feed.size());
		assertTrue(feed.get(0).deleted());
		assertEquals(id, feed.get(0).id());
		assertEquals(YESTERDAY + 5000, feed.get(0).created());

		// A comment edit on the whitelist entry does not revive the report.
		try (SqlSession session = _db.openSession()) {
			session.getMapper(SpamReports.class).updateUserComment(userId("alice"), phoneId("+493012345671"), "Dentist",
				YESTERDAY + 6000);
			session.commit();
		}
		assertEquals(List.of("alice|+493012345671|" + (YESTERDAY + 5000) + "|deleted|delivered"), feedRows());
	}

	@Test
	void testBlockAgainSameId() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		corroborate("+493012345671", 1);
		String id = deliver().get(0).id();

		removeEntry("alice", "+493012345671", YESTERDAY + 2000);
		_db.addRating("alice", number("+493012345671"), "+49", Rating.C_PING, null, "de", YESTERDAY + 3000);

		List<PartnerReport> feed = exportFeed(null, null, true).reports();
		assertEquals(1, feed.size(), "One entry per (user, phone), the deletion was replaced.");
		assertFalse(feed.get(0).deleted());
		assertEquals(id, feed.get(0).id(), "Blocking again keeps the id.");
		assertEquals(YESTERDAY + 3000, feed.get(0).created());
		assertEquals(10, feed.get(0).typeId());

		// Still known to the partner: removing it again, even before the next delivery, is a deletion.
		removeEntry("alice", "+493012345671", YESTERDAY + 4000);
		feed = exportFeed(null, null, true).reports();
		assertEquals(1, feed.size());
		assertTrue(feed.get(0).deleted());
		assertEquals(id, feed.get(0).id());
	}

	@Test
	void testEditSendsAgain() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.D_POLL, null, "de", YESTERDAY + 1000);
		corroborate("+493012345671", 1);
		String id = deliver().get(0).id();

		// Category changed by rating again.
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 2000);
		List<PartnerReport> feed = export(null, null);
		assertEquals(1, feed.size());
		assertEquals(id, feed.get(0).id());
		assertEquals(YESTERDAY + 2000, feed.get(0).created());
		assertEquals(8, feed.get(0).typeId());
		assertEquals(2, votes("+493012345671"), "Rating again casts no second vote.");

		// Comment edited on the settings page / through the API.
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			assertEquals(1, reports.updateUserComment(userId("alice"), phoneId("+493012345671"), "Kostenfalle", YESTERDAY + 3000));
			session.commit();
		}
		feed = export(null, null);
		assertEquals(YESTERDAY + 3000, feed.get(0).created());
		assertEquals("Kostenfalle", feed.get(0).text());

		// Unchanged values are no edit.
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			reports.updateUserComment(userId("alice"), phoneId("+493012345671"), "Kostenfalle", YESTERDAY + 4000);
			reports.updateUserRating(userId("alice"), phoneId("+493012345671"), Rating.G_FRAUD, YESTERDAY + 4000);
			session.commit();
		}
		assertEquals(YESTERDAY + 3000, export(null, null).get(0).created());

		// A new comment row with text (rating again with a comment).
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, "Falsche Bank", "de", YESTERDAY + 5000);
		feed = export(null, null);
		assertEquals(YESTERDAY + 5000, feed.get(0).created());
		assertEquals("Falsche Bank", feed.get(0).text());
		assertEquals(List.of("alice|+493012345671|" + (YESTERDAY + 5000) + "|report|delivered"), feedRows());
	}

	@Test
	void testAccountDeletion() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);
		_db.addRating("bob", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1500);
		corroborate("+493012345671", 1);
		String id = deliver().get(0).id();

		// Not yet delivered.
		_db.addRating("alice", number("+493012345672"), "+49", Rating.C_PING, null, "de", YESTERDAY + 2000);

		_db.deleteUser("alice", YESTERDAY + 5000);

		List<PartnerReport> feed = exportFeed(null, null, true).reports();
		assertEquals(2, feed.size());
		assertEquals(YESTERDAY + 1500, feed.get(0).created(), "Bob's report is untouched.");
		assertFalse(feed.get(0).deleted());
		assertTrue(feed.get(1).deleted());
		assertEquals(id, feed.get(1).id());
		assertEquals(YESTERDAY + 5000, feed.get(1).created());
		assertEquals(2, feedRows().size(), "Alice's undelivered report is dropped.");
	}

	@Test
	void testRemoveOldDeliveredReport() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		addBlocklistEntry("alice", "+493012345671", TODAY - 20 * DAY);
		corroborate("+493012345671", 2);
		assertEquals(List.of(), export(0L, NOW), "Outside the feed window.");

		// Delivered back then.
		try (SqlSession session = _db.openSession()) {
			assertEquals(1, session.getMapper(FeedReports.class).markDelivered(userId("alice"), phoneId("+493012345671")));
			session.commit();
		}

		removeEntry("alice", "+493012345671", YESTERDAY + 1000);

		List<PartnerReport> feed = exportFeed(null, null, true).reports();
		assertEquals(1, feed.size());
		assertTrue(feed.get(0).deleted());
		assertEquals(YESTERDAY + 1000, feed.get(0).created());
	}

	@Test
	void testCleanup() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		for (int n = 1; n <= 4; n++) {
			addBlocklistEntry("alice", "+49301234567" + n, TODAY - 30 * DAY);
		}
		try (SqlSession session = _db.openSession()) {
			FeedReports mapper = session.getMapper(FeedReports.class);
			for (int n = 1; n <= 4; n++) {
				mapper.markDelivered(userId("alice"), phoneId("+49301234567" + n));
			}
			session.commit();
		}
		removeEntry("alice", "+493012345671", TODAY - 11 * DAY);
		removeEntry("alice", "+493012345672", TODAY - 10 * DAY);
		removeEntry("alice", "+493012345673", YESTERDAY);

		assertEquals(1, _db.pruneFeedDeletions(NOW));

		assertEquals(List.of(
			"alice|+493012345672|" + (TODAY - 10 * DAY) + "|deleted|delivered",
			"alice|+493012345673|" + YESTERDAY + "|deleted|delivered",
			"alice|+493012345674|" + (TODAY - 30 * DAY) + "|report|delivered"), feedRows(),
			"Deletions in the feed window and delivered reports of existing blocks stay.");
	}

	/**
	 * Blocks from the web and the API ({@link DB#addRating(String, PhoneNumer, String, Rating, String, String, long)}),
	 * from CardDAV and from intercepted calls all reach the ledger, wildcards and whitelist entries do
	 * not.
	 */
	@Test
	void testAllBlockPathsReachLedger() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");

		// Web rating, POST /api/rate, settings blacklist.
		_db.addRating("alice", number("+493012345671"), "+49", Rating.G_FRAUD, null, "de", YESTERDAY + 1000);

		// Whitelist entry and wildcards.
		_db.addRating("alice", number("+493012345672"), "+49", Rating.A_LEGITIMATE, null, "de", YESTERDAY + 2000);
		_db.addWildcard("alice", "+4930999", true, YESTERDAY + 3000);
		_db.addWildcard("alice", "+4930888", false, YESTERDAY + 3000);

		// Intercepted call (auto-adds a block).
		interceptCall("alice", "+493012345673", YESTERDAY + 4000);

		// Fritz!Box CardDAV block.
		putCardDav("alice", "+493012345674");

		List<String> rows = feedRows();
		assertEquals(3, rows.size(), rows.toString());
		assertEquals("alice|+493012345671|" + (YESTERDAY + 1000) + "|report|undelivered", rows.get(0));
		assertEquals("alice|+493012345673|" + (YESTERDAY + 4000) + "|report|undelivered", rows.get(1));
		assertTrue(rows.get(2).startsWith("alice|+493012345674|"), rows.get(2));
	}

	private void putCardDav(String login, String phone) throws Exception {
		java.lang.reflect.Field instance = de.haumacher.phoneblock.db.DBService.class.getDeclaredField("INSTANCE");
		instance.setAccessible(true);
		Object before = instance.get(null);
		de.haumacher.phoneblock.carddav.resource.AddressBookCache cache =
			new de.haumacher.phoneblock.carddav.resource.AddressBookCache(() -> _db);
		cache.contextInitialized(null);
		instance.set(null, _db);
		try {
			String vCard = "BEGIN:VCARD\nVERSION:3.0\nUID:test\nFN:Test\nTEL;TYPE=WORK:" + phone + "\nEND:VCARD";
			jakarta.servlet.http.HttpServletRequest request = (jakarta.servlet.http.HttpServletRequest) java.lang.reflect.Proxy.newProxyInstance(
				getClass().getClassLoader(), new Class<?>[] { jakarta.servlet.http.HttpServletRequest.class },
				(proxy, m, args) -> {
					if ("getReader".equals(m.getName())) {
						return new java.io.BufferedReader(new StringReader(vCard));
					}
					throw new UnsupportedOperationException(m.getName());
				});
			int[] status = new int[1];
			jakarta.servlet.http.HttpServletResponse response = (jakarta.servlet.http.HttpServletResponse) java.lang.reflect.Proxy.newProxyInstance(
				getClass().getClassLoader(), new Class<?>[] { jakarta.servlet.http.HttpServletResponse.class },
				(proxy, m, args) -> {
					if ("setStatus".equals(m.getName())) {
						status[0] = (Integer) args[0];
					}
					return null;
				});
			new de.haumacher.phoneblock.carddav.resource.AddressResource(null, "https://x", "/x", login).put(request, response);
			assertEquals(204, status[0]);
		} finally {
			instance.set(null, before);
			cache.contextDestroyed(null);
		}
	}

	// ---- import: deletions and edits (#863) ----

	private static final String REPORT_ID = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb01";

	private static String report(long created, String fields) {
		return "{\"id\": \"" + REPORT_ID + "\", \"phone\": \"+493012345681\", \"senderId\": \"s1\", \"created\": " + created
			+ (fields.isEmpty() ? "" : ", " + fields) + "}";
	}

	private static String feed(String... entries) {
		return "{\"comments\": [" + String.join(", ", entries) + "]}";
	}

	private int importFeed(String json) throws IOException {
		try (SqlSession session = _db.openSession()) {
			int counted = service().importReports(_db, session, PartnerReport.parseFeed(new StringReader(json)).reports(),
				new ArrayList<>(), NOW);
			session.commit();
			return counted;
		}
	}

	@Test
	void testImportDeletion() throws Exception {
		corroborate("+493012345681", 1);
		double evidenceBefore = numberValue("+493012345681", "SPAM_EVIDENCE");

		assertEquals(1, importFeed(feed(report(YESTERDAY + 1000, "\"text\": \"Robocall\", \"score\": 1, \"typeId\": 9"))));
		assertEquals(2, votes("+493012345681"));
		assertEquals(1, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(1, comments("+493012345681").size());

		assertEquals(0, importFeed(feed(report(YESTERDAY + 5000, "\"deleted\": true"))));

		assertEquals(1, votes("+493012345681"), "Vote taken back.");
		assertEquals(0, ratingCount("+493012345681", "ADVERTISING"), "Rating counter taken back.");
		assertEquals(List.of(), comments("+493012345681"), "Comment taken back.");
		assertEquals(evidenceBefore, numberValue("+493012345681", "SPAM_EVIDENCE"), evidenceBefore * 1e-9,
			"Spam evidence taken back.");
		assertNull(ledgerRow());
		assertEquals(List.of(), feedRows(), "Imports never reach the export ledger.");
	}

	@Test
	void testImportUnknownDeletion() throws Exception {
		assertEquals(0, importFeed(feed(report(YESTERDAY + 5000, "\"deleted\": true"))));
		assertEquals(0, votes("+493012345681"));
		assertNull(ledgerRow());
	}

	/**
	 * Withdrawing a partner report whose number was hard-deleted as faded in the meantime (#341):
	 * nothing is left to take back, the number is not created again.
	 */
	@Test
	void testImportDeletionOfDeletedNumber() throws Exception {
		assertEquals(1, importFeed(feed(report(YESTERDAY + 1000, "\"text\": \"Robocall\", \"score\": 1, \"typeId\": 9"))));
		assertEquals(1, votes("+493012345681"));

		// The imported comment keeps the number, remove it so the number can fade out.
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("delete from COMMENTS");
		}
		assertEquals(1, _db.deleteFadedNumbers(NOW + 400 * DAY));
		assertNull(votesOrNull("+493012345681"));
		assertNotNull(ledgerRow());

		assertEquals(0, importFeed(feed(report(YESTERDAY + 5000, "\"deleted\": true"))));

		assertNull(votesOrNull("+493012345681"), "Not created again.");
		assertNull(ledgerRow());
	}

	@Test
	void testImportEdit() throws Exception {
		importFeed(feed(report(YESTERDAY + 1000, "\"text\": \"Werbung\", \"score\": 1, \"typeId\": 9")));
		double evidence = numberValue("+493012345681", "SPAM_EVIDENCE");

		assertEquals(1, importFeed(feed(report(YESTERDAY + 2000, "\"text\": \"Gewinnspiel\", \"typeId\": 3"))));

		assertEquals(1, votes("+493012345681"), "The edit replaces the counted report.");
		assertEquals(0, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(1, ratingCount("+493012345681", "GAMBLE"));
		assertEquals(List.of("nize|Gewinnspiel|F_GAMBLE|" + REPORT_ID), comments("+493012345681"));
		assertTrue(numberValue("+493012345681", "SPAM_EVIDENCE") >= evidence * (1 - 1e-9), "One report's evidence.");
		assertEquals(YESTERDAY + 2000, ledgerRow().created());
		assertEquals(Rating.F_GAMBLE, ledgerRow().rating());
	}

	@Test
	void testImportEditToTrustworthy() throws Exception {
		importFeed(feed(report(YESTERDAY + 1000, "\"text\": \"Werbung\", \"score\": 1, \"typeId\": 9")));
		assertEquals(1, votes("+493012345681"));

		assertEquals(0, importFeed(feed(report(YESTERDAY + 2000, "\"text\": \"Doch seriös\", \"score\": 5, \"typeId\": 2"))));

		assertEquals(0, votes("+493012345681"));
		assertEquals(0, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(List.of(), comments("+493012345681"), "A trustworthy report is not stored.");
		assertNull(ledgerRow());
	}

	@Test
	void testImportDeletedAndReAddedSameWindow() throws Exception {
		importFeed(feed(report(YESTERDAY + 1000, "\"score\": 1, \"typeId\": 9")));

		String sameDay = feed(
			report(YESTERDAY + 2000, "\"deleted\": true"),
			report(YESTERDAY + 3000, "\"score\": 1, \"typeId\": 10"));
		assertEquals(1, importFeed(sameDay));
		assertEquals(1, votes("+493012345681"));
		assertEquals(0, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(1, ratingCount("+493012345681", "PING"));
		assertEquals(YESTERDAY + 3000, ledgerRow().created());

		// Repeated window: nothing changes.
		assertEquals(0, importFeed(sameDay));
		assertEquals(1, votes("+493012345681"));
		assertEquals(1, ratingCount("+493012345681", "PING"));
		assertEquals(YESTERDAY + 3000, ledgerRow().created());
	}

	@Test
	void testImportOlderVersionsSkipped() throws Exception {
		importFeed(feed(report(YESTERDAY + 3000, "\"score\": 1, \"typeId\": 9")));

		assertEquals(0, importFeed(feed(report(YESTERDAY + 3000, "\"score\": 1, \"typeId\": 3"))), "Same version.");
		assertEquals(0, importFeed(feed(report(YESTERDAY + 2000, "\"score\": 1, \"typeId\": 3"))), "Older version.");
		assertEquals(0, importFeed(feed(report(YESTERDAY + 2000, "\"deleted\": true"))), "Older deletion.");

		assertEquals(1, votes("+493012345681"));
		assertEquals(1, ratingCount("+493012345681", "ADVERTISING"));
		assertEquals(0, ratingCount("+493012345681", "GAMBLE"));
		assertEquals(YESTERDAY + 3000, ledgerRow().created());
	}

	/**
	 * A feed in the format before #863 (no <code>deleted</code> field) is read as active reports.
	 */
	@Test
	void testParseWithoutDeletedField() throws Exception {
		List<PartnerReport> reports = PartnerReport.parseFeed(new StringReader(FIXTURE)).reports();
		assertEquals(7, reports.size());
		assertTrue(reports.stream().noneMatch(PartnerReport::deleted));

		assertFalse(PartnerReport.parseFeed(new StringReader(feed(report(1, "\"deleted\": false")))).reports().get(0).deleted());
		assertFalse(PartnerReport.parseFeed(new StringReader(feed(report(1, "\"deleted\": null")))).reports().get(0).deleted());
		assertTrue(PartnerReport.parseFeed(new StringReader(feed(report(1, "\"deleted\": true")))).reports().get(0).deleted());
	}

	/**
	 * Runs the real {@code db-migration-55.sql}: the exact blocks of the feed window of existing
	 * accounts, as not delivered.
	 */
	@Test
	void testMigration55() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		long alice = userId("alice");
		long now = System.currentTimeMillis();

		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("DROP TABLE FEED_REPORTS");
			statement.execute("insert into PERSONALIZATION (USERID, PHONE, BLOCKED, WILDCARD, CREATED) values "
				+ "(" + alice + ", '0301234567', true, false, " + (now - DAY) + "), "
				+ "(" + alice + ", '0301234568', true, false, " + (now - 20 * DAY) + "), "
				+ "(" + alice + ", '0301234569', false, false, " + (now - DAY) + "), "
				+ "(" + alice + ", '030999', true, true, " + (now - DAY) + "), "
				+ "(999999, '0301234567', true, false, " + (now - DAY) + ")");
		}

		try (Connection connection = _dataSource.getConnection();
				java.io.InputStream in = SpamReports.class.getResourceAsStream("db-migration-55.sql")) {
			assertNotNull(in, "db-migration-55.sql must be on the classpath");
			org.apache.ibatis.jdbc.ScriptRunner sr = new org.apache.ibatis.jdbc.ScriptRunner(connection);
			sr.setAutoCommit(true);
			sr.setStopOnError(true);
			sr.setLogWriter(null);
			sr.runScript(new java.io.InputStreamReader(in, StandardCharsets.UTF_8));
		}

		assertEquals(List.of("alice|+49301234567|" + (now - DAY) + "|report|undelivered"), feedRows());
	}

	// ---- helpers ----

	private long userId(String login) {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getUserId(login);
		}
	}

	private static String phoneId(String phone) {
		return NumberAnalyzer.getPhoneId(number(phone));
	}

	/**
	 * Removes a personal entry like the settings page and <code>DELETE /api/blacklist</code>.
	 */
	private void removeEntry(String login, String phone, long now) {
		String id = phoneId(phone);
		try (SqlSession session = _db.openSession()) {
			assertTrue(_db.removePersonalEntry(session.getMapper(BlockList.class), session.getMapper(SpamReports.class),
				userId(login), id, id, "+49", now));
			session.commit();
		}
	}

	/**
	 * Requests the full feed window with deletions and marks the delivered reports, like
	 * {@link PartnerReportsServlet} after a successful response.
	 */
	private List<PartnerReport> deliver() {
		PartnerExport.Export export = exportFeed(0L, NOW, true);
		try (SqlSession session = _db.openSession()) {
			export.markDelivered(session.getMapper(FeedReports.class));
			session.commit();
		}
		return export.reports();
	}

	/**
	 * The rows of the export ledger as <code>login|phone|changed|report-or-deleted|delivered</code>.
	 */
	private List<String> feedRows() throws Exception {
		List<String> result = new ArrayList<>();
		try (SqlSession session = _db.openSession();
				Statement statement = session.getConnection().createStatement();
				ResultSet rows = statement.executeQuery("""
					select u.LOGIN, f.PHONE, f.CHANGED, f.DELETED, f.DELIVERED
					from FEED_REPORTS f left outer join USERS u on u.ID = f.USERID
					order by f.USERID, f.PHONE
					""")) {
			while (rows.next()) {
				result.add(rows.getString(1) + "|" + NumberAnalyzer.toInternationalFormat(rows.getString(2)) + "|"
					+ rows.getLong(3) + "|" + (rows.getBoolean(4) ? "deleted" : "report") + "|"
					+ (rows.getBoolean(5) ? "delivered" : "undelivered"));
			}
		}
		return result;
	}

	private ExternalReports.LedgerRow ledgerRow() {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(ExternalReports.class).getReport(NizeImportService.SOURCE, REPORT_ID);
		}
	}

	private double numberValue(String phone, String column) throws Exception {
		try (SqlSession session = _db.openSession();
				PreparedStatement statement = session.getConnection().prepareStatement("select " + column + " from NUMBERS where PHONE = ?")) {
			statement.setString(1, phoneId(phone));
			try (ResultSet result = statement.executeQuery()) {
				return result.next() ? result.getDouble(1) : 0.0;
			}
		}
	}

	private static NizeImportService service() {
		return new NizeImportService(null, null, IndexUpdateService.NONE);
	}

	private static PartnerFeedClient fixtureClient(String json, List<long[]> requests) {
		return (from, to) -> {
			requests.add(new long[] {from, to});
			return PartnerReport.parseFeed(new StringReader(json));
		};
	}

	private static PhoneNumer number(String phone) {
		PhoneNumer result = NumberAnalyzer.parsePhoneNumber(phone, "+49");
		assertNotNull(result, phone);
		return result;
	}

	private void addBlocklistEntry(String login, String phone, long created) {
		PhoneNumer number = number(phone);
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId(login);
			session.getMapper(BlockList.class).addPersonalization(userId, NumberAnalyzer.getPhoneId(number),
				NumberAnalyzer.getPhoneHash(number), created);
			session.commit();
		}
	}

	/**
	 * Adds community votes from another (non-user) source, e.g. an FTC-style import, so that the
	 * number passes the corroboration filter {@link PartnerExport#MIN_VOTES}.
	 */
	private void corroborate(String phone, int votes) {
		try (SqlSession session = _db.openSession()) {
			_db.processVotesAndPublish(session.getMapper(SpamReports.class), number(phone), "+49", votes, YESTERDAY - DAY);
			session.commit();
		}
	}

	private void interceptCall(String login, String phone, long time) {
		PhoneNumer number = number(phone);
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId(login);
			_db.recordCall(session.getMapper(SpamReports.class), session.getMapper(BlockList.class), userId, number,
				NumberAnalyzer.getPhoneId(number), "+49", time);
			session.commit();
		}
	}


	private List<PartnerReport> export(Long from, Long to) {
		return exportFeed(from, to, false).reports();
	}

	private PartnerExport.Export exportFeed(Long from, Long to, boolean includeDeleted) {
		try (SqlSession session = _db.openSession()) {
			return PartnerExport.export(session.getMapper(FeedReports.class), SECRET, PartnerExport.window(from, to, NOW),
				includeDeleted);
		}
	}

	private static List<String> phones(List<PartnerReport> feed) {
		return feed.stream().map(PartnerReport::phone).collect(Collectors.toList());
	}

	private static String toJson(List<PartnerReport> feed) {
		StringWriter out = new StringWriter();
		try (JsonWriter json = new JsonWriter(new WriterAdapter(out))) {
			PartnerReport.writeFeed(json, feed);
		} catch (IOException ex) {
			throw new AssertionError(ex);
		}
		return out.toString();
	}

	private int votes(String phone) {
		Integer votes = votesOrNull(phone);
		return votes == null ? 0 : votes.intValue();
	}

	private Integer votesOrNull(String phone) {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(SpamReports.class).getVotes(NumberAnalyzer.getPhoneId(number(phone)));
		}
	}

	private int ratingCount(String phone, String column) throws Exception {
		try (SqlSession session = _db.openSession();
				PreparedStatement statement = session.getConnection().prepareStatement("select " + column + " from NUMBERS where PHONE = ?")) {
			statement.setString(1, NumberAnalyzer.getPhoneId(number(phone)));
			try (ResultSet result = statement.executeQuery()) {
				return result.next() ? result.getInt(1) : 0;
			}
		}
	}

	private List<String> comments(String phone) throws Exception {
		List<String> result = new ArrayList<>();
		try (SqlSession session = _db.openSession();
				PreparedStatement statement = session.getConnection().prepareStatement(
					"select SERVICE, COMMENT, RATING, ID, USERID from COMMENTS where PHONE = ? order by ID")) {
			statement.setString(1, NumberAnalyzer.getPhoneId(number(phone)));
			try (ResultSet rows = statement.executeQuery()) {
				while (rows.next()) {
					assertNull(rows.getObject(5), "Imported comments have no user.");
					result.add(rows.getString(1) + "|" + rows.getString(2) + "|" + rows.getString(3) + "|" + rows.getString(4));
				}
			}
		}
		return result;
	}

	private void setNextDay(LocalDate day) {
		try (SqlSession session = _db.openSession()) {
			session.getMapper(Users.class).addProperty(NizeImportService.PROPERTY_NEXT_DAY, day.toString());
			session.commit();
		}
	}

	private String nextDay() {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getProperty(NizeImportService.PROPERTY_NEXT_DAY);
		}
	}
}
