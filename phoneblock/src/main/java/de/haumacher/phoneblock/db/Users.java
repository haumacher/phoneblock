/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import java.util.List;

import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Insert;
import org.apache.ibatis.annotations.Options;
import org.apache.ibatis.annotations.Select;
import org.apache.ibatis.annotations.Update;

import de.haumacher.phoneblock.ab.DBAnswerbotInfo;
import de.haumacher.phoneblock.ab.proto.RetentionPeriod;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.db.settings.Contribution;
import de.haumacher.phoneblock.diag.Problem;

/**
 * Operations for user management.
 */
public interface Users {
	
	@Select("select VAL from PROPERTIES p where p.NAME=#{key}")
	String getProperty(String key);

	@Insert("insert into PROPERTIES (NAME, VAL) values (#{key}, #{value})")
	void addProperty(String key, String value);
	
	@Update("update PROPERTIES set VAL=#{value} where NAME=#{key}")
	int updateProperty(String key, String value);
	
	@Insert("insert into USERS (LOGIN, DISPLAYNAME, LOCALE, DIAL, PWHASH, REGISTERED, MIN_VOTES, MAX_LENGTH) " + 
			"values (#{login}, #{displayName}, #{lang}, #{dial}, #{pwhash}, #{registered}, 4, 2000)")
	void addUser(String login, String displayName, String lang, String dial, byte[] pwhash, long registered);
	
	@Update("update USERS set PWHASH=#{pwhash} where ID=#{userId}")
	void setPassword(long userId, byte[] pwhash);
	
	/**
	 * Sets the e-mail address of the given user, unless another account already uses it (#523).
	 *
	 * <p>{@code USERS.EMAIL} has no unique index (production holds duplicates), so the check is part
	 * of the update: an address another account registered after the caller's own check is not
	 * assigned a second time. The check is correlated with the updated row (H2 caches an uncorrelated
	 * {@code NOT EXISTS} within a transaction, see {@link BlockList#addPersonalization}).</p>
	 *
	 * @param email The canonical e-mail address (see {@link DB#canonicalEMail(String)}).
	 * @return The number of updated rows: {@code 1} if the address was set, {@code 0} if another
	 *         account uses it (or the user does not exist).
	 */
	@Update("""
			update USERS set EMAIL=#{email}
			where LOGIN=#{login}
			and not exists (
				select 1 from USERS o where o.EMAIL=#{email} and o.ID<>USERS.ID
			)
			""")
	int setEmail(String login, String email);

	/**
	 * Creates a new user with the given e-mail address, unless an account with this address already
	 * exists (#523).
	 *
	 * @param email The canonical e-mail address (see {@link DB#canonicalEMail(String)}).
	 * @return The number of inserted rows: {@code 1} if the user was created, {@code 0} if an
	 *         account with this e-mail address exists.
	 *
	 * @see BlockList#addPersonalization(long, String, byte[], long) Why the check is correlated.
	 */
	@Insert("""
			insert into USERS (LOGIN, DISPLAYNAME, LOCALE, DIAL, PWHASH, REGISTERED, MIN_VOTES, MAX_LENGTH, EMAIL)
			select #{login}, #{displayName}, #{lang}, #{dial}, #{pwhash}, #{registered}, 4, 2000, v.EMAIL
			from (values (#{email})) v (EMAIL)
			where not exists (
				select 1 from USERS o where o.EMAIL=v.EMAIL
			)
			""")
	int addEmailUser(String login, String displayName, String lang, String dial, byte[] pwhash, long registered, String email);
	
	@Update("update USERS set LOCALE=#{lang} where LOGIN=#{login}")
	void setLang(String login, String lang);

	@Select("select LOCALE from USERS where LOGIN=#{login}")
	String getLang(String login);

	@Update("update USERS set DIAL=#{dial} where LOGIN=#{login}")
	void setDialPrefix(String login, String dial);
	
	@Select("select DIAL from USERS where LOGIN=#{login}")
	String getDialPrefix(String login);
	
	@Update("update USERS set GOOGLEID=#{googleId} where LOGIN=#{login}")
	void setGoogleId(String login, String googleId);
	
	@Update("update USERS set DISPLAYNAME=#{displayName} where LOGIN=#{login}")
	void setDisplayName(String login,  String displayName);
	
