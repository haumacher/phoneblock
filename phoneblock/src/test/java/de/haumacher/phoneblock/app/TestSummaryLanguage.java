/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.*;

import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.sql.Connection;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.util.Collections;
import java.util.List;
import java.util.Set;

import javax.sql.DataSource;

import org.apache.ibatis.jdbc.ScriptRunner;
import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.api.model.SearchResult;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.scheduler.SchedulerService;
import de.haumacher.phoneblock.shared.Language;

/**
 * One summary per number and language (#160): the page shows the summary only in its own
 * language, without a fallback to another one.
 */
class TestSummaryLanguage {

	private static final String PHONE = "004930123456";
	private static final String DIAL_PREFIX = "+49";
	private static final Set<String> LANGS = Collections.singleton("de");

	private static final String SUMMARY_DE = "Synthetische Zusammenfassung: Gewinnspiel-Anrufe.";
	private static final String SUMMARY_EN = "Synthetic summary: sweepstakes calls.";
	private static final String SUMMARY_AR = "ملخص اصطناعي: مكالمات مسابقات.";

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

	@Test
	void testGermanOnly() {
		makeSpam();
		addSummary("de", SUMMARY_DE);

		assertEquals(SUMMARY_DE, summary("de"));
		assertNull(summary("en-US"));
		assertNull(summary("fr"));
	}

	@Test
	void testGermanAndEnglish() {
		makeSpam();
		addSummary("de", SUMMARY_DE);
		addSummary("en-US", SUMMARY_EN);

		assertEquals(SUMMARY_DE, summary("de"));
		assertEquals(SUMMARY_EN, summary("en-US"));
	}

	/**
	 * {@code en} and {@code en-US} mean the same.
	 */
	@Test
	void testEnglishAlias() {
		makeSpam();
		addSummary("en", SUMMARY_EN);

		assertEquals(SUMMARY_EN, summary("en-US"));
		assertEquals(SUMMARY_EN, summary(Language.fromTag("en")));
		assertNull(summary("de"));
	}

	@Test
	void testRightToLeft() {
		makeSpam();
		addSummary("de", SUMMARY_DE);
		assertNull(summary("ar"));

		addSummary("ar", SUMMARY_AR);
		assertEquals(SUMMARY_AR, summary("ar"));
		assertEquals(SUMMARY_DE, summary("de"));
	}

	@Test
	void testNoLanguageNoSummary() {
		makeSpam();
		addSummary("de", SUMMARY_DE);

		try (SqlSession session = _db.openSession()) {
			assertNull(session.getMapper(SpamReports.class).getSummary(phoneId(), null));
		}
	}

