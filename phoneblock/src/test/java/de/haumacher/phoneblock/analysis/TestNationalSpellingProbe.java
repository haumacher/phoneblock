/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.analysis;

import static org.junit.jupiter.api.Assertions.*;

import java.sql.Connection;
import java.sql.Statement;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Probe for #432: the new spellings composed with the rating path. Users in
 * different countries who type the same number their own way must vote on one
 * number, and a +1 user's range must cover the numbers a call delivers.
 */
class TestNationalSpellingProbe {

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
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute("SHUTDOWN");
		}
		_scheduler.contextDestroyed(null);
	}

	private void rate(String login, String dialPrefix, String typed) {
		PhoneNumer number = NumberAnalyzer.parsePhoneNumber(typed, dialPrefix);
		assertNotNull(number, dialPrefix + " " + typed);
		_db.addRating(login, number, dialPrefix, Rating.B_MISSED, null, "en", 1_000_000L);
	}

	private int votes(String international) {
		try (SqlSession session = _db.openSession()) {
			Integer v = session.getMapper(SpamReports.class)
				.getVotes(NumberAnalyzer.getPhoneId(NumberAnalyzer.parsePhoneNumber(international, "+49")));
			return v == null ? 0 : v.intValue();
		}
	}

	@Test
	void testOneNumberManySpellings() {
		_db.createUser("us", "US", "en-US", "+1");
		_db.createUser("de", "DE", "de", "+49");
		_db.createUser("ru", "RU", "ru", "+7");
		_db.createUser("jp", "JP", "ja", "+81");

		rate("us", "+1", "011 49 30 12345678");
		rate("de", "+49", "030 12345678");
		rate("ru", "+7", "8 10 49 30 12345678");
		rate("jp", "+81", "010-49-30-12345678");
		assertEquals(4, votes("+493012345678"));

		rate("us", "+1", "(202) 555-0123");
		rate("de", "+49", "001 202 555 0123");
		rate("ru", "+7", "810 1 202 555 0123");
		assertEquals(3, votes("+12025550123"));
	}

	@Test
	void testUsRangeCoversCalls() {
		String bare = NumberAnalyzer.toWildcardId("202 555", "+1");
		String withTrunk = NumberAnalyzer.toWildcardId("1 202 555", "+1");
		assertNotNull(bare);
		assertEquals(withTrunk, bare, "range with and without the leading 1");
		String call = NumberAnalyzer.getPhoneId(NumberAnalyzer.parsePhoneNumber("+1 202 555 0199", "+49"));
		assertTrue(call.startsWith(bare), bare + " covers " + call);
	}
}
