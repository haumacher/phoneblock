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
 * Probe for #242: the welcome mails composed over a longer user history.
 */
public class TestWelcomeMailProbe {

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

	/**
	 * Probe: the app first, a Fritz!Box (password login) days later. The general mail stays
	 * suppressed; a second phone gets its own app mail, as before.
	 */
	@Test
	void testAppFirstThenFritzBoxAndSecondPhone() throws Exception {
		createUser("user1");
		AuthToken phone1 = _db.createAPIToken("user1", NOW, APP_UA, "Pixel");
		AuthContext context = _db.checkAuthToken(phone1.getToken(), NOW + 1000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 1000, APP_UA, context.getSettings());

		long days = 3 * 24 * 3600 * 1000L;
		_db.updateLastAccess("user1", NOW + days, FRITZBOX_UA, _db.getSettings("user1"));
		_db.updateLastAccess("user1", NOW + days + 1000, FRITZBOX_UA, _db.getSettings("user1"));

		AuthToken phone2 = _db.createAPIToken("user1", NOW + 2 * days, APP_UA, "Galaxy");
		context = _db.checkAuthToken(phone2.getToken(), NOW + 2 * days + 1000, APP_UA, false);
		_db.updateLastAccess("user1", NOW + 2 * days + 1000, APP_UA, context.getSettings());

		assertEquals(List.of("mobile:user1@example.com:Pixel", "mobile:user1@example.com:Galaxy"), sentMails());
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
