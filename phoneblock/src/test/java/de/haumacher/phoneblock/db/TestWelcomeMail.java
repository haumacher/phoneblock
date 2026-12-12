/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;

import java.security.SecureRandom;
import java.sql.Connection;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.stream.Collectors;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.app.AuthContext;
import de.haumacher.phoneblock.db.config.DBConfig;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.mail.DummyMailService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test for the welcome mails sent by {@link DB} (issue #242: a new user setting up the mobile app
 * received both the mobile and the general welcome mail).
 */
public class TestWelcomeMail {

	private static final String FRITZBOX_UA = "FRITZOS_CardDAV_Client/1.0";
	private static final String APP_UA = "PhoneBlockMobile/1.0";

	/** Base time, far enough from 0 that the token rate limit never applies. */
	private static final long NOW = 1_800_000_000_000L;

	private DB _db;
	private OrderedScheduler _scheduler;
	private DataSource _dataSource;
	private RecordingMailService _mails;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new OrderedScheduler();
		_scheduler.contextInitialized(null);

		_mails = new RecordingMailService();
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(new SecureRandom(), DBConfig.create().setSendWelcomeMails(true), _dataSource,
			IndexUpdateService.NONE, _scheduler, _mails);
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
	void testNewUserSetsUpApp() throws Exception {
		createUser("user1");
		AuthToken token = _db.createAPIToken("user1", NOW, APP_UA, "Pixel");

		// The app authenticates with its token and then fetches the blocklist.
		AuthContext context = _db.checkAuthToken(token.getToken(), NOW + 1000, APP_UA, false);
		assertNotNull(context);
		_db.updateLastAccess("user1", NOW + 1000, APP_UA, context.getSettings());

		// Further accesses send nothing.
		context = _db.checkAuthToken(token.getToken(), NOW + 2000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 2000, APP_UA, context.getSettings());

		assertEquals(List.of("mobile:user1@example.com:Pixel"), sentMails());
	}

	@Test
	void testNewUserSyncsFritzBoxOnly() throws Exception {
		createUser("user1");

		_db.updateLastAccess("user1", NOW + 1000, FRITZBOX_UA, _db.getSettings("user1"));
		_db.updateLastAccess("user1", NOW + 2000, FRITZBOX_UA, _db.getSettings("user1"));

		assertEquals(List.of("welcome:user1@example.com"), sentMails());
	}

	@Test
	void testExistingUserAddsApp() throws Exception {
		createUser("user1");

		// Existing Fritz!Box user, already welcomed.
		_db.updateLastAccess("user1", NOW + 1000, FRITZBOX_UA, _db.getSettings("user1"));

		// Later sets up the app.
		AuthToken token = _db.createAPIToken("user1", NOW + 2000, APP_UA, "Pixel");
		AuthContext context = _db.checkAuthToken(token.getToken(), NOW + 3000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 3000, APP_UA, context.getSettings());

		assertEquals(List.of("welcome:user1@example.com", "mobile:user1@example.com:Pixel"), sentMails());
	}

	@Test
	void testExistingUserNotWelcomedAddsApp() throws Exception {
		createUser("user1");

		// A user that has accessed the blocklist before, but was never marked (e.g. welcome
		// mails were disabled at that time).
		try (SqlSession session = _db.openSession()) {
			session.getMapper(Users.class).setLastAccess("user1", NOW, FRITZBOX_UA);
			session.commit();
		}

		AuthToken token = _db.createAPIToken("user1", NOW + 2000, APP_UA, "Pixel");
		AuthContext context = _db.checkAuthToken(token.getToken(), NOW + 3000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 3000, APP_UA, context.getSettings());

		assertEquals(List.of("mobile:user1@example.com:Pixel"), sentMails());
	}

	@Test
	void testNotifiedUserGetsWelcomeAgain() throws Exception {
		createUser("user1");
		_db.updateLastAccess("user1", NOW + 1000, FRITZBOX_UA, _db.getSettings("user1"));

		// The user got a help mail, because the blocklist was not updated for some days.
		markNotified("user1");

		// When access works again, the welcome mail is the feedback (once).
		_db.updateLastAccess("user1", NOW + 2000, FRITZBOX_UA, _db.getSettings("user1"));
		_db.updateLastAccess("user1", NOW + 3000, FRITZBOX_UA, _db.getSettings("user1"));

		assertEquals(List.of("welcome:user1@example.com", "welcome:user1@example.com"), sentMails());
	}