	/**
	 * The hard delete of faded numbers (#341) removes the summaries in all languages.
	 */
	@Test
	void testDeleteSummariesAllLanguages() {
		addSummary("de", SUMMARY_DE);
		addSummary("en-US", SUMMARY_EN);

		try (SqlSession session = _db.openSession()) {
			assertEquals(2, session.getMapper(SpamReports.class).deleteSummaries(List.of(phoneId())));
			session.commit();
		}
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			assertNull(reports.getSummary(phoneId(), Language.fromTag("de")));
			assertNull(reports.getSummary(phoneId(), Language.fromTag("en-US")));
		}
	}

	@Test
	void testUpdateSummaryPerLanguage() {
		addSummary("de", SUMMARY_DE);
		addSummary("en-US", SUMMARY_EN);

		try (SqlSession session = _db.openSession()) {
			assertEquals(1, session.getMapper(SpamReports.class).updateSummary(phoneId(), "de", "Neu.", 2000L));
			session.commit();
		}
		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			assertEquals("Neu.", reports.getSummary(phoneId(), Language.fromTag("de")));
			assertEquals(SUMMARY_EN, reports.getSummary(phoneId(), Language.fromTag("en-US")));
		}
	}

	/**
	 * Runs the real {@code db-migration-57.sql} on the old table with existing rows: all summaries
	 * are kept as German ones, afterwards a number can have one summary per language.
	 */
	@Test
	void testMigration57() throws Exception {
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("DROP TABLE SUMMARY");
			statement.execute("""
				CREATE TABLE SUMMARY (
					PHONE CHARACTER VARYING(100) NOT NULL,
					COMMENT CHARACTER VARYING(4096) NOT NULL,
					CREATED BIGINT NOT NULL,
					CONSTRAINT SUMMARY_PK PRIMARY KEY (PHONE)
				)""");
			statement.execute("INSERT INTO SUMMARY (PHONE, COMMENT, CREATED) VALUES ('030111111', 'Erste.', 1)");
			statement.execute("INSERT INTO SUMMARY (PHONE, COMMENT, CREATED) VALUES ('030222222', 'Zweite.', 2)");
		}

		try (Connection connection = _dataSource.getConnection();
				InputStream in = SpamReports.class.getResourceAsStream("db-migration-57.sql")) {
			assertNotNull(in, "db-migration-57.sql must be on the classpath");
			ScriptRunner sr = new ScriptRunner(connection);
			sr.setAutoCommit(true);
			sr.setStopOnError(true);
			sr.setLogWriter(null);
			sr.runScript(new InputStreamReader(in, StandardCharsets.UTF_8));
		}

		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			try (ResultSet result = statement.executeQuery("SELECT PHONE, LANG, COMMENT, CREATED FROM SUMMARY ORDER BY PHONE")) {
				assertTrue(result.next());
				assertEquals("030111111", result.getString(1));
				assertEquals("de", result.getString(2));
				assertEquals("Erste.", result.getString(3));
				assertEquals(1, result.getLong(4));
				assertTrue(result.next());
				assertEquals("030222222", result.getString(1));
				assertEquals("de", result.getString(2));
				assertEquals("Zweite.", result.getString(3));
				assertEquals(2, result.getLong(4));
				assertFalse(result.next());
			}

			// A second language for the same number is allowed now.
			statement.execute("INSERT INTO SUMMARY (PHONE, LANG, COMMENT, CREATED) VALUES ('030111111', 'en-US', 'First.', 3)");

			// The same language twice is not.
			assertThrows(SQLException.class, () -> statement.execute(
				"INSERT INTO SUMMARY (PHONE, LANG, COMMENT, CREATED) VALUES ('030111111', 'de', 'Doppelt.', 4)"));

			// The language must be named explicitly, there is no default.
			assertThrows(SQLException.class, () -> statement.execute(
				"INSERT INTO SUMMARY (PHONE, COMMENT, CREATED) VALUES ('030333333', 'Ohne Sprache.', 5)"));
		}

		try (SqlSession session = _db.openSession()) {
			SpamReports reports = session.getMapper(SpamReports.class);
			assertEquals("Erste.", reports.getSummary("030111111", Language.fromTag("de")));
			assertEquals("First.", reports.getSummary("030111111", Language.fromTag("en-US")));
			assertNull(reports.getSummary("030222222", Language.fromTag("en-US")));
		}
	}

	private String summary(String langTag) {
		Language lang = Language.fromTag(langTag);
		assertEquals(langTag, lang.tag);
		return summary(lang);
	}

	private String summary(Language lang) {
		PhoneNumer number = NumberAnalyzer.analyze(PHONE, DIAL_PREFIX);
		try (SqlSession session = _db.openSession()) {
			SearchResult result = SearchServlet.analyzeDb(_db, session, number, DIAL_PREFIX, false, LANGS, lang);
			return result.getAiSummary();
		}
	}

	private void addSummary(String lang, String text) {
		try (SqlSession session = _db.openSession()) {
			session.getMapper(SpamReports.class).insertSummary(phoneId(), lang, text, 1000L);
			session.commit();
		}
	}

	private static String phoneId() {
		return NumberAnalyzer.getPhoneId(NumberAnalyzer.analyze(PHONE, DIAL_PREFIX));
	}

	/**
	 * Spam votes, so that the details (and the summary) are not suppressed.
	 */
	private void makeSpam() {
		long time = System.currentTimeMillis() - 60_000L;
		_db.createUser("reporter-1", "Reporter 1", "de", DIAL_PREFIX);
		addRating("reporter-1", Rating.G_FRAUD, "Synthetischer Kommentar 1", time++);
		_db.createUser("reporter-2", "Reporter 2", "de", DIAL_PREFIX);
		addRating("reporter-2", Rating.G_FRAUD, "Synthetischer Kommentar 2", time++);
	}

	private void addRating(String userName, Rating rating, String comment, long now) {
		_db.addRating(userName, NumberAnalyzer.analyze(PHONE, DIAL_PREFIX), DIAL_PREFIX, rating, comment, "de", now);
	}
}
