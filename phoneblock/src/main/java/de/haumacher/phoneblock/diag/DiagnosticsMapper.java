/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.List;

import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Insert;
import org.apache.ibatis.annotations.Options;
import org.apache.ibatis.annotations.Param;
import org.apache.ibatis.annotations.Select;
import org.apache.ibatis.annotations.Update;

/**
 * MyBatis mapper for the diagnostics aggregate tables
 * ({@code DIAG_SIGNATURE}, {@code DIAG_ORIGIN_SIGNATURE}, {@code DIAG_SAMPLE},
 * {@code DIAG_INGEST_CURSOR}).
 *
 * <p>Aggregate rows use the update-then-insert idiom (the mapper has no upsert
 * helper) so counts accumulate; the reader keys everything on the pre-computed
 * {@code sigId}. All writes of one poll run in a single transaction.</p>
 */
public interface DiagnosticsMapper {

	// ---- Ingest cursor ----

	@Select("SELECT SEGMENT_COUNT AS SEGMENTCOUNT, BYTE_OFFSET AS BYTEOFFSET, LAST_LINE_TS AS LASTLINETS "
			+ "FROM DIAG_INGEST_CURSOR WHERE STREAM_ID = #{streamId}")
	IngestCursor getCursor(String streamId);

	@Insert("MERGE INTO DIAG_INGEST_CURSOR (STREAM_ID, SEGMENT_COUNT, BYTE_OFFSET, LAST_LINE_TS, UPDATED) "
			+ "KEY(STREAM_ID) VALUES (#{streamId}, #{segmentCount}, #{byteOffset}, #{lastLineTs}, #{updated})")
	void upsertCursor(@Param("streamId") String streamId, @Param("segmentCount") long segmentCount,
			@Param("byteOffset") long byteOffset, @Param("lastLineTs") long lastLineTs,
			@Param("updated") long updated);

	// ---- Signature aggregate ----

	@Update("UPDATE DIAG_SIGNATURE SET "
			+ "FIRST_SEEN = CASE WHEN #{firstSeen} < FIRST_SEEN THEN #{firstSeen} ELSE FIRST_SEEN END, "
			+ "LAST_SEEN = CASE WHEN #{lastSeen} > LAST_SEEN THEN #{lastSeen} ELSE LAST_SEEN END, "
			+ "TOTAL_EVENTS = TOTAL_EVENTS + #{events}, "
			+ "TAG = #{tag} "
			+ "WHERE SIG_ID = #{sigId}")
	int updateSignature(@Param("sigId") String sigId, @Param("tag") String tag,
			@Param("firstSeen") long firstSeen, @Param("lastSeen") long lastSeen,
			@Param("events") long events);

	@Insert("INSERT INTO DIAG_SIGNATURE (SIG_ID, SOURCE, SIGNATURE, TAG, SAMPLE_MESSAGE, FIRST_SEEN, LAST_SEEN, TOTAL_EVENTS) "
			+ "VALUES (#{sigId}, #{source}, #{signature}, #{tag}, #{sampleMessage}, #{firstSeen}, #{lastSeen}, #{events})")
	void insertSignature(@Param("sigId") String sigId, @Param("source") String source,
			@Param("signature") String signature, @Param("tag") String tag,
			@Param("sampleMessage") String sampleMessage, @Param("firstSeen") long firstSeen,
			@Param("lastSeen") long lastSeen, @Param("events") long events);

	// ---- Per-origin aggregate (drives persistence thresholds) ----

	@Update("UPDATE DIAG_ORIGIN_SIGNATURE SET "
			+ "LAST_SEEN = CASE WHEN #{lastSeen} > LAST_SEEN THEN #{lastSeen} ELSE LAST_SEEN END, "
			+ "EVENT_COUNT = EVENT_COUNT + #{events}, "
			+ "DISTINCT_DAYS = DISTINCT_DAYS + (CASE WHEN #{epochDay} > LAST_DAY THEN 1 ELSE 0 END), "
			+ "LAST_DAY = CASE WHEN #{epochDay} > LAST_DAY THEN #{epochDay} ELSE LAST_DAY END "
			+ "WHERE SIG_ID = #{sigId} AND ORIGIN_ID = #{originId}")
	int updateOriginSignature(@Param("sigId") String sigId, @Param("originId") String originId,
			@Param("lastSeen") long lastSeen, @Param("events") long events,
			@Param("epochDay") int epochDay);

