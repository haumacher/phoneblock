/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.exchange;

import static org.junit.jupiter.api.Assertions.*;

import java.io.StringReader;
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
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.FeedReports;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Probe for #863: the import's takeback composed with a user's own report on the same number.
 *
 * <p>
 * A partner report corroborates a user's own report, so it is delivered. The partner then deletes
 * its report: only the partner's vote and comment go, the user's report stays delivered and
 * unchanged. When the user later removes the block, the deletion is sent with the id of the
 * delivered report, although the number no longer passes the vote filter.
 * </p>
 */
class TestPartnerExchangeProbe {

	private static final long DAY = PartnerExport.DAY_MILLIS;
	private static final long TODAY = LocalDate.of(2026, 11, 20).atStartOfDay().toInstant(ZoneOffset.UTC).toEpochMilli();
	private static final long NOW = TODAY + 12 * 60 * 60 * 1000L;
	private static final long YESTERDAY = TODAY - DAY;
	private static final byte[] SECRET = "probe-secret".getBytes(StandardCharsets.UTF_8);

	private static final String PHONE = "+493012345681";
	private static final String NIZE_ID = "cccccccccccccccccccccccccccccc01";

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
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("SHUTDOWN");
		}
		_scheduler.contextDestroyed(null);
	}

	@Test
	void testPartnerDeletionLeavesOwnReport() throws Exception {
		_db.createUser("alice", "Alice", "de", "+49");
		_db.addRating("alice", number(PHONE), "+49", Rating.G_FRAUD, "Falsche Bank", "de", YESTERDAY + 1000);
		assertEquals(1, votes());
		assertEquals(List.of(), export(false), "Not corroborated yet.");

		importFeed("{\"id\": \"" + NIZE_ID + "\", \"phone\": \"" + PHONE
			+ "\", \"senderId\": \"s1\", \"created\": " + (YESTERDAY + 2000)
			+ ", \"text\": \"Werbung\", \"score\": 1, \"typeId\": 9}");
		assertEquals(2, votes());

		List<PartnerReport> delivered = deliver();
		assertEquals(1, delivered.size(), "The partner's vote corroborates Alice's report: " + delivered);
		PartnerReport own = delivered.get(0);
		assertFalse(own.deleted());
		assertEquals("Falsche Bank", own.text());

		// The partner withdraws its report.
		importFeed("{\"id\": \"" + NIZE_ID + "\", \"phone\": \"" + PHONE
			+ "\", \"senderId\": \"s1\", \"created\": " + (YESTERDAY + 3000) + ", \"deleted\": true}");
		assertEquals(1, votes(), "Only the partner's vote is taken back.");
		assertEquals(List.of("Falsche Bank"), userComments(), "Alice's comment stays.");
		assertEquals(1, ratingCount("FRAUD"), "Alice's rating stays.");
		assertEquals(0, ratingCount("ADVERTISING"));

		// Alice's report is unchanged, so not sent again.
		assertEquals(List.of(), export(true));

		// Alice removes the block: the deletion carries the delivered id, without the vote filter.
		String id = NumberAnalyzer.getPhoneId(number(PHONE));
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("alice");
			assertTrue(_db.removePersonalEntry(session.getMapper(BlockList.class), session.getMapper(SpamReports.class),
				userId, id, id, "+49", YESTERDAY + 4000));
			session.commit();
		}
		assertEquals(0, votes());
		assertEquals(List.of(), export(false), "No deletions without includeDeleted.");

		List<PartnerReport> withDeleted = export(true);
		assertEquals(1, withDeleted.size());
		PartnerReport deletion = withDeleted.get(0);
		assertTrue(deletion.deleted());
		assertEquals(own.id(), deletion.id());
		assertEquals(own.senderId(), deletion.senderId());
		assertEquals(PHONE, deletion.phone());
		assertEquals(YESTERDAY + 4000, deletion.created());
		assertNull(deletion.score());
		assertNull(deletion.typeId());
		assertNull(deletion.text());
	}

	private void importFeed(String entry) throws Exception {
		try (SqlSession session = _db.openSession()) {
			new NizeImportService(null, null, IndexUpdateService.NONE).importReports(_db, session,
				PartnerReport.parseFeed(new StringReader("{\"comments\": [" + entry + "]}")).reports(),
				new ArrayList<>(), NOW);
			session.commit();
		}
	}

	private List<PartnerReport> export(boolean includeDeleted) {
		try (SqlSession session = _db.openSession()) {
			return PartnerExport.export(session.getMapper(FeedReports.class), SECRET,
				PartnerExport.window(0L, NOW, NOW), includeDeleted).reports();
		}
	}

	private List<PartnerReport> deliver() {
		try (SqlSession session = _db.openSession()) {
			PartnerExport.Export export = PartnerExport.export(session.getMapper(FeedReports.class), SECRET,
				PartnerExport.window(0L, NOW, NOW), true);
			export.markDelivered(session.getMapper(FeedReports.class));
			session.commit();
			return export.reports();
		}
	}

	private int votes() {
		try (SqlSession session = _db.openSession()) {
			Integer votes = session.getMapper(SpamReports.class).getVotes(NumberAnalyzer.getPhoneId(number(PHONE)));
			return votes == null ? 0 : votes.intValue();
		}
	}

	private int ratingCount(String column) throws Exception {
		try (SqlSession session = _db.openSession();
				PreparedStatement statement = session.getConnection().prepareStatement("select " + column + " from NUMBERS where PHONE = ?")) {
			statement.setString(1, NumberAnalyzer.getPhoneId(number(PHONE)));
			try (ResultSet result = statement.executeQuery()) {
				return result.next() ? result.getInt(1) : 0;
			}
		}
	}

	private List<String> userComments() throws Exception {
		List<String> result = new ArrayList<>();
		try (SqlSession session = _db.openSession();
				PreparedStatement statement = session.getConnection().prepareStatement(
					"select COMMENT from COMMENTS where PHONE = ? order by ID")) {
			statement.setString(1, NumberAnalyzer.getPhoneId(number(PHONE)));
			try (ResultSet rows = statement.executeQuery()) {
				while (rows.next()) {
					result.add(rows.getString(1));
				}
			}
		}
		return result;
	}

	private static PhoneNumer number(String phone) {
		PhoneNumer result = NumberAnalyzer.parsePhoneNumber(phone, "+49");
		assertNotNull(result, phone);
		return result;
	}
}