	@Delete("delete from USERS where LOGIN=#{login}")
	void deleteUser(String login);
	
	@Insert("""
			insert into CONTRIBUTIONS (USER_ID, SENDER, TX, AMOUNT, MESSAGE, RECEIVED, ACK)
			values (#{userId}, #{sender}, #{tx}, #{amount}, #{message}, #{received}, #{acknowledged})
			""")
	@Options(useGeneratedKeys = true, keyColumn = "ID", keyProperty = "id")
	void insertContribution(Contribution contribution);
	
	@Select("""
			select ID, USER_ID, SENDER, TX, AMOUNT, MESSAGE, RECEIVED, ACK
			from CONTRIBUTIONS
			where TX=#{tx}
			""")
	DBContribution getContribution(String tx);
	
	@Select("""
			SELECT ID, USER_ID, SENDER, TX, AMOUNT, MESSAGE, RECEIVED, ACK 
			FROM CONTRIBUTIONS c 
			WHERE NOT c.ACK AND NOT c.USER_ID IS NULL ;
			""")
	List<DBContribution> getContributionsToAcknowledge();

	/**
	 * Searches contributions by sender name in a time range (#527).
	 *
	 * <p>
	 * Contributions assigned to other users are never returned, so that the result does not reveal
	 * who has donated.
	 * </p>
	 *
	 * @param sender The normalized sender name (lower case, single spaces, no leading or trailing
	 *        space), compared to the normalized {@code SENDER} column.
	 * @param userId The user searching. Contributions assigned to this user or not yet assigned are
	 *        returned.
	 * @param from Start of the time range (inclusive), milliseconds since epoch.
	 * @param to End of the time range (exclusive), milliseconds since epoch.
	 */
	@Select("""
			select ID, USER_ID, SENDER, TX, AMOUNT, MESSAGE, RECEIVED, ACK
			from CONTRIBUTIONS
			where REGEXP_REPLACE(TRIM(LOWER(SENDER)), ' +', ' ')=#{sender}
				and RECEIVED >= #{from} and RECEIVED < #{to}
				and (USER_ID is null or USER_ID=#{userId})
			order by RECEIVED, ID
			""")
	List<DBContribution> searchContribution(String sender, long userId, long from, long to);

	
	@Select("""
			select ID, USER_ID, SENDER, TX, AMOUNT, MESSAGE, RECEIVED, ACK
			from CONTRIBUTIONS
			where USER_ID=#{userId}
			""")
	List<DBContribution> getContributions(long userId);

	@Update("""
			update CONTRIBUTIONS
			set ACK=true
			where ID=#{id}
			""")
	int ackContribution(long id);
	
	@Update("""
			update CONTRIBUTIONS
			set USER_ID=#{userId}
			where TX=#{tx} and USER_ID is null
			""")
	int assignContributionUser(String tx, long userId);
	
	@Update("""
			update USERS
			set CREDIT=CREDIT+#{amount}
			where ID=#{userId}
			""")
	void addContribution(long userId, int amount);

	@Insert("""
			insert into TOKENS (
				USERID, LABEL, CREATED, PWHASH,
				IMPLICIT, ACCESS_QUERY, ACCESS_DOWNLOAD, ACCESS_CARDDAV, ACCESS_RATE, ACCESS_LOGIN,
				ACCESS_DIAGNOSTICS, ACCESS_ADMIN, ACCESS_PARTNER,
				LASTACCESS, USERAGENT
			)
			values (
				#{userId}, #{label}, #{created}, #{pwHash},
				#{implicit}, #{accessQuery}, #{accessDownload}, #{accessCarddav},#{accessRate},#{accessLogin},
				#{accessDiagnostics}, #{accessAdmin}, #{accessPartner},
				#{lastAccess}, #{userAgent}
			)
			""")
	@Options(useGeneratedKeys = true, keyColumn = "ID", keyProperty = "id")
	void createAuthToken(AuthToken token);
	
	@Update("""
			update TOKENS
			set
				LASTACCESS=#{lastAccess},
				USERAGENT=#{userAgent}
			where
				ID=#{id}
			""")
	void updateAuthToken(long id, long lastAccess, String userAgent);
	
	@Update("""
			update TOKENS
			set
				PWHASH=#{pwHash}
			where
				ID=#{id}
			""")
	void updateAuthTokenSecret(long id, byte[] pwHash);

