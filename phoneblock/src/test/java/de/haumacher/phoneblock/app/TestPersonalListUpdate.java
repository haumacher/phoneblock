/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.sql.Connection;
import java.sql.Statement;
import java.util.List;
import java.util.Locale;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.ListInput.Reason;
import de.haumacher.phoneblock.app.ListInput.Rejection;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.render.controller.BlacklistController;
import de.haumacher.phoneblock.app.render.controller.WildcardEntry;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test case for adding to and removing from the personal lists through {@link SettingsServlet}'s
 * storage helpers (#848).
 */
public class TestPersonalListUpdate {

	private static final String DE = NumberAnalyzer.GERMAN_DIAL_PREFIX;
	private static final String USER = "list-user";

	private DB _db;
	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private long _userId;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);

		_db.createUser(USER, "List User", "de", DE);
		try (SqlSession tx = _db.openSession()) {
			_userId = tx.getMapper(Users.class).getUserId(USER).longValue();
		}
	}

	@AfterEach
	public void tearDown() throws Exception {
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
	void testMixedInputSaved() {
		ListInput.Result result = addBlacklist("030 1234567\n+49301234*, ;\n\n0401111*;0221 9876543");
		assertEquals(List.of(), result.rejected());
		assertEquals(List.of("0301234567", "02219876543"), result.numbers());
		assertEquals(List.of("0301234", "0401111"), result.wildcards());

		assertEquals(asSet("0301234", "0401111"), asSet(wildcards()));

		// Both numbers are stored and voted, but 030 1234567 lies under the wildcard +49301234* and
		// is therefore hidden from the displayed list (wildcard-cover filter, #377).
		assertEquals(List.of("02219876543"), personalizations());
		try (SqlSession tx = _db.openSession()) {
			assertNotNull(tx.getMapper(BlockList.class).getPersonalizationActivity(_userId, "0301234567"));
		}
		assertEquals(1, _db.getVotesFor("0301234567"));
		assertEquals(1, _db.getVotesFor("02219876543"));
	}

	@Test
	void testRejectedEntriesReportedValidOnesSaved() {
		ListInput.Result result = addBlacklist("0301*234\n0301\nabc\n03*\n0402222*\n040 7654321");

		assertEquals(List.of(
			new Rejection("0301*234", Reason.WILDCARD_POSITION, null),
			new Rejection("0301", Reason.TOO_SHORT_USE_WILDCARD, "0301*"),
			new Rejection("abc", Reason.INVALID_NUMBER, null),
			new Rejection("03*", Reason.WILDCARD_INVALID, null)),
			result.rejected());

		assertEquals(List.of("0407654321"), personalizations());
		assertEquals(List.of("0402222"), wildcards());
	}

	@Test
	void testWildcardCastsNoVoteNumberDoes() {
		addBlacklist("0401111*\n030 1234567");

		assertEquals(1, _db.getVotesFor("0301234567"));

		// Neither the prefix itself nor a number under it received a community vote.
		assertEquals(0, _db.getVotesFor("0401111"));
		assertEquals(0, _db.getVotesFor("0401111234"));
	}

	@Test
	void testDeleteNumbersAndWildcardsInOneRequest() {
		addBlacklist("030 1234567, 040 7654321, 0401111*, +49301999*");

		try (SqlSession tx = _db.openSession()) {
			BlockList blocklist = tx.getMapper(BlockList.class);
			SpamReports reports = tx.getMapper(SpamReports.class);
			for (String key : List.of("bl-0301234567", "wc-0401111", "redirect", "action")) {
				SettingsServlet.removeEntry(_db, blocklist, reports, _userId, DE, key);
			}
			tx.commit();
		}

		assertEquals(List.of("0407654321"), personalizations());
		assertEquals(List.of("0301999"), wildcards());

		// Un-listing the number reverts the user's vote.
		assertEquals(0, _db.getVotesFor("0301234567"));
		assertEquals(1, _db.getVotesFor("0407654321"));
	}

	@Test
	void testWhitelistRejectsWildcards() {
		ListInput.Result result = SettingsServlet.addWhitelistEntries(_db, USER, DE, "de",
			"0401111*\n040 7654321", null, 1000);

		assertEquals(List.of(new Rejection("0401111*", Reason.WILDCARD_NOT_ALLOWED, null)), result.rejected());
		assertEquals(List.of(), wildcards());
		try (SqlSession tx = _db.openSession()) {
			assertEquals(List.of("0407654321"), tx.getMapper(BlockList.class).getWhiteList(_userId));
		}
	}

	/**
	 * A wildcard entered with '*' is listed with the same '*' text on the blacklist page.
	 */
	@Test
	void testWildcardRoundTrip() {
		addBlacklist("+49301234*\n+1888123*");

		List<String> displayed;
		try (SqlSession tx = _db.openSession()) {
			displayed = new BlacklistController().loadWildcards(tx.getMapper(BlockList.class), _userId)
				.stream().map(e -> e.getDisplay() + "*").sorted().toList();
		}
		assertEquals(List.of("+1888123*", "+49301234*"), displayed);

		// Entering the displayed text again yields the same stored prefixes.
		for (String text : displayed) {
			ListInput.Result again = ListInput.parse(text, DE, true);
			assertTrue(wildcards().containsAll(again.wildcards()));
			assertEquals(1, again.wildcards().size());
		}

		// The delete key of a listed entry removes exactly that entry.
		try (SqlSession tx = _db.openSession()) {
			BlockList blocklist = tx.getMapper(BlockList.class);
			for (WildcardEntry entry : new BlacklistController().loadWildcards(blocklist, _userId)) {
				SettingsServlet.removeEntry(_db, blocklist, tx.getMapper(SpamReports.class), _userId, DE,
					"wc-" + entry.getPhone());
			}
			tx.commit();
		}
		assertEquals(List.of(), wildcards());
	}

	/**
	 * The feedback names what was added as number and as wildcard and lists every rejected entry,
	 * with the '*' suggestion for an entry too short to be a number.
	 */
	@Test
	void testFeedbackMessage() {
		ListInput.Result result = ListInput.parse("030 1234567\n0401111*\n0301*234\n0301\nabc\n03*", DE, true);
		String message = SettingsServlet.listMessage(Locale.GERMAN, result);

		assertEquals(String.join("\n",
			"Als Nummer hinzugefügt: +49301234567",
			"Als Wildcard-Sperre hinzugefügt: +49401111*",
			"Nicht übernommen:",
			"„0301*234“: Ein * ist nur am Ende erlaubt (Wildcard-Sperre).",
			"„0301“: zu kurz für eine vollständige Telefonnummer. Um alle Nummern mit diesem Anfang zu sperren, gib 0301* ein.",
			"„abc“: keine gültige Telefonnummer.",
			"„03*“: kein gültiger Anfang für eine Wildcard-Sperre. Gib mindestens die Vorwahl an, beginnend mit 0, 00 oder +."),
			message);

		String whitelist = SettingsServlet.listMessage(Locale.GERMAN, ListInput.parse("0401111*, 0301", DE, false));
		assertEquals(String.join("\n",
			"Nicht übernommen:",
			"„0401111*“: Wildcards sind hier nicht möglich. Wildcard-Sperren verwaltest Du auf Deiner Blacklist.",
			"„0301“: zu kurz für eine vollständige Telefonnummer."),
			whitelist);
	}

	private ListInput.Result addBlacklist(String text) {
		return SettingsServlet.addBlacklistEntries(_db, USER, DE, "de", text, Rating.B_MISSED, null, 1000);
	}

	private List<String> personalizations() {
		try (SqlSession tx = _db.openSession()) {
			return tx.getMapper(BlockList.class).getPersonalizations(_userId);
		}
	}

	private List<String> wildcards() {
		try (SqlSession tx = _db.openSession()) {
			return tx.getMapper(BlockList.class).getWildcards(_userId, true);
		}
	}

	private static java.util.Set<String> asSet(String... values) {
		return java.util.Set.of(values);
	}

	private static java.util.Set<String> asSet(List<String> values) {
		return java.util.Set.copyOf(values);
	}

}