	@Insert("INSERT INTO DIAG_ORIGIN_SIGNATURE "
			+ "(SIG_ID, SOURCE, ORIGIN_ID, USER_ID, FIRST_SEEN, LAST_SEEN, EVENT_COUNT, DISTINCT_DAYS, LAST_DAY) "
			+ "VALUES (#{sigId}, #{source}, #{originId}, #{userId, jdbcType=VARCHAR}, #{firstSeen}, #{lastSeen}, #{events}, 1, #{epochDay})")
	void insertOriginSignature(@Param("sigId") String sigId, @Param("source") String source,
			@Param("originId") String originId, @Param("userId") String userId,
			@Param("firstSeen") long firstSeen, @Param("lastSeen") long lastSeen,
			@Param("events") long events, @Param("epochDay") int epochDay);

	// ---- Bounded raw samples ----

	@Select("SELECT COUNT(*) FROM DIAG_SAMPLE WHERE SIG_ID = #{sigId}")
	int countSamples(String sigId);

	@Insert("INSERT INTO DIAG_SAMPLE "
			+ "(RECEIVED_MS, SOURCE, SIG_ID, ORIGIN_ID, USER_ID, SEVERITY, UPTIME_S, TAG, MESSAGE_SCRUBBED) "
			+ "VALUES (#{receivedMs}, #{source}, #{sigId}, #{originId}, #{userId, jdbcType=VARCHAR}, "
			+ "#{severity}, #{uptimeS, jdbcType=BIGINT}, #{tag}, #{messageScrubbed})")
	void insertSample(@Param("receivedMs") long receivedMs, @Param("source") String source,
			@Param("sigId") String sigId, @Param("originId") String originId,
			@Param("userId") String userId, @Param("severity") String severity,
			@Param("uptimeS") Long uptimeS, @Param("tag") String tag,
			@Param("messageScrubbed") String messageScrubbed);

	@Delete("DELETE FROM DIAG_SAMPLE WHERE RECEIVED_MS < #{cutoff}")
	int purgeSamples(long cutoff);

	// ---- Read helpers (introspection / verification) ----

	@Select("SELECT COUNT(*) FROM DIAG_SIGNATURE")
	long countSignatures();

	@Select("SELECT COALESCE(SUM(TOTAL_EVENTS), 0) FROM DIAG_SIGNATURE")
	long totalEvents();

	// Column aliases squash snake_case to the bean property (MyBatis matches
	// case-insensitively) since underscore-to-camel mapping is not enabled.
	String SIGNATURE_COLS = "SIG_ID AS SIGID, SOURCE, SIGNATURE, TAG, "
			+ "TOTAL_EVENTS AS TOTALEVENTS, FIRST_SEEN AS FIRSTSEEN, LAST_SEEN AS LASTSEEN";

	@Select("SELECT " + SIGNATURE_COLS + " FROM DIAG_SIGNATURE "
			+ "WHERE (#{source} IS NULL OR SOURCE = #{source}) "
			+ "ORDER BY TOTAL_EVENTS DESC")
	List<SignatureRow> listSignatures(@Param("source") String source);

	@Select("SELECT " + SIGNATURE_COLS + " FROM DIAG_SIGNATURE WHERE SIG_ID = #{sigId}")
	SignatureRow getSignature(String sigId);

	@Select("SELECT RECEIVED_MS AS RECEIVEDMS, SEVERITY, UPTIME_S AS UPTIMES, TAG, "
			+ "ORIGIN_ID AS ORIGINID, MESSAGE_SCRUBBED AS MESSAGESCRUBBED "
			+ "FROM DIAG_SAMPLE WHERE SIG_ID = #{sigId} ORDER BY RECEIVED_MS DESC LIMIT #{limit}")
	List<java.util.Map<String, Object>> listSamples(@Param("sigId") String sigId, @Param("limit") int limit);