	@Delete("""
			delete from TOKENS
			where ID=#{id}
			""")
	void invalidateAuthToken(long id);
	
	/**
	 * Delete an auth token for a given user. Note: The user ID is required to prevent a user from deleting tokens of other users. This call is done from the settings servlet.
	 */
	@Delete("""
			delete from TOKENS
			where USERID=#{userId} and ID=#{id}
			""")
	void deleteAuthToken(long userId, long id);

	/**
	 * Rename an auth token for a given user. Note: The user ID is required to prevent a user from renaming tokens of other users. This call is done from the settings servlet.
	 */
	@Update("""
			update TOKENS
			set LABEL=#{label}
			where USERID=#{userId} and ID=#{id}
			""")
	void renameAuthToken(long userId, long id, String label);
	
	@Delete("""
			delete from TOKENS
			where USERID=#{userId}
			""")
	void invalidateAllTokens(long userId);
	
	@Select("""
			select ID 
			from TOKENS
			where
				USERID=#{userId} and
				IMPLICIT
			order by LASTACCESS desc
			offset 4 rows
			""")
	List<Long> getOutdatedLoginTokens(long userId);
	
	@Delete("""
			<script>
			delete from TOKENS
			where ID in
			    <foreach item="item" index="index" collection="ids" open="(" separator="," close=")">
			        #{item}
			    </foreach>
			</script>
			""")
	int deleteTokens(List<Long> ids);
	
	@Select("""
			select
				ID,
				USERID, LABEL, CREATED, PWHASH,
				IMPLICIT, ACCESS_QUERY, ACCESS_DOWNLOAD, ACCESS_CARDDAV, ACCESS_RATE, ACCESS_LOGIN,
				ACCESS_DIAGNOSTICS, ACCESS_ADMIN, ACCESS_PARTNER,
				LASTACCESS, USERAGENT
			from TOKENS
			where ID=#{id}
			""")
	DBAuthToken getAuthToken(long id);
	
	@Select("""
			select
				ID,
				USERID, LABEL, CREATED, PWHASH,
				IMPLICIT, ACCESS_QUERY, ACCESS_DOWNLOAD, ACCESS_CARDDAV, ACCESS_RATE, ACCESS_LOGIN,
				ACCESS_DIAGNOSTICS, ACCESS_ADMIN, ACCESS_PARTNER,
				LASTACCESS, USERAGENT
			from TOKENS
			where USERID=#{userId} and not IMPLICIT
			""")
	List<DBAuthToken> getExplicitTokens(long userId);

	@Select("select count(1) from USERS")
	int getUserCount();
	
	@Select("select count(1) from USERS where LASTACCESS < #{lastAccessLimit}")
	int getInactiveUserCount(long lastAccessLimit);
	
	@Select("select PWHASH from USERS where LOGIN=#{login}")
	java.io.InputStream getHash(String login);

	/** 
	 * Retrieves the user ID for the user with the given user name (e-mail).
	 */
	@Select("select ID from USERS where LOGIN=#{login}")
	Long getUserId(String login);
	
	@Select("select ID from USERS where LOGIN like #{loginPattern}")
	List<Long> findUser(String loginPattern);
	
	@Select("select ID from USERS where DISPLAYNAME=#{sender}")
	List<Long> usersWithDisplayName(String sender);
	
	/** 
	 * Retrieves the user ID for the user with the given Google ID.
	 */
	@Select("select LOGIN from USERS where GOOGLEID=#{googleId}")
	String getGoogleLogin(String googleId);
	
	/**
	 * Retrieves the login of the account with the given e-mail.
	 *
	 * <p>{@code USERS.EMAIL} is not unique (#523). If several accounts share the address, the most
	 * recently used one is chosen ({@code LASTACCESS}), on a tie the oldest one (lowest {@code ID}),
	 * so that a person is always logged into the same account.</p>
	 *
	 * @param email The canonical e-mail address (see {@link DB#canonicalEMail(String)}).
	 * @return The login, or {@code null} if no account uses this address.
	 */
	@Select("select LOGIN from USERS where EMAIL=#{email} order by LASTACCESS desc, ID asc limit 1")
	String getEmailLogin(String email);

