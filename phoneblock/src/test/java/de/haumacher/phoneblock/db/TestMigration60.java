/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.sql.Connection;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.List;

import org.apache.ibatis.jdbc.ScriptRunner;
import org.h2.jdbcx.JdbcDataSource;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import de.haumacher.phoneblock.db.config.DBConfig;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.diag.NotificationService;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.mail.DummyMailService;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the migration of the recorded cases to version 60, starting from the schema of version 59.
 */
public class TestMigration60 {

	private static final long DAY = 86_400_000L;
	private static final long SENT = System.currentTimeMillis() - DAY;

	/** The migrations that built the diagnostics tables up to version 59. */
	private static final int[] DIAG_MIGRATIONS = {46, 47, 49, 50, 51, 52, 58, 59};

	/** All checks whose mails are off by default. */
	private static final List<String> CHECKS = List.of("dongle-exposed", "dongle-rejected", "dongle-silent", "address-book");

	private static final String DEVICE = "aaaaaaaa-1111-1111-1111-11111111111";

	@TempDir
	Path _dir;

	private SchedulerService _scheduler;
	private JdbcDataSource _dataSource;

	@BeforeEach
	void setUp() {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
	}

	@AfterEach
	void tearDown() {
		_scheduler.contextDestroyed(null);
	}

	/** A database created with version 59. */
	@Test
	void testCreatedSchema() throws Exception {
		open("created");
		run("db-schema-59.sql");
		checkMigration();
	}

	/** A database whose diagnostics tables come from the migration scripts. */
	@Test
	void testMigratedSchema() throws Exception {
		open("migrated");
		run("db-schema-59.sql");
		for (String table : strings("SELECT TABLE_NAME FROM INFORMATION_SCHEMA.TABLES WHERE TABLE_NAME LIKE 'DIAG%'")) {
			execute("DROP TABLE " + table);
		}
		execute("DELETE FROM PROPERTIES WHERE NAME LIKE 'diag.%'");
		for (int version : DIAG_MIGRATIONS) {
			run("db-migration-" + version + ".sql");
		}
		checkMigration();
	}

	private void checkMigration() throws Exception {
		execute("INSERT INTO USERS (LOGIN, PWHASH, DISPLAYNAME, EMAIL, NOTIFIED) VALUES ('user-1', X'00', 'User', 'user-1@example.com', TRUE)");
		execute("UPDATE USERS SET LASTACCESS = " + (SENT - 10 * DAY));
		// Disabled by the version before, the user has got the mail.
		execute("INSERT INTO ANSWERBOT_SIP (USERNAME, PASSWD, USERID) SELECT 'bot', 'x', ID FROM USERS");
		// Each rule with a mail sent, a closed case, a recorded case and one waiting for its mail.
		int rules = Integer.parseInt(strings("SELECT COUNT(*) FROM DIAG_RULE").get(0));
		assertEquals(5, rules);
		for (int rule = 1; rule <= rules; rule++) {
			notification(rule, DEVICE + rule, "SENT", false, SENT);
			notification(rule, "closed-" + rule, "CLEARED", false, SENT);
			notification(rule, "never-sent-" + rule, "CLEARED", false, null);
			notification(rule, "waiting-" + rule, "PENDING", false, null);
			notification(rule, "recorded-" + rule, "PENDING", true, null);
			notification(rule, "recorded-closed-" + rule, "CLEARED", true, SENT);
			execute("INSERT INTO TOKENS (USERID, CREATED, LASTACCESS, USERAGENT, PWHASH) SELECT ID, 1, " + (SENT - 20 * DAY)
				+ ", 'PhoneBlock-Dongle/2.0.3 (" + DEVICE + rule + ")', X'0" + rule + "' FROM USERS");
		}

		List<String> mails = new ArrayList<>();
		DB db = new DB(new java.security.SecureRandom(), DBConfig.create(), _dataSource,
			IndexUpdateService.NONE, _scheduler, null);
		try {
			assertEquals(List.of("60"), strings("SELECT VAL FROM PROPERTIES WHERE NAME = 'db.version'"));
			assertEquals(List.of(), strings("SELECT VAL FROM PROPERTIES WHERE NAME = 'diag.mail.enabled'"));
			assertEquals(true, db.getSettings("user-1").isMailNotifications());
			assertEquals(List.of(
				"closed-1 dongle-rejected CLEARED", "closed-4 dongle-exposed CLEARED", "closed-5 dongle-silent CLEARED",
				DEVICE + "1 dongle-rejected SENT", DEVICE + "4 dongle-exposed SENT", DEVICE + "5 dongle-silent SENT")
					.stream().sorted().toList(),
				strings("SELECT ORIGIN_ID || ' ' || CHECK_NAME || ' ' || STATE FROM DIAG_NOTIFICATION").stream().sorted().toList());

			// The structure is that of a new database.
			List<String> migrated = structure();
			JdbcDataSource old = _dataSource;
			open("new");
			run("db-schema.sql");
			assertEquals(String.join("\n", structure()), String.join("\n", migrated));
			execute("SHUTDOWN");
			_dataSource = old;

			// Nobody is told again: not about the silent dongle with a mail, the address book or the answerbot.
			execute("DELETE FROM TOKENS WHERE USERAGENT NOT LIKE '%" + DEVICE + "5)'");
			CHECKS.forEach(check -> System.setProperty("diagnostics.mails." + check, "true"));
			NotificationService service = new NotificationService(() -> db, () -> new DummyMailService() {
				@Override
				public boolean sendNotificationMail(UserSettings user, String subject, String html) {
					mails.add(subject);
					return true;
				}
			});
			service.contextInitialized(null);
			service.runDaily();
			assertEquals(List.of(), mails);
			assertEquals(List.of("SENT"), strings("SELECT STATE FROM DIAG_NOTIFICATION WHERE CHECK_NAME = 'dongle-silent' AND ORIGIN_ID LIKE 'aaaa%'"));

			execute("DELETE FROM DIAG_NOTIFICATION");
			service.runDaily();
			assertEquals(1, mails.size(), "without the case it is sent");
			service.contextDestroyed(null);
		} finally {
			CHECKS.forEach(check -> System.clearProperty("diagnostics.mails." + check));
			db.shutdown();
			execute("SHUTDOWN");
		}
	}

