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
public class TestDonglePlatformStats {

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

	@Test
	public void testUserAgentParsing() {
		for (DonglePlatform platform : List.of(DonglePlatform.ESP32, DonglePlatform.ESP32_C3,
				DonglePlatform.ESP32_S3, DonglePlatform.LINUX, DonglePlatform.LINUX_HA,
				DonglePlatform.LINUX_DOCKER)) {
			assertEquals(new DongleAgent(platform, "device-a"),
				DB.parseDongleAgent("PhoneBlock-Dongle/2.0 (" + platform.tag() + ") (device-a)"));
		}
		assertEquals(new DongleAgent(DonglePlatform.OTHER, "device-a"),
			DB.parseDongleAgent("PhoneBlock-Dongle/2.0 (ESP32-P4) (device-a)"));
		assertEquals(new DongleAgent(DonglePlatform.OTHER, "device-a"),
			DB.parseDongleAgent("PhoneBlock-Dongle/2.0 (<b>x</b>) (device-a)"));
		assertEquals(new DongleAgent(DonglePlatform.OTHER, "device-a"),
			DB.parseDongleAgent("PhoneBlock-Dongle/2.0 (Other) (extra) (device-a)"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, "device-a"),
			DB.parseDongleAgent("PhoneBlock-Dongle/1.0 (device-a)"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("PhoneBlock-Dongle/1.0"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent(null));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("garbage (ESP32) (device-a)"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("PhoneBlock-Dongle/1.0 (ESP32) ("));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("PhoneBlock-Dongle/1.0 (ESP32) ()"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("PhoneBlock-Dongle/1.0 ((device-a))"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, null), DB.parseDongleAgent("PhoneBlock-Dongle/1.0 (device-a) garbage"));
		assertEquals(new DongleAgent(DonglePlatform.UNKNOWN, "device-a"),
			DB.parseDongleAgent("PhoneBlock-Dongle/1.0 () (device-a)"));
	}

	@Test
	public void testNoDongles() {
		assertEquals(List.of(), _db.getActiveDonglesByPlatform(DAYS, NOW));
	}

	@Test
	public void testActiveDonglesByPlatform() {
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-a)", NOW - 45 * DAY, false);
		addToken("PhoneBlock-Dongle/2.1 (Linux; HA) (device-a)", NOW - 10 * DAY, false);
		addToken("PhoneBlock-Dongle/2.1 (Linux; Docker) (device-l)", NOW - 10 * DAY, false);
		addToken("PhoneBlock-Dongle/2.1 (Linux; Ingress-Test) (device-m)", NOW - 10 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-C3) (device-b)", NOW - 45 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-S3) (device-c)", NOW - 80 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (Linux) (device-d)", NOW - 120 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-e)", NOW - 30 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (Linux) (device-f)", NOW - 60 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (Zeta) (device-g)", NOW - 90 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (Alpha) (device-h)", NOW - 90 * DAY - 1, false);
		addToken("PhoneBlock-Dongle/2.0 (Alpha) (device-i)", NOW - DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-P4) (device-j)", NOW - 20 * DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (<b>x</b>) (device-k)", NOW - 70 * DAY, false);
		addToken("PhoneBlock-Dongle/1.0 (legacy)", NOW - 80 * DAY, false);
		addToken("PhoneBlock-Dongle/1.0 (legacy)", NOW - 45 * DAY, false);
		addToken("PhoneBlock-Dongle/1.0", NOW - DAY, false);
		addToken("PhoneBlock-Dongle/1.0", NOW - DAY, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (implicit)", NOW - DAY, true);
		addToken("Another-Agent/1.0 (ESP32) (other)", NOW - DAY, false);

		List<DonglePlatformSeries> result = _db.getActiveDonglesByPlatform(DAYS, NOW);

		// Platform -> active dongles on the first and on the last day of the window. A dongle last
		// seen k days ago is active on the first day if k < 120, on the last day if k <= 30.
		Map<DonglePlatform, List<Integer>> firstAndLast = new LinkedHashMap<>();
		for (DonglePlatformSeries platform : result) {
			assertEquals(DAYS, platform.counts().size());
			firstAndLast.put(platform.platform(),
				List.of(platform.counts().get(0), platform.counts().get(DAYS - 1)));
		}
		Map<DonglePlatform, List<Integer>> expected = new LinkedHashMap<>();
		expected.put(DonglePlatform.ESP32, List.of(1, 1));
		expected.put(DonglePlatform.ESP32_C3, List.of(1, 0));
		expected.put(DonglePlatform.ESP32_S3, List.of(1, 0));
		expected.put(DonglePlatform.LINUX, List.of(1, 0));
		expected.put(DonglePlatform.LINUX_HA, List.of(1, 1));
		expected.put(DonglePlatform.LINUX_DOCKER, List.of(1, 1));
		expected.put(DonglePlatform.OTHER, List.of(6, 3));
		expected.put(DonglePlatform.UNKNOWN, List.of(3, 2));
		assertEquals(expected, firstAndLast);

		// Last seen 45 days ago, on window day 45: active up to window day 74.
		assertEquals(series(range(0, 74, 1)), counts(result, DonglePlatform.ESP32_C3));
	}

	@Test
	public void testDongleWithTwoTokensCountsOnce() {
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-a)", windowDay(-200), windowDay(10), false);
		addToken("PhoneBlock-Dongle/2.1 (ESP32) (device-a)", windowDay(5), NOW, false);

		assertEquals(List.of(new DonglePlatformSeries(DonglePlatform.ESP32, series(range(0, DAYS - 1, 1)))),
			_db.getActiveDonglesByPlatform(DAYS, NOW));
	}