	/**
	 * Checks if an email address is already in use by any user.
	 *
	 * @param email The canonical e-mail address to check (see {@link DB#canonicalEMail(String)}).
	 * @return The number of users with this email address (0 if not in use, >0 if already in use).
	 */
	@Select("select count(1) from USERS where EMAIL=#{email}")
	int isEmailInUse(String email);

	@Select("select ID, LOGIN, DISPLAYNAME, LOCALE, DIAL, NATIONAL, EMAIL, MIN_VOTES, MAX_LENGTH, WILDCARDS, LASTACCESS, CREDIT, MAIL_NOTIFICATIONS from USERS where LOGIN=#{login}")
	DBUserSettings getSettingsRaw(String login);
	
	@Select("select LOGIN from USERS where ID=#{userId}")
	String getUserName(long userId);
	
	@Select("select ID, LOGIN, DISPLAYNAME, LOCALE, DIAL, NATIONAL, EMAIL, MIN_VOTES, MAX_LENGTH, WILDCARDS, LASTACCESS, CREDIT, MAIL_NOTIFICATIONS from USERS where ID=#{userId}")
	DBUserSettings getSettingsById(long userId);
	
	/**
	 * Finds the users of a Fritz!Box that no longer fetches the address book.
	 *
	 * <p>
	 * The last access was before <code>inactiveSince</code>, but this access or the registration was
	 * after <code>activeAfter</code>. Not included are users with an API token (they need no address
	 * book) and users with an answerbot (they may never have installed the address book).
	 * </p>
	 *
	 * <p>
	 * A user with an open case of the given check stays included until the address book is fetched
	 * again, which resets {@code NOTIFIED}.
	 * </p>
	 */
	@Select("""
			select u.LOGIN, u.LOGIN, u.LASTACCESS, cast(null as varchar), u.NOTIFIED from USERS u
			where (
				u.LASTACCESS < #{inactiveSince}
				and (u.LASTACCESS > #{activeAfter}
				  or (u.REGISTERED > #{activeAfter} and u.REGISTERED < #{inactiveSince}))
				and (u.USERAGENT = 'FRITZOS_CardDAV_Client/1.0' or u.USERAGENT is null)
				and not exists (select 1 from TOKENS t where t.USERID = u.ID and not t.IMPLICIT)
				and not exists (select 1 from ANSWERBOT_SIP s where s.USERID = u.ID)
			) or (
				u.NOTIFIED
				and exists (select 1 from DIAG_NOTIFICATION n
					where n.CHECK_NAME = #{check} and n.ORIGIN_ID = u.LOGIN and n.STATE = 'SENT')
			)
			order by u.REGISTERED asc
			""")
	List<Problem> getInactiveUsers(long inactiveSince, long activeAfter, String check);

	@Select("select u.ID, u.LOGIN, u.DISPLAYNAME, u.LOCALE, u.DIAL, u.NATIONAL, u.EMAIL, u.MIN_VOTES, u.MAX_LENGTH, u.WILDCARDS, u.LASTACCESS, u.CREDIT, u.MAIL_NOTIFICATIONS from USERS u "
			+ "where not u.WELCOME "
			+ "and u.LASTACCESS > #{accessAfter} "
			+ "and u.REGISTERED > #{registeredAfter} "
			+ "order by u.REGISTERED asc")
	List<DBUserSettings> getUsersWithoutWelcome(long registeredAfter, long accessAfter);
	
	@Update("update USERS set NOTIFIED=true where ID=#{id}")
	int markNotified(long id);
	
	/**
	 * Marks the user as welcomed.
	 *
	 * <p>
	 * Also resets {@code NOTIFIED}: a user who was told that the address book is no longer fetched
	 * is sent a welcome mail as feedback, when his blocklist access works again (see
	 * {@link #getLastAccess(String)}). A welcome mail sent for another reason (e.g. for the mobile
	 * app) is that feedback, too.
	 * </p>
	 */
	@Update("update USERS set WELCOME=true, NOTIFIED=false where ID=#{id}")
	int markWelcome(long id);

