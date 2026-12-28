/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.sql.Connection;
import java.sql.Statement;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.DB.DongleAgent;
import de.haumacher.phoneblock.db.DB.DonglePlatform;
import de.haumacher.phoneblock.db.DB.DonglePlatformSeries;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests parsing and the daily series of the dongle platform statistics.
 */
public class TestDonglePlatformStatsProbe {

	private static final long NOW = 1_800_000_000_000L;
	private static final long DAY = DB.MILLIS_PER_DAY;
	private static final int DAYS = 90;

	/** The first day of the statistics window (UTC epoch day). */
	private static final long FIRST_DAY = NOW / DAY - DAYS;

	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private DB _db;
	private long _userId;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
		_db.createUser("dongle-stats", "Dongle Stats", "de", "+49");
		try (SqlSession session = _db.openSession()) {
			_userId = session.getMapper(Users.class).getUserId("dongle-stats");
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

	/**
	 * Probe: one dongle (one device ID) linked to two accounts, e.g. after a factory reset and a
	 * new pairing. It counts once, in the platform chart and in the dongle line.
	 */
	@Test
	public void testDeviceAcrossTwoAccountsCountsOnce() {
		addToken("PhoneBlock-Dongle/2.0 (ESP32-C3) (device-a)", windowDay(-30), windowDay(40), false);
		long first = _userId;
		_db.createUser("second", "Second", "de", "+49");
		try (SqlSession session = _db.openSession()) {
			_userId = session.getMapper(Users.class).getUserId("second");
		}
		addToken("PhoneBlock-Dongle/2.1 (ESP32-C3) (device-a)", windowDay(41), NOW, false);
		_userId = first;

		List<DonglePlatformSeries> platforms = _db.getActiveDonglesByPlatform(DAYS, NOW);
		assertEquals(List.of(new DonglePlatformSeries(DonglePlatform.ESP32_C3, series(range(0, DAYS - 1, 1)))),
			platforms);

		@SuppressWarnings("unchecked")
		Map<String, List<Integer>> perAgent = (Map<String, List<Integer>>) _db.getActiveInstallationsHistory(DAYS, NOW,
			Set.of(DB.DONGLE_AGENT))[1];
		assertEquals(series(range(0, DAYS - 1, 1)), perAgent.get(DB.DONGLE_AGENT));
	}

	private static List<Integer> counts(List<DonglePlatformSeries> result, DonglePlatform platform) {
		return result.stream().filter(s -> s.platform() == platform).findFirst().orElseThrow().counts();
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

	private void addToken(String agent, long lastAccess, boolean implicit) {
		addToken(agent, 0, lastAccess, implicit);
	}

	private void addToken(String agent, long created, long lastAccess, boolean implicit) {
		AuthToken token = AuthToken.create().setUserId(_userId).setLabel("test").setCreated(created)
			.setPwHash(new byte[] { 1 }).setUserAgent(agent).setLastAccess(lastAccess).setImplicit(implicit);
		try (SqlSession session = _db.openSession()) {
			session.getMapper(Users.class).createAuthToken(token);
			session.commit();
		}
	}
}