	private void notification(int rule, String origin, String state, boolean dryRun, Long sentAt) throws SQLException {
		execute("INSERT INTO DIAG_NOTIFICATION (SOURCE, ORIGIN_ID, USER_ID, RULE_ID, STATE, DRY_RUN, SENT_AT) VALUES ('DONGLE', '"
			+ origin + "', 'user-1', " + rule + ", '" + state + "', " + dryRun + ", " + sentAt + ")");
	}

	/** Columns, constraints and indexes of all tables. */
	private List<String> structure() throws SQLException {
		List<String> result = new ArrayList<>();
		result.addAll(strings("SELECT TABLE_NAME || '.' || COLUMN_NAME || ' ' || ORDINAL_POSITION || ' ' || DATA_TYPE || ' '"
			+ " || COALESCE(CHARACTER_MAXIMUM_LENGTH, 0) || ' ' || IS_NULLABLE || ' ' || COALESCE(COLUMN_DEFAULT, '-')"
			+ " FROM INFORMATION_SCHEMA.COLUMNS WHERE TABLE_SCHEMA = 'PUBLIC' ORDER BY TABLE_NAME, ORDINAL_POSITION"));
		result.addAll(strings("SELECT TABLE_NAME || ' ' || CONSTRAINT_TYPE || ' ' || COUNT(*) FROM INFORMATION_SCHEMA.TABLE_CONSTRAINTS"
			+ " WHERE TABLE_SCHEMA = 'PUBLIC' GROUP BY TABLE_NAME, CONSTRAINT_TYPE ORDER BY TABLE_NAME, CONSTRAINT_TYPE"));
		result.addAll(strings("SELECT TABLE_NAME || ' ' || INDEX_NAME || ' ' || COLUMN_NAME || ' ' || ORDINAL_POSITION"
			+ " FROM INFORMATION_SCHEMA.INDEX_COLUMNS WHERE INDEX_NAME LIKE '%\\_IDX' ORDER BY TABLE_NAME, INDEX_NAME, ORDINAL_POSITION"));
		return result;
	}

	private void open(String name) {
		_dataSource = new JdbcDataSource();
		_dataSource.setUrl("jdbc:h2:" + _dir.resolve(name).toAbsolutePath() + ";DB_CLOSE_DELAY=-1");
		_dataSource.setUser("foo");
		_dataSource.setPassword("bar");
	}

	private void run(String script) throws Exception {
		try (Connection c = _dataSource.getConnection();
				InputStreamReader in = new InputStreamReader(DB.class.getResourceAsStream(script), StandardCharsets.UTF_8)) {
			ScriptRunner runner = new ScriptRunner(c);
			runner.setAutoCommit(true);
			runner.setStopOnError(true);
			runner.setLogWriter(null);
			runner.runScript(in);
		}
	}

	private void execute(String sql) throws SQLException {
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement()) {
			s.execute(sql);
		}
	}

	private List<String> strings(String sql) throws SQLException {
		List<String> result = new ArrayList<>();
		try (Connection c = _dataSource.getConnection(); Statement s = c.createStatement(); ResultSet rs = s.executeQuery(sql)) {
			while (rs.next()) {
				result.add(rs.getString(1));
			}
		}
		return result;
	}
}