	/**
	 * Atomically claims the general welcome mail for the given user.
	 *
	 * <p>
	 * Succeeds (returns 1) only if no welcome mail has been sent yet, or if the user was notified
	 * about a failing blocklist access in the meantime (the welcome mail is then the feedback that
	 * access works again). Since the condition and the mark are a single statement, from
	 * concurrent callers only one succeeds and sends the mail.
	 * </p>
	 *
	 * @return The number of updated rows: 1, if the caller must send the welcome mail, 0 otherwise.
	 */
	@Update("update USERS set WELCOME=true, NOTIFIED=false where LOGIN=#{login} and (not WELCOME or NOTIFIED)")
	int claimWelcome(String login);
	
	@Update("update USERS set MIN_VOTES=#{minVotes}, MAX_LENGTH=#{maxLength}, WILDCARDS=#{wildcards}, DIAL=#{dial}, NATIONAL=#{nationalOnly} where ID=#{id}")
	int updateSettings(long id, int minVotes, int maxLength, boolean wildcards, String dial, boolean nationalOnly);
	
	/** Sets whether the user wants mails about problems of the installation. */
	@Update("update USERS set MAIL_NOTIFICATIONS=#{enabled} where LOGIN=#{login}")
	int setMailNotifications(String login, boolean enabled);

	/**
	 * Reads the user's last access timestamp (pretend it is a new user that has never accessed the
	 * blocklist, if he was notified before that access does not work. This ensures the user get a
	 * feedback, when the error condition is resolved.
	 */
	@Select("select case when NOTIFIED then 0 else LASTACCESS end from USERS where LOGIN=#{login}")
	Long getLastAccess(String login);
	
	/**
	 * Updates the user's last access timestamp.
	 */
	@Update("update USERS set LASTACCESS=#{lastAccess}, USERAGENT=#{userAgent}, NOTIFIED=false where LOGIN=#{login}")
	void setLastAccess(String login, long lastAccess, String userAgent);
	
	/**
	 * Atomic per-day call-report quota check with lazy reset.
	 *
	 * <p>If the user's stored {@code FLAG_DAY} does not yet match {@code today}, the
	 * counter is reset to 1 and the new day is recorded. Otherwise the counter is
	 * incremented, but only while it is strictly less than {@code quota}. The method
	 * returns the number of affected rows: {@code 1} if the caller is within the
	 * quota and may contribute the current report to the global counters,
	 * {@code 0} if the daily quota for this user is already exhausted.</p>
	 */
	@Update("""
			update USERS
			set FLAG_DAY = #{today},
				FLAG_COUNT = case when FLAG_DAY = #{today} then FLAG_COUNT + 1 else 1 end
			where ID = #{userId}
				and (FLAG_DAY <> #{today} or FLAG_COUNT < #{quota})
			""")
	int tryConsumeCallReportQuota(long userId, int today, int quota);

	@Select("select ABID, USERID, CREATED, UPDATED, DYNDNS_USER, DYNDNS_PASSWD, IP4, IP6 from ANSWERBOT_DYNDNS where DYNDNS_USER=#{dynDnsUser}")
	DBAnswerBotDynDns getDynDns(String dynDnsUser);

	@Select("select ABID, USERID, CREATED, UPDATED, DYNDNS_USER, DYNDNS_PASSWD, IP4, IP6 from ANSWERBOT_DYNDNS where ABID=#{abId}")
	DBAnswerBotDynDns getDynDnsForAB(long abId);
	
	@Select("select ABID, USERID, CREATED, UPDATED, DYNDNS_USER, DYNDNS_PASSWD, IP4, IP6 from ANSWERBOT_DYNDNS")
	List<DBAnswerBotDynDns> getDynDnsUsers();
	
	@Insert("insert into ANSWERBOT_DYNDNS (ABID, USERID, CREATED, DYNDNS_USER, DYNDNS_PASSWD) values (#{abId}, #{userId}, #{now}, #{dynDnsUser}, #{dynDnsPassword})")
	int setupDynDns(long abId, long userId, long now, String dynDnsUser, String dynDnsPassword);
	
	/**
	 * Updates the user's dynamic IP address.
	 */
	@Update("update ANSWERBOT_DYNDNS set IP4=#{ip4}, IP6=#{ip6}, UPDATED=#{updated} where ABID=#{abId}")
	void updateDynDns(long abId, String ip4, String ip6, long updated);
	