	@Select("SELECT ORIGIN_ID AS ORIGINID, USER_ID AS USERID, LAST_SEEN AS LASTSEEN, "
			+ "EVENT_COUNT AS EVENTCOUNT, DISTINCT_DAYS AS DISTINCTDAYS "
			+ "FROM DIAG_ORIGIN_SIGNATURE "
			+ "WHERE SIG_ID = #{sigId} AND EVENT_COUNT >= #{minEvents} AND DISTINCT_DAYS >= #{minDays}")
	List<OriginRow> originsOverThreshold(@Param("sigId") String sigId,
			@Param("minEvents") int minEvents, @Param("minDays") int minDays);

	// ---- Cases: who got which mail ----

	/** The open cases of the given check, with the time of the mail as last-seen time. */
	@Select("SELECT ORIGIN_ID AS ORIGINID, MAX(SENT_AT) AS LASTSEEN FROM DIAG_NOTIFICATION "
			+ "WHERE CHECK_NAME = #{check} AND STATE = 'SENT' GROUP BY ORIGIN_ID")
	List<OriginRow> openCases(String check);

	@Insert("INSERT INTO DIAG_NOTIFICATION (SOURCE, ORIGIN_ID, USER_ID, CHECK_NAME, STATE, FIRST_MATCHED, SENT_AT) "
			+ "VALUES (#{source}, #{originId}, #{userId}, #{check}, 'SENT', #{now}, #{now})")
	void openCase(@Param("source") String source, @Param("originId") String originId,
			@Param("userId") String userId, @Param("check") String check, @Param("now") long now);

	@Update("UPDATE DIAG_NOTIFICATION SET STATE='CLEARED', CLEARED_AT=#{now} "
			+ "WHERE CHECK_NAME=#{check} AND ORIGIN_ID=#{originId} AND STATE = 'SENT'")
	int closeCase(@Param("check") String check, @Param("originId") String originId, @Param("now") long now);

	// ---- Dongle liveness (silence) detection over the TOKENS table ----

	/**
	 * The dongles without contact since the given time, by the latest token of each device (device ID
	 * parsed from the User-Agent). A device that was never active is not silent.
	 */
	@Select("SELECT r.DEVICEID, u.LOGIN, r.LASTACCESS, CAST(NULL AS VARCHAR), FALSE FROM ("
			+ "SELECT d.*, ROW_NUMBER() OVER (PARTITION BY DEVICEID ORDER BY CREATED DESC, ID DESC) AS RN FROM ("
			+ "SELECT t.ID, t.USERID AS USERID, t.CREATED, t.LASTACCESS AS LASTACCESS, "
			+ "REGEXP_REPLACE(t.USERAGENT, '.*\\(([0-9a-fA-F-]+)\\).*', '$1') AS DEVICEID "
			+ "FROM TOKENS t WHERE t.USERAGENT LIKE 'PhoneBlock-Dongle/%(%)') d) r "
			+ "LEFT JOIN USERS u ON u.ID = r.USERID "
			+ "WHERE r.RN = 1 AND r.LASTACCESS > 0 AND r.LASTACCESS < #{cutoff}")
	List<Problem> findSilentDongles(long cutoff);

	/** The tokens of all dongles of a user, the latest first (a dongle linked again has several). */
	@Select("SELECT REGEXP_REPLACE(t.USERAGENT, '.*\\(([0-9a-fA-F-]+)\\).*', '$1') AS DEVICEID, "
			+ "t.LABEL AS LABEL, t.LASTACCESS AS LASTACCESS FROM TOKENS t JOIN USERS u ON u.ID = t.USERID "
			+ "WHERE u.LOGIN = #{login} AND t.USERAGENT LIKE 'PhoneBlock-Dongle/%(%)' "
			+ "ORDER BY t.CREATED DESC, t.ID DESC")
	List<UserDongle> dongleTokens(String login);

	// ---- Notification audit ----

	// Quoted aliases so H2 keeps the camelCase column labels (unquoted -> uppercased);
	// these rows are emitted verbatim as JSON objects, so the keys must be the API's
	// camelCase names.
	@Select("SELECT ID AS \"id\", SOURCE AS \"source\", ORIGIN_ID AS \"originId\", "
			+ "USER_ID AS \"userId\", CHECK_NAME AS \"check\", STATE AS \"state\", "
			+ "FIRST_MATCHED AS \"firstMatched\", SENT_AT AS \"sentAt\", "
			+ "CLEARED_AT AS \"clearedAt\" FROM DIAG_NOTIFICATION "
			+ "WHERE (#{check} IS NULL OR CHECK_NAME = #{check}) "
			+ "AND (#{source} IS NULL OR SOURCE = #{source}) "
			+ "AND (#{state} IS NULL OR STATE = #{state}) "
			+ "AND (#{since} = 0 OR FIRST_MATCHED >= #{since}) "
			+ "ORDER BY ID DESC LIMIT #{limit}")
	List<java.util.Map<String, Object>> listNotifications(@Param("source") String source,
			@Param("check") String check, @Param("state") String state,
			@Param("since") long since, @Param("limit") int limit);

