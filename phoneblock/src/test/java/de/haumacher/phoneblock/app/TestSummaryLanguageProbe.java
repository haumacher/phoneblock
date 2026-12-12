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
class TestSummaryLanguageProbe {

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

	/**
	 * Probe: script and region subtags. A summary stored as "zh" shows on the zh-Hans page and
	 * one stored as "zh-Hans" too; a "de" summary never shows on the Chinese or Arabic page, and a
	 * Chinese one never on the German page.
	 */
	@Test
	void testScriptSubtags() {
		makeSpam();
		addSummary("de", SUMMARY_DE);
		addSummary("zh", "合成摘要：抽奖电话。");

		assertEquals("合成摘要：抽奖电话。", summary("zh-Hans"));
		assertEquals(SUMMARY_DE, summary("de"));
		assertNull(summary("ar"));
	}

	@Test
	void testFullTagStored() {
		makeSpam();
		addSummary("zh-Hans", "合成摘要。");
		assertEquals("合成摘要。", summary("zh-Hans"));
		assertNull(summary("de"));
		assertNull(summary("en-US"));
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