	@Select("""
			select
				s.ID, s.USERID,
				s.UPDATED, s.LAST_SUCCESS,
				s.REGISTERED, s.REGISTER_MSG, s.HOST, s.PREFER_V4, d.IP4, d.IP6,
				s.REGISTRAR, s.REALM, s.USERNAME, s.PASSWD,
				s.MIN_VOTES, s.WILDCARDS, s.ACCEPT_LOCAL
			from ANSWERBOT_SIP s
			left outer join ANSWERBOT_DYNDNS d on d.ABID=s.ID
			where s.ENABLED = true
			""")
	List<DBAnswerBotSip> getEnabledAnswerBots();

	/**
	 * Marks the answerbot with the given ID as either enabled or disabled.
	 * 
	 * @param id The ID of the answerbot to update. 
	 * @param enabled Whether to enable the answerbot.
	 * @param updated The time of the change.
	 */
	@Update("update ANSWERBOT_SIP set ENABLED=#{enabled}, UPDATED=#{updated}, LAST_SUCCESS=0, REGISTERED=false, REGISTER_MSG=NULL, DISABLED_BY_SERVER=false where ID=#{id}")
	void switchAnswerBotState(long id, boolean enabled, long updated);

	/**
	 * Disables an answerbot that can no longer be registered. Keeps the last success and the error
	 * message to tell the user, see {@link #getFailedAnswerBots()}.
	 */
	@Update("update ANSWERBOT_SIP set ENABLED=false, UPDATED=#{updated}, REGISTERED=false, DISABLED_BY_SERVER=true where ID=#{id} and ENABLED")
	int disableFailedAnswerBot(long id, long updated);

	/** The answerbots disabled by {@link #disableFailedAnswerBot(long, long)} and not enabled since. */
	@Select("""
			select s.USERNAME, u.LOGIN, s.LAST_SUCCESS, s.REGISTER_MSG, false
			from ANSWERBOT_SIP s join USERS u on u.ID = s.USERID
			where s.DISABLED_BY_SERVER
			order by s.ID
			""")
	List<Problem> getFailedAnswerBots();
	
	@Select("select s.ID from ANSWERBOT_SIP s where s.USERNAME = #{sipUser}")
	long getAnswerBotId(String sipUser);
	
	@Select("select s.USERID from ANSWERBOT_SIP s where s.USERNAME = #{sipUser}")
	long getAnswerBotUserId(String sipUser);

	@Select("""
			select
				s.ID, s.USERID,
				s.UPDATED, s.LAST_SUCCESS,
				s.REGISTERED, s.REGISTER_MSG, s.HOST, s.PREFER_V4, d.IP4, d.IP6,
				s.REGISTRAR, s.REALM, s.USERNAME, s.PASSWD,
				s.MIN_VOTES, s.WILDCARDS, s.ACCEPT_LOCAL
			from ANSWERBOT_SIP s
			left outer join ANSWERBOT_DYNDNS d on d.ABID=s.ID
			where s.USERNAME = #{userName}
			""")
	DBAnswerBotSip getAnswerBotBySipUser(String userName);

	@Select("""
			select
				s.ID, s.USERID,
				s.ENABLED, s.PREFER_V4, s.MIN_VOTES, s.WILDCARDS, s.ACCEPT_LOCAL,
				s.REGISTRAR, s.HOST, d.IP4, d.IP6, s.REALM,
				s.REGISTERED, s.REGISTER_MSG,
				s.NEW_CALLS, s.CALLS_ACCEPTED, s.TALK_TIME,
				s.USERNAME, s.PASSWD,
				s.RETENTION_PERIOD,
				d.DYNDNS_USER, d.DYNDNS_PASSWD
			from ANSWERBOT_SIP s
			left outer join ANSWERBOT_DYNDNS d
			on d.ABID=s.ID
			where s.USERID= #{userId}
			""")
	List<DBAnswerbotInfo> getAnswerBots(long userId);
	
	@Select("""
			select
				s.ID, s.USERID,
				s.ENABLED, s.PREFER_V4, s.MIN_VOTES, s.WILDCARDS, s.ACCEPT_LOCAL,
				s.REGISTRAR, s.HOST, d.IP4, d.IP6, s.REALM,
				s.REGISTERED, s.REGISTER_MSG,
				s.NEW_CALLS, s.CALLS_ACCEPTED, s.TALK_TIME,
				s.USERNAME, s.PASSWD,
				s.RETENTION_PERIOD,
				d.DYNDNS_USER, d.DYNDNS_PASSWD
			from ANSWERBOT_SIP s
			left outer join ANSWERBOT_DYNDNS d
			on d.ABID=s.ID
			where s.ID= #{id}
			""")
	DBAnswerbotInfo getAnswerBot(long id);
	
