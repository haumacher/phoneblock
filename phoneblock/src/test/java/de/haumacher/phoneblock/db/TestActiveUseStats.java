/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.sql.Connection;
import java.sql.PreparedStatement;
import java.sql.Statement;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Set;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the daily series of active uses on the statistics page.
 */
public class TestActiveUseStats {

	private static final long NOW = 1_800_000_000_000L;
	private static final long DAY = DB.MILLIS_PER_DAY;
	private static final int DAYS = 90;

	/** The first day of the statistics window (UTC epoch day). */
	private static final long FIRST_DAY = NOW / DAY - DAYS;

	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private DB _db;
	private long _userId;
	private int _botCount;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
		_db.createUser("use-stats", "Use Stats", "de", "+49");
		try (SqlSession session = _db.openSession()) {
			_userId = session.getMapper(Users.class).getUserId("use-stats");
		}
	}

	@AfterEach
	public void tearDown() throws Exception {
		_db.shutdown();
		try (Connection connection = _dataSource.getConnection(); Statement statement = connection.createStatement()) {
			statement.execute("SHUTDOWN");
		}
		_scheduler.contextDestroyed(null);
	}

	@Test
	public void testNoData() {
		Object[] history = history();

		@SuppressWarnings("unchecked")
		List<String> labels = (List<String>) history[0];
		assertEquals(DAYS, labels.size());
		// NOW is 2027-01-15, the window ends with the day before.
		assertEquals("17.10.", labels.get(0));
		assertEquals("14.01.", labels.get(DAYS - 1));
		assertEquals(Map.of(), perAgent(history));
		assertEquals(series(), answerbots(history));
	}

	@Test
	public void testSilentWithinWindow() {
		addToken("SpamBlocker/1.0", windowDay(-100), windowDay(40), false);

		// Drops out 30 days after its last contact.
		assertEquals(Map.of("SpamBlocker", series(range(0, 69, 1))), perAgent(history()));
	}

	@Test
	public void testSilentShortlyBeforeWindow() {
		// Last contact 29 days before the window: still active on its first day.
		addToken("SpamBlocker/1.0", windowDay(-100), windowDay(-29), false);
		// Last contact 30 days before the window: not active on any day.
		addToken("PhoneBlockMobile/1.0", windowDay(-100), windowDay(-30), false);

		assertEquals(Map.of("SpamBlocker", series(range(0, 0, 1))), perAgent(history()));
	}

	@Test
	public void testLinkedWithinWindow() {
		addToken("SpamBlocker/1.0", windowDay(20), NOW, false);
		addToken("SpamBlocker/1.1", windowDay(30), windowDay(35), false);
		// Linked today: after the window.
		addToken("SpamBlocker/1.0", NOW - 1000, NOW, false);

		assertEquals(Map.of("SpamBlocker", series(range(20, DAYS - 1, 1), range(30, 64, 1))),
			perAgent(history()));
	}

	@Test
	public void testLinkedButNeverUsed() {
		addToken("SpamBlocker/1.0", windowDay(10), 0, false);
		addToken("FRITZOS_CardDAV_Client/7.57", windowDay(-10), 0, false);
		// Implicit tokens are login sessions, not uses.
		addToken("Mozilla/5.0", windowDay(10), NOW, true);

		assertEquals(Map.of(), perAgent(history()));
	}

	@Test
	public void testDaysWithoutChanges() {
		addToken("FRITZOS_CardDAV_Client/7.57", windowDay(-200), NOW, false);
		addToken("FRITZOS_CardDAV_Client/8.00", windowDay(-100), windowDay(DAYS - 1), false);

		assertEquals(Map.of("FRITZOS_CardDAV_Client", series(range(0, DAYS - 1, 2))), perAgent(history()));
	}

	@Test
	public void testKnownAgentsByLastDay() {
		// Many uses in the past, none on the last day.
		for (int n = 0; n < 3; n++) {
			addToken("Old/1.0", windowDay(-100), windowDay(10), false);
		}
		addToken("A/1.0", windowDay(-100), NOW, false);
		addToken("B/1.0", windowDay(-100), NOW, false);
		addToken("C/1.0", windowDay(-100), NOW, false);
		addToken("D/1.0", windowDay(80), NOW, false);
		addToken("E/1.0", windowDay(-100), NOW, false);
		addToken("E/1.0", windowDay(-100), NOW, false);

		Map<String, List<Integer>> perAgent = perAgent(history("Old", "A", "B", "C", "D", "E"));
		assertEquals(List.of("E", "A", "B", "C", "D", "Old"), List.copyOf(perAgent.keySet()));
		assertEquals(series(range(0, 39, 3)), perAgent.get("Old"));
		assertEquals(series(range(80, DAYS - 1, 1)), perAgent.get("D"));
	}

	@Test
	public void testUnknownAgentsLeftOut() {
		addToken("SpamBlocker/1.0", windowDay(-100), NOW, false);
		for (int n = 0; n < 3; n++) {
			addToken("Mozilla/5.0", windowDay(-100), NOW, false);
		}
		addToken("", windowDay(-100), NOW, false);
		addToken("PhoneBlock-Dongle/1.0", windowDay(-100), NOW, false);

		assertEquals(Map.of("SpamBlocker", series(range(0, DAYS - 1, 1))), perAgent(history("SpamBlocker")));
	}

	@Test
	public void testKnownAgentWithoutActiveUseLeftOut() {
		addToken("SpamBlocker/1.0", windowDay(-100), NOW, false);
		// Silent long before the window.
		addToken("PhoneBlockMobile/1.0", windowDay(-100), windowDay(-40), false);
		addToken("PhoneBlock-Dongle/1.0", windowDay(-100), windowDay(-40), false);

		assertEquals(Map.of("SpamBlocker", series(range(0, DAYS - 1, 1))),
			perAgent(history("SpamBlocker", "PhoneBlockMobile", "PhoneBlock-Dongle", "kallm")));
	}

	@Test
	public void testAnswerbots() throws Exception {
		// Active since before the window, the registration flag does not matter.
		addAnswerbot(windowDay(-100), NOW, false);
		// Silent within the window.
		addAnswerbot(windowDay(-100), windowDay(50), true);
		// Created within the window.
		addAnswerbot(windowDay(60), NOW, true);
		// Never registered successfully.
		addAnswerbot(windowDay(10), 0, true);
		// Silent long before the window.
		addAnswerbot(windowDay(-100), windowDay(-40), true);

		assertEquals(series(range(0, DAYS - 1, 1), range(0, 79, 1), range(60, DAYS - 1, 1)),
			answerbots(history()));
	}

	private Object[] history() {
		return history("SpamBlocker", "PhoneBlockMobile", "FRITZOS_CardDAV_Client");
	}

	private Object[] history(String... knownAgents) {
		return _db.getActiveInstallationsHistory(DAYS, NOW, Set.of(knownAgents));
	}

	@SuppressWarnings("unchecked")
	private static Map<String, List<Integer>> perAgent(Object[] history) {
		return (Map<String, List<Integer>>) history[1];
	}

	@SuppressWarnings("unchecked")
	private static List<Integer> answerbots(Object[] history) {
		return (List<Integer>) history[2];
	}

	/** Noon of the given day of the window, negative values are days before the window. */
	private static long windowDay(int day) {
		return (FIRST_DAY + day) * DAY + DAY / 2;
	}

	private static int[] range(int from, int to, int value) {
		return new int[] { from, to, value };
	}

	/** A daily series with the sum of the given ranges (first day, last day inclusive, value). */
	private static List<Integer> series(int[]... ranges) {
		int[] result = new int[DAYS];
		for (int[] range : ranges) {
			for (int i = range[0]; i <= range[1]; i++) {
				result[i] += range[2];
			}
		}
		return Arrays.stream(result).boxed().toList();
	}

	private void addToken(String agent, long created, long lastAccess, boolean implicit) {
		AuthToken token = AuthToken.create().setUserId(_userId).setLabel("test").setCreated(created)
			.setPwHash(new byte[] { 1 }).setUserAgent(agent).setLastAccess(lastAccess).setImplicit(implicit);
		try (SqlSession session = _db.openSession()) {
			session.getMapper(Users.class).createAuthToken(token);
			session.commit();
		}
	}

	private void addAnswerbot(long created, long lastSuccess, boolean registered) throws Exception {
		try (Connection connection = _dataSource.getConnection();
				PreparedStatement statement = connection.prepareStatement(
					"INSERT INTO ANSWERBOT_SIP (USERNAME, PASSWD, USERID, CREATED, LAST_SUCCESS, REGISTERED) "
						+ "VALUES (?, 'secret', ?, ?, ?, ?)")) {
			statement.setString(1, "bot-" + (++_botCount));
			statement.setLong(2, _userId);
			statement.setLong(3, created);
			statement.setLong(4, lastSuccess);
			statement.setBoolean(5, registered);
			statement.executeUpdate();
		}
	}
}
