/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.*;

import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.sql.Connection;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.Statement;
import java.time.LocalDate;
import java.time.ZoneOffset;
import java.util.ArrayList;
import java.util.List;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test case for {@link DB#deleteFadedNumbers(long)}, the hard delete of faded numbers (#341).
 */
class TestDeleteFadedNumbers {

	private static final long DAY = 24L * 60 * 60 * 1000;

	/** Time of the first activity in all tests. */
	private static final long T = LocalDate.of(2026, 6, 1).atStartOfDay().toInstant(ZoneOffset.UTC).toEpochMilli();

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

	/**
	 * A single spam vote decays below 0.25 after two classification half-lives (250 days); its
	 * Heat has long faded then.
	 */
	@Test
	void testSpamEvidenceThreshold() throws Exception {
		_db.processVotes(number("+493012345001"), "+49", 1, T);

		assertEquals(0, _db.deleteFadedNumbers(T + 240 * DAY), "Rating still above 0.25.");
		assertTrue(exists("+493012345001"));

		assertEquals(1, _db.deleteFadedNumbers(T + 260 * DAY));
		assertFalse(exists("+493012345001"));
	}

	@Test
	void testLegitEvidenceThreshold() throws Exception {
		_db.processVotes(number("+493012345002"), "+49", -1, T);

		assertEquals(0, _db.deleteFadedNumbers(T + 240 * DAY), "Rating still above 0.25.");
		assertTrue(exists("+493012345002"));

		assertEquals(1, _db.deleteFadedNumbers(T + 260 * DAY));
		assertFalse(exists("+493012345002"));
	}

	/**
	 * Both evidence columns must be below the threshold: a number with old spam votes but recent
	 * legitimate votes is still rated.
	 */
	@Test
	void testBothEvidenceColumnsChecked() throws Exception {
		_db.processVotes(number("+493012345003"), "+49", 1, T);
		_db.processVotes(number("+493012345003"), "+49", -1, T + 200 * DAY);

		assertEquals(0, _db.deleteFadedNumbers(T + 300 * DAY), "Legitimate rating still above 0.25.");
		assertTrue(exists("+493012345003"));

		assertEquals(1, _db.deleteFadedNumbers(T + 460 * DAY));
		assertFalse(exists("+493012345003"));
	}

	/**
	 * A faded rating is not enough while the number is still active: a recent search keeps it.
	 */
	@Test
	void testHeatThreshold() throws Exception {
		_db.processVotes(number("+493012345004"), "+49", 1, T);
		_db.addSearchHit(number("+493012345004"), "+49", T + 255 * DAY);

		assertEquals(0, _db.deleteFadedNumbers(T + 260 * DAY), "Searched for recently.");
		assertTrue(exists("+493012345004"));

		assertEquals(1, _db.deleteFadedNumbers(T + 280 * DAY));
		assertFalse(exists("+493012345004"));
	}

	/**
	 * A number that was only searched for has no rating at all, it is deleted as soon as its Heat
	 * (one search: 0.2) dropped below 0.1, after one Heat half-life.
	 */
	@Test
	void testSearchedOnly() throws Exception {
		_db.addSearchHit(number("+493012345005"), "+49", T);

		assertEquals(0, _db.deleteFadedNumbers(T + 10 * DAY), "Still active.");
		assertTrue(exists("+493012345005"));

		assertEquals(1, _db.deleteFadedNumbers(T + 20 * DAY));
		assertFalse(exists("+493012345005"));
	}

	@Test
	void testCommentKeepsNumber() throws Exception {
		_db.processVotes(number("+493012345006"), "+49", 1, T);
		try (SqlSession session = _db.openSession()) {
			session.getMapper(SpamReports.class).addComment("c-1", phoneId("+493012345006"), Rating.G_FRAUD,
				"Fake bank hotline", "de", "tellows", T, null);
			session.commit();
		}

		assertEquals(0, _db.deleteFadedNumbers(T + 1000 * DAY));
		assertTrue(exists("+493012345006"));
	}

	@Test
	void testPersonalListKeepsNumber() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.createUser("bob", "Bob", "de", "+49");

		// Rated by alice: a personal entry and a comment.
		_db.addRating("alice", number("+493012345007"), "+49", Rating.C_PING, null, "de", T);
		deleteComments("+493012345007");

		// Allowed by bob: a personal entry with legitimate evidence.
		_db.addRating("bob", number("+493012345008"), "+49", Rating.A_LEGITIMATE, null, "de", T);
		deleteComments("+493012345008");

		assertEquals(0, _db.deleteFadedNumbers(T + 1000 * DAY));
		assertTrue(exists("+493012345007"));
		assertTrue(exists("+493012345008"));
	}

	@Test
	void testDependentRows() throws Exception {
		// Deleted.
		_db.processVotes(number("+493012345009"), "+49", 1, T);
		_db.addSearchHit(number("+493012345009"), "+49", T);
		addSummary("+493012345009");
		_db.processVotes(number("+12025550101"), "+1", 1, T);
		addFtcReport("+12025550101");

		// Kept.
		_db.processVotes(number("+493012345010"), "+49", 1, T);
		_db.addSearchHit(number("+493012345010"), "+49", T);
		addSummary("+493012345010");
		_db.processVotes(number("+493012345010"), "+49", 1, T + 300 * DAY);
		_db.processVotes(number("+12025550102"), "+1", 1, T);
		addFtcReport("+12025550102");
		_db.processVotes(number("+12025550102"), "+1", 1, T + 300 * DAY);

		for (String phone : List.of("+493012345009", "+493012345010", "+12025550101", "+12025550102")) {
			assertTrue(count("NUMBERS_LOCALE", phoneId(phone)) > 0, phone);
			assertTrue(count("NUMBER_ACTIVITY", phoneId(phone)) > 0, phone);
		}

		assertEquals(2, _db.deleteFadedNumbers(T + 310 * DAY));

		for (String phone : List.of("+493012345009", "+12025550101")) {
			assertFalse(exists(phone), phone);
			assertEquals(0, count("NUMBERS_LOCALE", phoneId(phone)), phone);
			assertEquals(0, count("NUMBER_ACTIVITY", phoneId(phone)), phone);
		}
		assertEquals(0, count("SUMMARY", phoneId("+493012345009")));
		assertEquals(0, count("FTC_REPORTS", "+12025550101"));

		for (String phone : List.of("+493012345010", "+12025550102")) {
			assertTrue(exists(phone), phone);
			assertTrue(count("NUMBERS_LOCALE", phoneId(phone)) > 0, phone);
			assertTrue(count("NUMBER_ACTIVITY", phoneId(phone)) > 0, phone);
		}
		assertEquals(1, count("SUMMARY", phoneId("+493012345010")));
		assertEquals(1, count("FTC_REPORTS", "+12025550102"));
	}

	/**
	 * A deleted number that is reported again starts anew with one vote.
	 */
	@Test
	void testReportedAgain() throws Exception {
		_db.processVotes(number("+493012345011"), "+49", 1, T);
		_db.processVotes(number("+493012345011"), "+49", 1, T + DAY);
		assertEquals(2, votes("+493012345011"));

		assertEquals(1, _db.deleteFadedNumbers(T + 400 * DAY));
		assertNull(votesOrNull("+493012345011"));

		long again = T + 401 * DAY;
		_db.processVotes(number("+493012345011"), "+49", 1, again);
		assertEquals(1, votes("+493012345011"));
		assertEquals(1.0, Ema.decode(value("+493012345011", "SPAM_EVIDENCE"), again, Ema.CLASSIFICATION_TAU_MILLIS), 1e-9);
		assertEquals(0.0, value("+493012345011", "LEGIT_EVIDENCE"));
	}

	/**
	 * A run ends at its limit, also within a batch, and the next one continues: the first run on the
	 * live database filled the disk.
	 */
	@Test
	void testLimitPerRun() throws Exception {
		for (int n = 0; n < 10; n++) {
			_db.processVotes(NumberAnalyzer.analyze("+4930111222" + n, "+49"), "+49", 1, T);
		}

		assertEquals(6, _db.deleteFadedNumbers(T + 400 * DAY, 4, 6));
		assertEquals(4, _db.deleteFadedNumbers(T + 400 * DAY, 4, 6));
		assertEquals(0, _db.deleteFadedNumbers(T + 400 * DAY, 4, 6));
	}

	/**
	 * More numbers than fit into one batch, interleaved with numbers that are kept, so that the
	 * scan has to step over them.
	 */
	@Test
	void testMultipleBatches() throws Exception {
		List<String> faded = new ArrayList<>();
		List<String> kept = new ArrayList<>();
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			for (int n = 0; n < 25; n++) {
				String phone = "+4930123451" + (n < 10 ? "0" : "") + n;
				_db.processVotes(reports, number(phone), "+49", 1, T);
				if (n % 3 == 0) {
					reports.addComment("c-" + n, phoneId(phone), Rating.E_ADVERTISING, "Werbung", "de", "tellows", T, null);
					kept.add(phone);
				} else {
					faded.add(phone);
				}
			}
			session.commit();
		}

		assertEquals(faded.size(), _db.deleteFadedNumbers(T + 400 * DAY, 4, 1000));
		for (String phone : faded) {
			assertFalse(exists(phone), phone);
		}
		for (String phone : kept) {
			assertTrue(exists(phone), phone);
		}

		assertEquals(0, _db.deleteFadedNumbers(T + 400 * DAY, 4, 1000), "Nothing left to delete.");
	}

	/**
	 * The faded-number check of a number on a personal list must be answerable from an index, see
	 * {@code db-migration-56.sql}.
	 */
	@Test
	void testMigration56() throws Exception {
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("DROP INDEX PERSONALIZATION_PHONE_IDX");
		}
		assertFalse(hasIndex("PERSONALIZATION_PHONE_IDX"));

		try (Connection connection = _dataSource.getConnection();
				InputStream in = SpamReports.class.getResourceAsStream("db-migration-56.sql")) {
			assertNotNull(in, "db-migration-56.sql must be on the classpath");
			org.apache.ibatis.jdbc.ScriptRunner sr = new org.apache.ibatis.jdbc.ScriptRunner(connection);
			sr.setAutoCommit(true);
			sr.setStopOnError(true);
			sr.setLogWriter(null);
			sr.runScript(new InputStreamReader(in, StandardCharsets.UTF_8));
		}
		assertTrue(hasIndex("PERSONALIZATION_PHONE_IDX"));
	}

	// ---- helpers ----

	private static PhoneNumer number(String phone) {
		PhoneNumer result = NumberAnalyzer.parsePhoneNumber(phone, phone.startsWith("+1") ? "+1" : "+49");
		assertNotNull(result, phone);
		return result;
	}

	private static String phoneId(String phone) {
		return NumberAnalyzer.getPhoneId(number(phone));
	}

	private boolean exists(String phone) {
		return votesOrNull(phone) != null;
	}

	private int votes(String phone) {
		Integer votes = votesOrNull(phone);
		assertNotNull(votes, phone);
		return votes.intValue();
	}

	private Integer votesOrNull(String phone) {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(SpamReports.class).getVotes(phoneId(phone));
		}
	}

	private double value(String phone, String column) throws Exception {
		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement("select " + column + " from NUMBERS where PHONE = ?")) {
			statement.setString(1, phoneId(phone));
			try (ResultSet result = statement.executeQuery()) {
				assertTrue(result.next(), phone);
				return result.getDouble(1);
			}
		}
	}

	private int count(String table, String key) throws Exception {
		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement("select count(*) from " + table + " where PHONE = ?")) {
			statement.setString(1, key);
			try (ResultSet result = statement.executeQuery()) {
				result.next();
				return result.getInt(1);
			}
		}
	}

	private boolean hasIndex(String name) throws Exception {
		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement(
					"select count(*) from INFORMATION_SCHEMA.INDEXES where INDEX_NAME = ?")) {
			statement.setString(1, name);
			try (ResultSet result = statement.executeQuery()) {
				result.next();
				return result.getInt(1) > 0;
			}
		}
	}

	private void deleteComments(String phone) throws Exception {
		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement("delete from COMMENTS where PHONE = ?")) {
			statement.setString(1, phoneId(phone));
			statement.executeUpdate();
		}
	}

	private void addSummary(String phone) {
		try (SqlSession session = _db.openSession()) {
			session.getMapper(SpamReports.class).insertSummary(phoneId(phone), "de", "Zusammenfassung", Long.valueOf(T));
			session.commit();
		}
	}

	private void addFtcReport(String phone) {
		try (SqlSession session = _db.openSession()) {
			session.getMapper(FtcReports.class).insertFtcReport(phone, 1, 1);
			session.commit();
		}
	}

}