	/** 
	 * Gets all answerbots that have retention enabled (period != 'NEVER') for cleanup.
	 */
	@Select("""
			select
				s.ID, s.USERID,
				s.ENABLED, s.PREFER_V4, s.MIN_VOTES, s.WILDCARDS, s.ACCEPT_LOCAL,
				s.REGISTRAR, s.HOST, d.IP4, d.IP6, s.REALM,
				s.REGISTERED, s.REGISTER_MSG,
				s.NEW_CALLS, s.CALLS_ACCEPTED, s.TALK_TIME,
				s.USERNAME, s.PASSWD,
				s.RETENTION_PERIOD,
				d.DYNDNS_USER, d.DYNDNS_PASSWD
			from ANSWERBOT_SIP s
			left outer join ANSWERBOT_DYNDNS d
			on d.ABID=s.ID
			where s.RETENTION_PERIOD != 'NEVER'
			""")
	List<DBAnswerbotInfo> getAnswerbotsWithRetention();

	@Update("""
			update ANSWERBOT_SIP s
			set
				s.PREFER_V4=#{preferIPv4},
				s.MIN_VOTES=#{minVotes},
				s.WILDCARDS=#{wildcards},
				s.ACCEPT_LOCAL=#{acceptLocal}
			where
				s.ID=#{id}
			""")
	void updateAnswerbot(long id, boolean preferIPv4, int minVotes, boolean wildcards, boolean acceptLocal);
	
	@Update("update ANSWERBOT_SIP set LAST_SUCCESS=#{lastSuccess}, REGISTERED=#{registered}, REGISTER_MSG=#{message} where ID=#{id}")
	int updateSipRegistration(long id, boolean registered, String message, long lastSuccess);

	@Update("update ANSWERBOT_SIP set PREFER_V4=#{preferV4} where ID=#{id}")
	int updatePreferV4(long id, boolean preferV4);
	
	@Delete("delete from ANSWERBOT_DYNDNS where ABID=#{abId}")
	int answerbotDeleteDynDns(long abId);

	@Delete("delete from ANSWERBOT_SIP where ID=#{id}")
	int answerbotDelete(long id);
	
	@Update("update ANSWERBOT_SIP set HOST=#{host} where ID=#{id}")
	void answerbotEnterHostName(long id, String host);

	@Insert("insert into ANSWERBOT_CALLS (ABID, CALLER, STARTED, DURATION) values (#{abId}, #{caller}, #{started}, #{duration})")
	void recordCall(long abId, String caller, long started, long duration);
	
	@Select("select CALLER, STARTED, DURATION from ANSWERBOT_CALLS where ABID=#{abId}")
	List<DBCallInfo> listCalls(long abId);

	@Delete("delete from ANSWERBOT_CALLS where ABID=#{abId}")
	void clearCallList(long abId);

	@Delete("update ANSWERBOT_SIP set NEW_CALLS=0 where ID=#{abId}")
	void clearCallCounter(long abId);

	@Select("SELECT CAST(REGISTERED / 86400000 AS BIGINT) AS dayEpoch, COUNT(1) AS cnt "
		+ "FROM USERS WHERE REGISTERED >= #{since} AND REGISTERED < #{before} "
		+ "GROUP BY dayEpoch ORDER BY dayEpoch")
	List<DailyCount> getRegistrationsPerDay(long since, long before);

	@Select("SELECT COUNT(1) FROM USERS WHERE REGISTERED < #{before}")
	int getUserCountBefore(long before);

	@Select("SELECT CAST(REGISTERED / 86400000 AS BIGINT) AS dayEpoch, DIAL AS dial, COUNT(1) AS cnt "
		+ "FROM USERS WHERE REGISTERED >= #{since} AND REGISTERED < #{before} "
		+ "GROUP BY dayEpoch, dial ORDER BY dayEpoch, dial")
	List<DailyCount> getRegistrationsPerDayByDial(long since, long before);

