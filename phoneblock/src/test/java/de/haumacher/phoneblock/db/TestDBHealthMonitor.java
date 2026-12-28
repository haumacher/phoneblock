/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.nio.file.Files;
import java.nio.file.Path;
import java.sql.Connection;
import java.sql.SQLException;
import java.sql.Statement;

import org.h2.jdbcx.JdbcDataSource;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

/**
 * Test for the disk space check of {@link DBHealthMonitor}.
 */
class TestDBHealthMonitor {

	private static final long GB = 1L << 30;

	private static final long HOUR = 3_600_000L;

	@Test
	void lowSpaceDependsOnDatabaseSize() {
		assertTrue(DBHealthMonitor.isSpaceLow(3 * GB, 4 * GB));
		assertFalse(DBHealthMonitor.isSpaceLow(5 * GB, 4 * GB));

		// A small database still needs some room.
		assertTrue(DBHealthMonitor.isSpaceLow(GB / 2, 1000));
		assertFalse(DBHealthMonitor.isSpaceLow(2 * GB, 1000));
	}

	@Test
	void reportedOnceAnHourAndAgainAfterRecovery() {
		DBHealthMonitor monitor = new DBHealthMonitor(null, null);
		Path file = Path.of("h2.mv.db");
		long t = 1_800_000_000_000L;

		assertFalse(monitor.checkFreeSpace(file, 5 * GB, 4 * GB, t));
		assertTrue(monitor.checkFreeSpace(file, 3 * GB, 4 * GB, t));
		assertFalse(monitor.checkFreeSpace(file, 3 * GB, 4 * GB, t + HOUR / 2));
		assertTrue(monitor.checkFreeSpace(file, 2 * GB, 4 * GB, t + HOUR));

		assertFalse(monitor.checkFreeSpace(file, 5 * GB, 4 * GB, t + HOUR + 1));
		assertTrue(monitor.checkFreeSpace(file, 3 * GB, 4 * GB, t + HOUR + 2));
	}

	@Test
	void findsDatabaseFile(@TempDir Path dir) throws Exception {
		try (Connection c = connect("jdbc:h2:" + dir.resolve("h2")); Statement s = c.createStatement()) {
			Path file = DBHealthMonitor.databaseFile(s);
			assertEquals(dir.resolve("h2.mv.db").toRealPath(), file.toRealPath());
			assertTrue(Files.size(file) > 0);
		}
		try (Connection c = connect("jdbc:h2:mem:health"); Statement s = c.createStatement()) {
			assertNull(DBHealthMonitor.databaseFile(s));
		}
	}

	private static Connection connect(String url) throws SQLException {
		JdbcDataSource dataSource = new JdbcDataSource();
		dataSource.setUrl(url);
		return dataSource.getConnection();
	}

}
