/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.sql.Connection;
import java.sql.Statement;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.ZoneId;
import java.util.Locale;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.AssignContributionServlet.Outcome;
import de.haumacher.phoneblock.app.AssignContributionServlet.Result;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.Contribution;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test case for {@link AssignContributionServlet#assignContribution(Users, long, String, String, ZoneId)}
 * (#527).
 */
public class TestAssignContribution {

	private static final ZoneId ZONE = ZoneId.of("Europe/Berlin");

	private static final String SENDER = "Erika Mustermann";

	private static final LocalDate DAY = LocalDate.of(2026, 3, 27);

	private DB _db;
	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private long _userId;
	private long _otherId;
	private int _tx;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);

		_db.createUser("contrib-user", "Contrib User", "de", NumberAnalyzer.GERMAN_DIAL_PREFIX);
		_db.createUser("other-user", "Other User", "de", NumberAnalyzer.GERMAN_DIAL_PREFIX);
		try (SqlSession tx = _db.openSession()) {
			Users users = tx.getMapper(Users.class);
			_userId = users.getUserId("contrib-user").longValue();
			_otherId = users.getUserId("other-user").longValue();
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
	void testAssignedOnExactDay() {
		String tx = contribution(SENDER, DAY, 1500, null);

		Result result = assign(SENDER, DAY.toString());

		assertEquals(Outcome.ASSIGNED, result.outcome());
		assertEquals(tx, result.contribution().getTx());
		assertEquals(Long.valueOf(_userId), userOf(tx));
		assertEquals(1500, credit("contrib-user"));
		assertFalse(result.outcome().isWarning());

		assertEquals("Danke! Deine am 27.03.2026 überwiesene Spende in Höhe von 15,00\u00A0€ ist jetzt Deinem Konto zugeordnet.",
			AssignContributionServlet.message(Locale.GERMAN, result, ZONE));
	}

	@Test
	void testNameIgnoresCaseAndExtraSpaces() {
		String tx = contribution("Erika  Mustermann", DAY, 500, null);

		assertEquals(Outcome.ASSIGNED, assign("  erika   MUSTERMANN ", DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(tx));
	}

	@Test
	void testNameMustMatchInFull() {
		contribution(SENDER, DAY, 500, null);

		assertEquals(Outcome.NOT_FOUND, assign("Erika", DAY.toString()).outcome());
		assertEquals(Outcome.NOT_FOUND, assign("Erika Mustermann-Beispiel", DAY.toString()).outcome());
		assertEquals(0, credit("contrib-user"));
	}

	@Test
	void testTimeOfDayIgnored() {
		// A contribution recorded with a time, not at midnight.
		String tx = contribution(SENDER, DAY.atTime(17, 45), 500, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(tx));
	}

	@Test
	void testNotFound() {
		Result result = assign(SENDER, DAY.toString());

		assertEquals(Outcome.NOT_FOUND, result.outcome());
		assertNull(result.contribution());
		assertTrue(result.outcome().isWarning());
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE)
			.startsWith("Zu Deinen Angaben wurde keine Zahlung gefunden."));
	}

	@Test
	void testAmbiguous() {
		String tx1 = contribution(SENDER, DAY, 500, null);
		String tx2 = contribution(SENDER, DAY, 700, null);

		Result result = assign(SENDER, DAY.toString());

		assertEquals(Outcome.AMBIGUOUS, result.outcome());
		assertNull(userOf(tx1));
		assertNull(userOf(tx2));
		assertEquals(0, credit("contrib-user"));
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE).contains("Bitte melde Dich bei uns"));
	}

	@Test
	void testAlreadyOwn() {
		contribution(SENDER, DAY, 2000, _userId);

		Result result = assign(SENDER, DAY.toString());

		assertEquals(Outcome.ALREADY_OWN, result.outcome());
		assertFalse(result.outcome().isWarning());
		assertEquals("Deine am 27.03.2026 überwiesene Spende in Höhe von 20,00\u00A0€ ist Deinem Konto bereits zugeordnet.",
			AssignContributionServlet.message(Locale.GERMAN, result, ZONE));
	}

	@Test
	void testAlreadyOtherLooksLikeNotFound() {
		String tx = contribution(SENDER, DAY, 2000, _otherId);

		Result result = assign(SENDER, DAY.toString());

		assertEquals(Outcome.NOT_FOUND, result.outcome());
		assertNull(result.contribution());
		assertEquals(Long.valueOf(_otherId), userOf(tx));
		assertEquals(0, credit("contrib-user"));
	}

	@Test
	void testOtherOnExactDayIgnoredForTolerance() {
		// The payment of another user on the exact day must not change the result: the result is the
		// same as if it did not exist.
		contribution(SENDER, DAY, 2000, _otherId);
		String near = contribution(SENDER, DAY.plusDays(2), 300, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(near));
	}

	@Test
	void testFiveDaysBefore() {
		String tx = contribution(SENDER, DAY.minusDays(5), 500, null);

		Result result = assign(SENDER, DAY.toString());
		assertEquals(Outcome.ASSIGNED, result.outcome());
		assertEquals(Long.valueOf(_userId), userOf(tx));

		// The message names the date of the payment found, not the date entered.
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE).contains("22.03.2026"));
	}

	@Test
	void testFiveDaysAfter() {
		String tx = contribution(SENDER, DAY.plusDays(5), 500, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(tx));
	}

	@Test
	void testSixDaysOff() {
		String before = contribution(SENDER, DAY.minusDays(6), 500, null);
		String after = contribution(SENDER, DAY.plusDays(6), 500, null);

		assertEquals(Outcome.NOT_FOUND, assign(SENDER, DAY.toString()).outcome());
		assertNull(userOf(before));
		assertNull(userOf(after));
	}

	@Test
	void testExactMatchWinsOverTolerance() {
		String exact = contribution(SENDER, DAY, 500, null);
		String near = contribution(SENDER, DAY.minusDays(1), 700, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(exact));
		assertNull(userOf(near));
		assertEquals(500, credit("contrib-user"));
	}

	@Test
	void testTwoInToleranceOneAssignedToOther() {
		contribution(SENDER, DAY.minusDays(3), 500, _otherId);
		String free = contribution(SENDER, DAY.plusDays(2), 700, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(free));
		assertEquals(700, credit("contrib-user"));
	}

	@Test
	void testTwoInToleranceOneAssignedToOwn() {
		contribution(SENDER, DAY.minusDays(3), 500, _userId);
		String free = contribution(SENDER, DAY.plusDays(2), 700, null);

		assertEquals(Outcome.ASSIGNED, assign(SENDER, DAY.toString()).outcome());
		assertEquals(Long.valueOf(_userId), userOf(free));
	}

	@Test
	void testTwoUnassignedInToleranceAmbiguous() {
		String tx1 = contribution(SENDER, DAY.minusDays(3), 500, null);
		String tx2 = contribution(SENDER, DAY.plusDays(2), 700, null);

		assertEquals(Outcome.AMBIGUOUS, assign(SENDER, DAY.toString()).outcome());
		assertNull(userOf(tx1));
		assertNull(userOf(tx2));
	}

	@Test
	void testOwnInToleranceAlreadyOwn() {
		contribution(SENDER, DAY.plusDays(4), 500, _userId);

		assertEquals(Outcome.ALREADY_OWN, assign(SENDER, DAY.toString()).outcome());
	}

	@Test
	void testMissingName() {
		contribution(SENDER, DAY, 500, null);

		assertEquals(Outcome.MISSING_NAME, assign(null, DAY.toString()).outcome());
		Result result = assign("   ", DAY.toString());
		assertEquals(Outcome.MISSING_NAME, result.outcome());
		assertTrue(result.outcome().isWarning());
		assertEquals("Bitte gib den Namen des Kontoinhabers so an, wie er auf dem Kontoauszug steht.",
			AssignContributionServlet.message(Locale.GERMAN, result, ZONE));
		assertEquals(0, credit("contrib-user"));
	}

	@Test
	void testMissingDate() {
		contribution(SENDER, DAY, 500, null);

		assertEquals(Outcome.MISSING_DATE, assign(SENDER, null).outcome());
		Result result = assign(SENDER, "");
		assertEquals(Outcome.MISSING_DATE, result.outcome());
		assertEquals("Bitte gib das Datum der Überweisung an.",
			AssignContributionServlet.message(Locale.GERMAN, result, ZONE));
	}

	@Test
	void testMissingNameAndDate() {
		Result result = assign("", " ");
		assertEquals(Outcome.MISSING_NAME_AND_DATE, result.outcome());
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE).contains("Datum der Überweisung"));
	}

	@Test
	void testInvalidDate() {
		contribution(SENDER, DAY, 500, null);

		assertEquals(Outcome.INVALID_DATE, assign(SENDER, "27.03.2026").outcome());
		assertEquals(Outcome.INVALID_DATE, assign(SENDER, "2026-02-30").outcome());
		Result result = assign(SENDER, "gestern");
		assertEquals(Outcome.INVALID_DATE, result.outcome());
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE).startsWith("Das Datum ist ungültig."));
		assertEquals(0, credit("contrib-user"));
	}

	@Test
	void testEmailAsName() {
		contribution("erika@example.com", DAY, 500, null);

		Result result = assign("erika@example.com", DAY.toString());

		assertEquals(Outcome.EMAIL_AS_NAME, result.outcome());
		assertTrue(AssignContributionServlet.message(Locale.GERMAN, result, ZONE).contains("nicht Deine E-Mail-Adresse"));
		assertEquals(0, credit("contrib-user"));
	}

	private Result assign(String name, String date) {
		try (SqlSession tx = _db.openSession()) {
			Result result = AssignContributionServlet.assignContribution(tx.getMapper(Users.class), _userId, name, date, ZONE);
			if (result.outcome() == Outcome.ASSIGNED) {
				tx.commit();
			}
			return result;
		}
	}

	private String contribution(String sender, LocalDate day, int amount, Long userId) {
		return contribution(sender, day.atStartOfDay(), amount, userId);
	}

	private String contribution(String sender, LocalDateTime received, int amount, Long userId) {
		String tx = "tx-" + (++_tx);
		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			users.insertContribution(Contribution.create()
				.setUserId(userId)
				.setSender(sender)
				.setTx(tx)
				.setAmount(amount)
				.setMessage("Danke")
				.setReceived(received.atZone(ZONE).toInstant().toEpochMilli()));
			session.commit();
		}
		return tx;
	}

	private Long userOf(String tx) {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getContribution(tx).getUserId();
		}
	}

	private int credit(String login) {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getSettingsRaw(login).getCredit();
		}
	}

}