	@Test
	public void testDongleLinkedSinceEarliestToken() {
		// The first token went silent long before the window, the device was linked again within it.
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-a)", windowDay(-300), windowDay(-200), false);
		addToken("PhoneBlock-Dongle/2.1 (ESP32) (device-a)", windowDay(50), NOW, false);

		assertEquals(List.of(new DonglePlatformSeries(DonglePlatform.ESP32, series(range(0, DAYS - 1, 1)))),
			_db.getActiveDonglesByPlatform(DAYS, NOW));
	}

	@Test
	public void testDongleWithChangedPlatformCountsForCurrent() {
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-a)", windowDay(-50), windowDay(30), false);
		addToken("PhoneBlock-Dongle/2.1 (Linux; HA) (device-a)", windowDay(31), NOW, false);

		assertEquals(List.of(new DonglePlatformSeries(DonglePlatform.LINUX_HA, series(range(0, DAYS - 1, 1)))),
			_db.getActiveDonglesByPlatform(DAYS, NOW));
	}

	@Test
	public void testDongleWithoutPlatformAndDeviceId() {
		// Device ID without platform: one unknown dongle.
		addToken("PhoneBlock-Dongle/1.0 (device-a)", windowDay(-10), windowDay(20), false);
		addToken("PhoneBlock-Dongle/1.0 (device-a)", windowDay(-5), windowDay(10), false);
		// Without device ID: each token counts.
		addToken("PhoneBlock-Dongle/1.0", windowDay(40), windowDay(60), false);
		addToken("PhoneBlock-Dongle/1.0", windowDay(40), windowDay(60), false);
		// Never used.
		addToken("PhoneBlock-Dongle/1.0", windowDay(40), 0, false);

		assertEquals(List.of(new DonglePlatformSeries(DonglePlatform.UNKNOWN,
			series(range(0, 49, 1), range(40, DAYS - 1, 2)))),
			_db.getActiveDonglesByPlatform(DAYS, NOW));
	}

	@Test
	public void testDongleLineEqualsPlatformTotal() {
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (device-a)", windowDay(-50), windowDay(30), false);
		addToken("PhoneBlock-Dongle/2.1 (Linux; HA) (device-a)", windowDay(31), NOW, false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-C3) (device-b)", windowDay(-100), windowDay(-20), false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-C3) (device-b)", windowDay(20), windowDay(45), false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32-S3) (device-c)", windowDay(70), windowDay(80), false);
		addToken("PhoneBlock-Dongle/1.0", windowDay(10), windowDay(15), false);
		addToken("PhoneBlock-Dongle/1.0 (legacy)", windowDay(-40), windowDay(-25), false);
		addToken("PhoneBlock-Dongle/2.0 (ESP32) (implicit)", windowDay(-40), NOW, true);
		addToken("SpamBlocker/1.0", windowDay(-40), NOW, false);

		List<DonglePlatformSeries> platforms = _db.getActiveDonglesByPlatform(DAYS, NOW);
		int[] total = new int[DAYS];
		for (DonglePlatformSeries platform : platforms) {
			for (int i = 0; i < DAYS; i++) {
				total[i] += platform.counts().get(i);
			}
		}

		@SuppressWarnings("unchecked")
		Map<String, List<Integer>> perAgent = (Map<String, List<Integer>>) _db.getActiveInstallationsHistory(DAYS, NOW,
			Set.of(DB.DONGLE_AGENT))[1];
		assertEquals(Arrays.stream(total).boxed().toList(), perAgent.get(DB.DONGLE_AGENT));
		assertEquals(series(range(0, DAYS - 1, 1), range(0, 74, 1), range(70, DAYS - 1, 1), range(10, 44, 1),
			range(0, 4, 1)),
			perAgent.get(DB.DONGLE_AGENT));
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
