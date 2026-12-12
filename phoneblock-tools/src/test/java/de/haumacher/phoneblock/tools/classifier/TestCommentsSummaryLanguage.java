/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.tools.classifier;

import static org.junit.jupiter.api.Assertions.*;

import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.Statement;
import java.util.ArrayList;
import java.util.List;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

/**
 * The classifier writes German summaries and only looks for an existing German one (#160).
 */
class TestCommentsSummaryLanguage {

	private static final String URL = "jdbc:h2:mem:classifier-summary;DB_CLOSE_DELAY=-1";

	private Connection _keepAlive;
	private ClassifierDB _db;

	@BeforeEach
	void setUp() throws Exception {
		_keepAlive = DriverManager.getConnection(URL, "sa", "");
		try (Statement statement = _keepAlive.createStatement()) {
			// The parts of the server schema (db-schema.sql) the tested statements use.
			statement.execute("""
				CREATE TABLE COMMENTS (
					ID VARCHAR(64) NOT NULL,
					PHONE CHARACTER VARYING(100) NOT NULL,
					RATING CHARACTER VARYING(15) NOT NULL,
					COMMENT CHARACTER VARYING(8192) NULL,
					CREATED BIGINT NOT NULL,
					UP INTEGER DEFAULT 0 NOT NULL,
					DOWN INTEGER DEFAULT 0 NOT NULL,
					CLASSIFICATION TINYINT DEFAULT 0 NOT NULL,
					CONSTRAINT COMMENTS_PK PRIMARY KEY (ID)
				)""");
			statement.execute("""
				CREATE TABLE WHITELIST (
					PHONE CHARACTER VARYING(100) NOT NULL,
					CONSTRAINT WHITELIST_PK PRIMARY KEY (PHONE)
				)""");
			statement.execute("""
				CREATE TABLE SUMMARY (
					PHONE CHARACTER VARYING(100) NOT NULL,
					COMMENT CHARACTER VARYING(4096) NOT NULL,
					CREATED BIGINT NOT NULL,
					LANG CHARACTER VARYING(8) NOT NULL,
					CONSTRAINT SUMMARY_PK PRIMARY KEY (PHONE, LANG)
				)""");

			// Synthetic numbers, each with one unclassified comment.
			statement.execute("INSERT INTO COMMENTS (ID, PHONE, RATING, COMMENT, CREATED) VALUES ('c1', '030111111', 'G_FRAUD', 'Synthetisch 1', 1)");
			statement.execute("INSERT INTO COMMENTS (ID, PHONE, RATING, COMMENT, CREATED) VALUES ('c2', '030222222', 'G_FRAUD', 'Synthetisch 2', 2)");
			statement.execute("INSERT INTO COMMENTS (ID, PHONE, RATING, COMMENT, CREATED) VALUES ('c3', '030333333', 'G_FRAUD', 'Synthetisch 3', 3)");

			// 030111111 has a German summary, 030222222 only an English one.
			statement.execute("INSERT INTO SUMMARY (PHONE, LANG, COMMENT, CREATED) VALUES ('030111111', 'de', 'Deutsch.', 1)");
			statement.execute("INSERT INTO SUMMARY (PHONE, LANG, COMMENT, CREATED) VALUES ('030222222', 'en-US', 'English.', 1)");
		}

		_db = new ClassifierDB(URL, "sa", "");
	}

	@AfterEach
	void tearDown() throws Exception {
		_db.close();
		try (Statement statement = _keepAlive.createStatement()) {
			statement.execute("DROP ALL OBJECTS");
		}
		_keepAlive.close();
	}

	@Test
	void testOnlyGermanSummaryCounts() {
		try (SqlSession session = _db.openSession()) {
			Comments mapper = session.getMapper(Comments.class);
			assertEquals(1, mapper.hasSummary("030111111"));
			assertEquals(0, mapper.hasSummary("030222222"));
			assertEquals(0, mapper.hasSummary("030333333"));

			assertEquals(List.of("030333333", "030222222"), mapper.candidatePhones(1));
		}
	}

	@Test
	void testUpsertWritesGerman() throws Exception {
		try (SqlSession session = _db.openSession()) {
			Comments mapper = session.getMapper(Comments.class);
			mapper.upsertSummary("030222222", "Neu auf Deutsch.", 10);
			mapper.upsertSummary("030111111", "Ersetzt.", 11);
			session.commit();
		}

		assertEquals(List.of(
			"030111111|de|Ersetzt.",
			"030222222|de|Neu auf Deutsch.",
			"030222222|en-US|English."), summaries());
	}

	private List<String> summaries() throws Exception {
		List<String> result = new ArrayList<>();
		try (Statement statement = _keepAlive.createStatement();
				ResultSet rows = statement.executeQuery("SELECT PHONE, LANG, COMMENT FROM SUMMARY ORDER BY PHONE, LANG")) {
			while (rows.next()) {
				result.add(rows.getString(1) + "|" + rows.getString(2) + "|" + rows.getString(3));
			}
		}
		return result;
	}

}