	// ---- Per-origin timeline (introspection) ----

	@Select("SELECT o.SIG_ID AS \"sigId\", s.SIGNATURE AS \"signature\", s.TAG AS \"tag\", "
			+ "o.FIRST_SEEN AS \"firstSeen\", o.LAST_SEEN AS \"lastSeen\", "
			+ "o.EVENT_COUNT AS \"eventCount\", o.DISTINCT_DAYS AS \"distinctDays\" "
			+ "FROM DIAG_ORIGIN_SIGNATURE o JOIN DIAG_SIGNATURE s ON s.SIG_ID = o.SIG_ID "
			+ "WHERE o.SOURCE = #{source} AND o.ORIGIN_ID = #{originId} "
			+ "AND (#{since} = 0 OR o.LAST_SEEN >= #{since}) ORDER BY o.LAST_SEEN DESC")
	List<java.util.Map<String, Object>> originTimeline(@Param("source") String source,
			@Param("originId") String originId, @Param("since") long since);

	// ---- Sample audit (scan retained samples for still-leaking PII shapes) ----

	@Select("SELECT SIG_ID AS \"sigId\", SOURCE AS \"source\", ORIGIN_ID AS \"originId\", "
			+ "MESSAGE_SCRUBBED AS \"message\" "
			+ "FROM DIAG_SAMPLE WHERE (#{source} IS NULL OR SOURCE = #{source}) "
			+ "ORDER BY RECEIVED_MS DESC LIMIT #{limit}")
	List<java.util.Map<String, Object>> recentSamples(@Param("source") String source, @Param("limit") int limit);

	// ---- Scrub rules (hot-editable anonymizer) ----

	String SCRUB_COLS = "ID, NAME, SOURCE, PATTERN, REPLACEMENT, APPLIES_TO AS APPLIESTO, "
			+ "STATE, VERSION, AUTHOR, UPDATED";

	@Select("SELECT " + SCRUB_COLS + " FROM DIAG_SCRUB_RULE WHERE STATE = 'LIVE' ORDER BY ID")
	List<DiagScrubRule> listLiveScrubRules();

	@Select("SELECT " + SCRUB_COLS + " FROM DIAG_SCRUB_RULE "
			+ "WHERE (#{state} IS NULL OR STATE = #{state}) ORDER BY ID")
	List<DiagScrubRule> listScrubRules(@Param("state") String state);

	@Select("SELECT " + SCRUB_COLS + " FROM DIAG_SCRUB_RULE WHERE ID = #{id}")
	DiagScrubRule getScrubRule(long id);

	@Insert("INSERT INTO DIAG_SCRUB_RULE (NAME, SOURCE, PATTERN, REPLACEMENT, APPLIES_TO, STATE, VERSION, AUTHOR, UPDATED) "
			+ "VALUES (#{name}, #{source, jdbcType=VARCHAR}, #{pattern}, #{replacement}, #{appliesTo}, "
			+ "#{state}, #{version}, #{author}, #{updated})")
	@Options(useGeneratedKeys = true, keyProperty = "id")
	void insertScrubRule(DiagScrubRule rule);

	@Update("UPDATE DIAG_SCRUB_RULE SET STATE=#{state}, VERSION=VERSION+1, UPDATED=#{updated} WHERE ID=#{id}")
	int setScrubRuleState(@Param("id") long id, @Param("state") String state, @Param("updated") long updated);

	// ---- Ingest health ----

	@Select("SELECT COUNT(*) FROM DIAG_ORIGIN_SIGNATURE")
	long countOriginSignatures();

	@Select("SELECT COUNT(*) FROM DIAG_SAMPLE")
	long countAllSamples();
}
