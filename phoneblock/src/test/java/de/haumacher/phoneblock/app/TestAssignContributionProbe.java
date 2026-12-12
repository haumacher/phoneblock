/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.*;

import java.sql.Connection;
import java.sql.Statement;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.time.format.FormatStyle;
import java.util.List;
import java.util.ResourceBundle;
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
 * Probe for #527: the result message composed with every server language and a
 * payment received late in the evening. Each bundle must yield a text without
 * placeholders, with the amount and the Berlin calendar day of the payment,
 * and the French apostrophes must survive (no MessageFormat).
 */
public class TestAssignContributionProbe {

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
	void testAssignedMessageInEveryLanguage() {
		// Received at 23:30 Berlin time (22:30 UTC, same day):
		// the message must show the Berlin calendar day.
		contribution(SENDER, LocalDateTime.of(DAY, java.time.LocalTime.of(23, 30)), 1500, null);
		Result result = assign(SENDER, DAY.toString());
		assertEquals(Outcome.ASSIGNED, result.outcome());

		String german = AssignContributionServlet.message(Locale.GERMAN, result, ZONE);
		for (String tag : List.of("ar", "da", "de", "el", "en-US", "es", "fr", "it", "nb", "nl", "pl", "sv", "uk", "zh-Hans")) {
			Locale locale = Locale.forLanguageTag(tag);
			String message = AssignContributionServlet.message(locale, result, ZONE);
			assertFalse(message.contains("{"), tag + ": " + message);
			String day = DateTimeFormatter.ofLocalizedDate(FormatStyle.MEDIUM).withLocale(locale).format(DAY);
			assertTrue(message.contains(day), tag + " shows the Berlin day " + day + ": " + message);
			java.text.NumberFormat currency = java.text.NumberFormat.getCurrencyInstance(locale);
			currency.setCurrency(java.util.Currency.getInstance("EUR"));
			assertTrue(message.contains(currency.format(15.0)), tag + " shows the amount: " + message);
			if (!tag.equals("de")) {
				assertNotEquals(german, message, tag + " is translated");
			}
		}

		String raw = ResourceBundle.getBundle("Messages", Locale.FRENCH).getString("contribution.assigned");
		String fr = AssignContributionServlet.message(Locale.FRENCH, result, ZONE);
		assertEquals(raw.chars().filter(c -> c == '\'').count(), fr.chars().filter(c -> c == '\'').count(),
			"apostrophes kept: " + fr);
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
