/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.*;

import java.nio.charset.StandardCharsets;
import java.sql.Connection;
import java.sql.Statement;
import java.util.List;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.exchange.PartnerExport;
import de.haumacher.phoneblock.exchange.PartnerReport;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Probe for #341 composed with the partner export ledger (#863): a block that
 * was delivered to the partner and then removed leaves a deletion in
 * FEED_REPORTS. When its number later fades and is hard-deleted, the deletion
 * must still be sent, and the number must not come back.
 */
class TestDeleteFadedNumbersProbe {

	private static final long DAY = PartnerExport.DAY_MILLIS;
	private static final long T0 = 1_780_000_000_000L - (1_780_000_000_000L % DAY);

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

	@Test
	void testDeletionSurvivesHardDelete() {
		_db.createUser("alice", "Alice", "de", "+49");
		PhoneNumer number = NumberAnalyzer.parsePhoneNumber("+49301234567", "+49");
		String phone = NumberAnalyzer.getPhoneId(number);
		byte[] secret = "probe".getBytes(StandardCharsets.UTF_8);

		long later = T0 + 400 * DAY;
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("alice");
			_db.processVotesAndPublish(session.getMapper(SpamReports.class), number, "+49", 1, T0);
			BlockList blocklist = session.getMapper(BlockList.class);
			blocklist.addPersonalization(userId, phone, NumberAnalyzer.getPhoneHash(number), T0);
			blocklist.markDelivered(userId, phone);
			blocklist.removePersonalization(userId, phone, later - DAY / 2);
			session.commit();
		}

		assertTrue(_db.deleteFadedNumbers(later) >= 1, "the faded number is deleted");
		try (SqlSession session = _db.openSession()) {
			assertNull(session.getMapper(SpamReports.class).getVotes(phone), "number gone");

			List<PartnerReport> feed = PartnerExport.export(session.getMapper(FeedReports.class), secret,
				PartnerExport.window(later - DAY, later, later), true).reports();
			assertEquals(1, feed.size(), "the deletion is still sent: " + feed);
			assertTrue(feed.get(0).deleted());
			assertEquals("+49301234567", feed.get(0).phone());

			assertNull(session.getMapper(SpamReports.class).getVotes(phone), "export does not recreate it");
		}
	}
}
