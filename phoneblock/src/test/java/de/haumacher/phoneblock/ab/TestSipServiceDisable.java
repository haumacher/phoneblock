/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.ab;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.lang.reflect.Field;
import java.sql.Connection;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

import javax.sql.DataSource;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.mjsip.sip.address.SipURI;
import org.mjsip.sip.provider.SipConfig;
import org.mjsip.sip.provider.SipProvider;

import de.haumacher.phoneblock.answerbot.CustomerConfig;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBAnswerBotSip;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests which answerbots {@link SipService} records as disabled by the server when their
 * registration fails.
 */
public class TestSipServiceDisable {

	private static final long DAY = 86_400_000L;

	private static final String BOT = "bot";

	private SchedulerService _scheduler;
	private DataSource _dataSource;
	private DB _db;
	private SipProvider _provider;
	private SipService _service;

	@BeforeEach
	void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_dataSource = TestDB.createTestDataSource();
		_db = new DB(_dataSource, _scheduler);
		_db.createUser("user", "User", "de", "+49");
		execute("INSERT INTO ANSWERBOT_SIP (USERNAME, PASSWD, USERID, ENABLED, HOST, PREFER_V4) SELECT '" + BOT
			+ "', 'secret', ID, TRUE, '::1', FALSE FROM USERS");

		SipConfig config = new SipConfig();
		config.setHostPort(0);
		config.setViaAddrIPv4("127.0.0.1");
		config.normalize();
		_provider = new SipProvider(config, _scheduler);

		_service = new SipService(_scheduler, new DBService(null, null, null, null) {
			@Override
			public DB db() {
				return _db;
			}
		});
		Field settings = SipService.class.getDeclaredField("_config");
		settings.setAccessible(true);
		settings.set(_service, new SipServiceConfig());
	}

	@AfterEach
	void tearDown() throws Exception {
		_provider.halt();
		_db.shutdown();
		execute("SHUTDOWN");
		_scheduler.contextDestroyed(null);
	}

	/** Worked until four days ago: disabled, with what the mail to the user needs. */
	@Test
	void testWorkedBefore() throws Exception {
		long lastSuccess = System.currentTimeMillis() - 4 * DAY;
		fail(lastSuccess);
		assertEquals("FALSE TRUE " + lastSuccess + " 408 Request Timeout", state());
		assertEquals(1, failedBots());

		// Enabling it again clears that and starts anew: failing at once is no loss of a working answerbot.
		_service.enableAnwserBot(BOT);
		assertEquals("TRUE FALSE 0 -", state());
		assertEquals(0, failedBots());
		fail(load().getLastSuccess());
		assertEquals("FALSE FALSE 0 -", state());
		assertEquals(0, failedBots());
	}

	/** Turned off by the user after the server has disabled it: the user knows. */
	@Test
	void testTurnedOffByUser() throws Exception {
		fail(System.currentTimeMillis() - 4 * DAY);
		_service.disableAnwserBot(BOT);
		assertEquals(0, failedBots());
	}

	@Test
	void testNeverRegistered() throws Exception {
		fail(0);
		assertEquals("FALSE FALSE 0 -", state());
		assertEquals(0, failedBots());
	}

	/** Failing for a short time only disables nothing. */
	@Test
	void testShortFailure() throws Exception {
		long lastSuccess = System.currentTimeMillis() - DAY;
		fail(lastSuccess);
		assertEquals("TRUE FALSE " + lastSuccess + " 408 Request Timeout", state());
	}

	/** Lets the registration of the answerbot fail. */
	private void fail(long lastSuccess) throws Exception {
		execute("UPDATE ANSWERBOT_SIP SET LAST_SUCCESS = " + lastSuccess);
		CustomerConfig customer = new CustomerConfig();
		customer.setSipUser(BOT);
		customer.setPasswd("secret");
		customer.setRealm("fritz.box");
		customer.setRegistrar(new SipURI("fritz.box"));
		customer.setRoute(new SipURI("::1").addLr());
		Registration registration = new Registration(_provider, load(), customer, _service);
		_service.onRegistrationFailure(registration, null, null, "408 Request Timeout");
	}

	private DBAnswerBotSip load() {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getAnswerBotBySipUser(BOT);
		}
	}

	private int failedBots() {
		try (SqlSession session = _db.openSession()) {
			return session.getMapper(Users.class).getFailedAnswerBots().size();
		}
	}

	private String state() throws SQLException {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement(); ResultSet rs = s.executeQuery(
				"SELECT ENABLED || ' ' || DISABLED_BY_SERVER || ' ' || LAST_SUCCESS || ' ' || COALESCE(REGISTER_MSG, '-') FROM ANSWERBOT_SIP")) {
			rs.next();
			return rs.getString(1);
		}
	}

	private void execute(String sql) throws SQLException {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute(sql);
		}
	}
}