	@Test
	void testNotifiedUserAddsApp() throws Exception {
		createUser("user1");
		_db.updateLastAccess("user1", NOW + 1000, FRITZBOX_UA, _db.getSettings("user1"));
		markNotified("user1");

		// The mobile welcome mail is the feedback, no additional general welcome mail.
		AuthToken token = _db.createAPIToken("user1", NOW + 2000, APP_UA, "Pixel");
		AuthContext context = _db.checkAuthToken(token.getToken(), NOW + 3000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 3000, APP_UA, context.getSettings());

		assertEquals(List.of("welcome:user1@example.com", "mobile:user1@example.com:Pixel"), sentMails());
	}

	@Test
	void testConcurrentFirstAccessSendsOneMail() throws Exception {
		createUser("user1");
		UserSettings settings = _db.getSettings("user1");

		int threads = 8;
		ExecutorService pool = Executors.newFixedThreadPool(threads);
		try {
			CountDownLatch start = new CountDownLatch(1);
			List<Future<?>> results = new ArrayList<>();
			for (int n = 0; n < threads; n++) {
				long time = NOW + 1000 + n;
				results.add(pool.submit(() -> {
					start.await();
					_db.updateLastAccess("user1", time, FRITZBOX_UA, settings);
					return null;
				}));
			}
			start.countDown();
			for (Future<?> result : results) {
				result.get(30, TimeUnit.SECONDS);
			}
		} finally {
			pool.shutdownNow();
		}

		assertEquals(List.of("welcome:user1@example.com"), sentMails());
	}

	@Test
	void testClaimWelcome() {
		createUser("user1");

		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			assertEquals(1, users.claimWelcome("user1"));
			assertEquals(0, users.claimWelcome("user1"));

			users.markNotified(users.getUserId("user1").longValue());
			assertEquals(1, users.claimWelcome("user1"));
			assertEquals(0, users.claimWelcome("user1"));
			session.commit();
		}
	}

	@Test
	void testGetUsersWithoutWelcome() {
		createUser("user1");
		createUser("user2");
		createUser("user3");

		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			users.setLastAccess("user1", NOW, FRITZBOX_UA);
			users.setLastAccess("user2", NOW, FRITZBOX_UA);
			users.markWelcome(users.getUserId("user2").longValue());
			// user3 never accessed the blocklist.
			session.commit();

			List<DBUserSettings> result = users.getUsersWithoutWelcome(0, NOW - 1);
			assertEquals(List.of("user1"), result.stream().map(u -> u.getLogin()).collect(Collectors.toList()));
			assertEquals("User user1", result.get(0).getDisplayName());
			assertEquals("user1@example.com", result.get(0).getEmail());
		}
	}

	private void createUser(String login) {
		_db.createUser(login, "User " + login, "de", "+49");
		try {
			_db.setEmail(login, login + "@example.com");
		} catch (Exception ex) {
			throw new AssertionError(ex);
		}
	}

	private void markNotified(String login) {
		try (SqlSession session = _db.openSession()) {
			Users users = session.getMapper(Users.class);
			users.markNotified(users.getUserId(login).longValue());
			session.commit();
		}
	}

	/**
	 * The mails sent so far, after all pending mail jobs have run.
	 */
	private List<String> sentMails() throws Exception {
		_scheduler.drain();
		return _mails.sent();
	}

	/**
	 * {@link SchedulerService} running submitted jobs one after another, so that a test can wait
	 * for all jobs submitted so far.
	 */
	private static class OrderedScheduler extends SchedulerService {
		private final ExecutorService _ordered = Executors.newSingleThreadExecutor();

		@Override
		public ExecutorService executor() {
			return _ordered;
		}

		void drain() throws Exception {
			_ordered.submit(() -> null).get(30, TimeUnit.SECONDS);
		}

		@Override
		public void contextDestroyed(jakarta.servlet.ServletContextEvent sce) {
			_ordered.shutdownNow();
			super.contextDestroyed(sce);
		}
	}

	private static class RecordingMailService extends DummyMailService {
		private final List<String> _sent = Collections.synchronizedList(new ArrayList<>());

		@Override
		public void sendWelcomeMail(UserSettings userSettings) {
			_sent.add("welcome:" + userSettings.getEmail());
		}

		@Override
		public void sendMobileWelcomeMail(UserSettings userSettings, String deviceLabel) {
			_sent.add("mobile:" + userSettings.getEmail() + ":" + deviceLabel);
		}

		List<String> sent() {
			synchronized (_sent) {
				return new ArrayList<>(_sent);
			}
		}
	}
}