	@Select("SELECT DIAL AS dial, COUNT(1) AS cnt FROM USERS WHERE REGISTERED < #{before} GROUP BY dial")
	List<DailyCount> getUserCountBeforeByDial(long before);

	/**
	 * Counts explicit tokens of apps and Fritz!Box (dongles excluded) that are active on at least one
	 * day of a statistics window, grouped by User-Agent product token, day of linking (at the
	 * earliest the window start) and day of the last contact.
	 *
	 * @param since The start of the window.
	 * @param before The end of the window (exclusive).
	 * @param lastContactBound The earliest last contact of a token still active at the window start.
	 */
	@Select("SELECT CASE WHEN LOCATE('/', USERAGENT) > 0 THEN SUBSTRING(USERAGENT, 1, LOCATE('/', USERAGENT) - 1) ELSE USERAGENT END AS agent, "
		+ "CAST(GREATEST(CREATED, #{since}) / 86400000 AS BIGINT) AS createdDay, "
		+ "CAST(LASTACCESS / 86400000 AS BIGINT) AS lastDay, "
		+ "COUNT(1) AS cnt "
		+ "FROM TOKENS WHERE NOT IMPLICIT AND CREATED < #{before} AND LASTACCESS > 0 AND LASTACCESS >= #{lastContactBound} "
		+ "AND USERAGENT <> 'PhoneBlock-Dongle' AND USERAGENT NOT LIKE 'PhoneBlock-Dongle/%' "
		+ "GROUP BY agent, createdDay, lastDay")
	List<DB.AgentUses> getActiveUsesByAgent(long since, long before, long lastContactBound);

	/**
	 * Reads all used explicit dongle tokens for the statistics, grouped by User-Agent, day of
	 * creation and day of the last contact.
	 *
	 * <p>
	 * Not limited to recent contacts: a device counts as linked since its earliest token.
	 * </p>
	 */
	@Select("SELECT USERAGENT, CAST(CREATED / 86400000 AS BIGINT) AS createdDay, "
		+ "CAST(LASTACCESS / 86400000 AS BIGINT) AS lastDay, MAX(LASTACCESS) AS lastAccess, COUNT(1) AS cnt "
		+ "FROM TOKENS WHERE NOT IMPLICIT AND LASTACCESS > 0 "
		+ "AND (USERAGENT = 'PhoneBlock-Dongle' OR USERAGENT LIKE 'PhoneBlock-Dongle/%') "
		+ "GROUP BY USERAGENT, createdDay, lastDay")
	List<DB.DongleTokens> getUsedDongleTokens();

	/**
	 * Counts cloud answering machines that are active on at least one day of a statistics window,
	 * grouped by day of creation (at the earliest the window start) and day of the last successful
	 * registration.
	 *
	 * @see #getActiveUsesByAgent(long, long, long)
	 */
	@Select("SELECT CAST(GREATEST(CREATED, #{since}) / 86400000 AS BIGINT) AS createdDay, "
		+ "CAST(LAST_SUCCESS / 86400000 AS BIGINT) AS lastDay, COUNT(1) AS cnt "
		+ "FROM ANSWERBOT_SIP WHERE CREATED < #{before} AND LAST_SUCCESS > 0 AND LAST_SUCCESS >= #{lastContactBound} "
		+ "GROUP BY createdDay, lastDay")
	List<DB.UseDays> getActiveAnswerbots(long since, long before, long lastContactBound);
	
	@Update("update ANSWERBOT_SIP set NEW_CALLS=NEW_CALLS + 1, CALLS_ACCEPTED=CALLS_ACCEPTED + 1, TALK_TIME=TALK_TIME + #{duration} where ID=#{id}")
	void recordCallSummary(long id, long duration);

	/** 
	 * Updates the retention policy for an answerbot.
	 */
	@Update("update ANSWERBOT_SIP set RETENTION_PERIOD=#{period} where ID=#{id}")
	void updateRetentionPolicy(long id, RetentionPeriod period);
	
	/** 
	 * Deletes call records older than the specified timestamp for a bot.
	 * 
	 * @param abId The answerbot ID
	 * @param cutoffTime Timestamp before which calls should be deleted
	 * @return Number of records deleted
	 */
	@Delete("delete from ANSWERBOT_CALLS where ABID=#{abId} and STARTED < #{cutoffTime}")
	int deleteCallsOlderThan(long abId, long cutoffTime);

}
