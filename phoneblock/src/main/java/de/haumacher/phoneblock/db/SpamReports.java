/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import java.util.ArrayList;
import java.util.Collection;
import java.util.List;
import java.util.Locale;
import java.util.Objects;
import java.util.Set;

import org.apache.ibatis.annotations.Arg;
import org.apache.ibatis.annotations.ConstructorArgs;
import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Insert;
import org.apache.ibatis.annotations.Select;
import org.apache.ibatis.annotations.Update;

import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.shared.Language;

/**
 * Interface for the spam report table.
 */
public interface SpamReports extends FeedReports {
	
	@Select("select max(UPDATED) from NUMBERS")
	Long getLastUpdate();
	
	@Insert("""
			insert into NUMBERS (PHONE, SHA1, VOTES, DOWN_VOTES, UP_VOTES, UPDATED, ADDED, LASTPING, HEAT, SPAM_EVIDENCE, LEGIT_EVIDENCE)
			values (#{phone}, #{hash}, #{votes}, CASEWHEN (#{votes} > 0, #{votes}, 0), CASEWHEN (#{votes} < 0, 0 - #{votes}, 0), #{now}, #{now}, #{now}, #{heatInc}, #{spamEvidenceInc}, #{legitEvidenceInc})
			""")
	void addReport(String phone, byte[] hash, int votes, long now,
		double heatInc, double spamEvidenceInc, double legitEvidenceInc);
	
	@Select("""
			select PHONE from NUMBERS where SHA1=#{hash}
			""")
	String resolvePhoneHash(byte[] hash);
	
	@Update("""
			update NUMBERS set
				VOTES = VOTES + #{delta},
				DOWN_VOTES = DOWN_VOTES + CASEWHEN(#{delta} > 0, #{delta}, 0),
				UP_VOTES = UP_VOTES + CASEWHEN(#{delta} < 0, 0 - #{delta}, 0),
				UPDATED = GREATEST(UPDATED, #{now}),
				LASTPING = GREATEST(LASTPING, #{now}),
				HEAT = HEAT + #{heatInc},
				SPAM_EVIDENCE = SPAM_EVIDENCE + #{spamEvidenceInc},
				LEGIT_EVIDENCE = LEGIT_EVIDENCE + #{legitEvidenceInc}
			where PHONE = #{phone}
			""")
	int addVote(String phone, int delta, long now,
		double heatInc, double spamEvidenceInc, double legitEvidenceInc);

	/**
	 * Stores the SHA1 hash, but only while the number is spam-visible (#300 privacy guard).
	 *
	 * <p>The SHA1 column is effectively a reverse-lookup (rainbow) table, so it must
	 * only exist for numbers that are classified as spam — i.e. while
	 * {@code SPAM_EVIDENCE > LEGIT_EVIDENCE}. (The privacy-aware hash-prefix lookup
	 * {@code getPhoneInfosByHashPrefix} applies a stricter "displayed votes ≥ 1" cut on
	 * top, so a handful of barely-spam numbers may retain a hash without being returned —
	 * harmless, they are still spam.) The guard is in the {@code WHERE} clause (not a
	 * {@code CASEWHEN} over a NULL branch, which confuses H2's type inference for the
	 * {@code byte[]} parameter). Pair with {@link #clearPhoneHashIfLegit} after every event
	 * that changed the evidence columns.</p>
	 */
	@Update("update NUMBERS set SHA1 = #{hash} where PHONE = #{phone} and SPAM_EVIDENCE > LEGIT_EVIDENCE")
	void setPhoneHashIfSpam(String phone, byte[] hash);

	/**
	 * Clears the SHA1 hash once the classification has decayed below legitimate (#300).
	 * Counterpart to {@link #setPhoneHashIfSpam}; together they keep the hash in lock-step
	 * with spam visibility regardless of which side the latest evidence fell on.
	 */
	@Update("update NUMBERS set SHA1 = null where PHONE = #{phone} and SPAM_EVIDENCE <= LEGIT_EVIDENCE")
	void clearPhoneHashIfLegit(String phone);
	
	@Insert("""
			insert into NUMBERS_LOCALE (PHONE, DIAL, SEARCHES, CALLS, VOTES, HEAT, SPAM_EVIDENCE, LASTACCESS)
			values (#{phone}, #{dialPrefix}, #{searches}, #{calls}, #{votes}, #{heatInc}, #{spamEvidenceInc}, #{now})
			""")
	int insertNumberLocalization(String phone, String dialPrefix, int searches, int calls, int votes,
		double heatInc, double spamEvidenceInc, long now);

	@Update("""
			update NUMBERS_LOCALE set
				SEARCHES = SEARCHES + #{searches},
				CALLS = CALLS + #{calls},
				VOTES = VOTES + #{votes},
				HEAT = HEAT + #{heatInc},
				SPAM_EVIDENCE = SPAM_EVIDENCE + #{spamEvidenceInc},
				LASTACCESS = #{now}
			where PHONE = #{phone} and DIAL = #{dialPrefix}
			""")
	int updateNumberLocalization(String phone, String dialPrefix, int searches, int calls, int votes,
		double heatInc, double spamEvidenceInc, long now);
	
	// ---- Periodic block-aggregation recompute (#300 follow-up) ----
	// The aggregation tables are no longer maintained incrementally; they are rebuilt from the
	// current NUMBERS evidence by DB.recomputeBlockAggregation. CNT means "currently spam members"
	// (for /10) resp. "total spam members" (for /100); a row exists only for a qualifying block.

	/**
	 * Groups all currently-spam numbers ({@code decode(SPAM−LEGIT) >= threshold}) by their /10
	 * prefix, returning per /10 the member count ({@code cnt}) and the summed projected evidence.
	 * {@code minNetRaw} is the projected raw threshold for the membership cut (computed in Java).
	 */
	@Select("""
			select SUBSTRING(PHONE, 1, LENGTH(PHONE) - 1) as prefix,
				CAST(COUNT(*) AS INTEGER) as cnt,
				SUM(HEAT) as heat,
				SUM(SPAM_EVIDENCE) as spamEvidence,
				SUM(LEGIT_EVIDENCE) as legitEvidence
			from NUMBERS
			where (SPAM_EVIDENCE - LEGIT_EVIDENCE) >= #{minNetRaw}
			group by SUBSTRING(PHONE, 1, LENGTH(PHONE) - 1)
			""")
	List<AggregationInfo> aggregateMembersByTen(double minNetRaw);

	/**
	 * Scoped variant of {@link #aggregateMembersByTen} for a single /100 block (its members grouped
	 * by /10), used by the per-vote incremental rebuild. The prefix range scan uses the PHONE index.
	 */
	@Select("""
			select SUBSTRING(PHONE, 1, LENGTH(PHONE) - 1) as prefix,
				CAST(COUNT(*) AS INTEGER) as cnt,
				SUM(HEAT) as heat,
				SUM(SPAM_EVIDENCE) as spamEvidence,
				SUM(LEGIT_EVIDENCE) as legitEvidence
			from NUMBERS
			where PHONE > #{p100} and PHONE < concat(#{p100}, 'Z')
				and (SPAM_EVIDENCE - LEGIT_EVIDENCE) >= #{minNetRaw}
			group by SUBSTRING(PHONE, 1, LENGTH(PHONE) - 1)
			""")
	List<AggregationInfo> aggregateMembersByTenForHundred(String p100, double minNetRaw);

	@Delete("delete from NUMBERS_AGGREGATION_10")
	void clearAggregation10();

	@Delete("delete from NUMBERS_AGGREGATION_100")
	void clearAggregation100();

	/**
	 * Clears the /10 rows of a single /100 block. Its /10 prefixes are {@code p100 + digit…}, but a
	 * member number one digit shorter than the rated number yields a /10 prefix equal to {@code p100}
	 * itself, so the lower bound must be inclusive ({@code >=}) — matching {@link #clearAggregation100ForHundred}.
	 * A strict {@code >} would leave that boundary row behind and {@link DB#writeBlocksFromTens} would
	 * then collide with it on re-insert (unique-key violation on PREFIX).
	 */
	@Delete("delete from NUMBERS_AGGREGATION_10 where PREFIX >= #{p100} and PREFIX < concat(#{p100}, 'Z')")
	void clearAggregation10ForHundred(String p100);

	/** Clears the /100 row(s) within a /100 block's prefix range (covers over-long-number buckets). */
	@Delete("delete from NUMBERS_AGGREGATION_100 where PREFIX >= #{p100} and PREFIX < concat(#{p100}, 'Z')")
	void clearAggregation100ForHundred(String p100);

	@Insert("""
			insert into NUMBERS_AGGREGATION_10 (PREFIX, CNT, SHA1, HEAT, SPAM_EVIDENCE, LEGIT_EVIDENCE)
			values (#{prefix}, #{cnt}, #{hash}, #{heat}, #{spamEvidence}, #{legitEvidence})
			""")
	int insertAggregation10Full(String prefix, int cnt, byte[] hash, double heat, double spamEvidence, double legitEvidence);

	// CNT mirrors MEMBERS so presence (CNT > 0) and the RangeMatch payload stay meaningful; the
	// explicit MEMBERS/TENS carry the spread×mass gate inputs (#300 follow-up).
	@Insert("""
			insert into NUMBERS_AGGREGATION_100 (PREFIX, CNT, SHA1, HEAT, SPAM_EVIDENCE, LEGIT_EVIDENCE, MEMBERS, TENS)
			values (#{prefix}, #{members}, #{hash}, #{heat}, #{spamEvidence}, #{legitEvidence}, #{members}, #{tens})
			""")
	int insertAggregation100Full(String prefix, int members, int tens, byte[] hash, double heat, double spamEvidence, double legitEvidence);

	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_10 where PREFIX = #{prefix}")
	AggregationInfo getAggregation10(String prefix);

	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_10 where SHA1 = #{hash}")
	AggregationInfo getAggregation10ByHash(byte[] hash);

	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_100 where SHA1 = #{hash}")
	AggregationInfo getAggregation100ByHash(byte[] hash);

	@Select("""
			select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_10
			where SHA1 >= #{low} and SHA1 < #{high} and CNT >= #{minCnt}
			""")
	List<AggregationInfo> getAggregation10ByHashPrefix(byte[] low, byte[] high, int minCnt);

	@Select("""
			select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_100
			where SHA1 >= #{low} and SHA1 < #{high} and CNT >= #{minCnt}
			""")
	List<AggregationInfo> getAggregation100ByHashPrefix(byte[] low, byte[] high, int minCnt);

	@Update("update NUMBERS_AGGREGATION_10 set SHA1 = #{hash} where PREFIX = #{prefix}")
	int updateAggregation10Hash(String prefix, byte[] hash);

	@Update("update NUMBERS_AGGREGATION_100 set SHA1 = #{hash} where PREFIX = #{prefix}")
	int updateAggregation100Hash(String prefix, byte[] hash);
	
	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_10")
	List<AggregationInfo> getAllAggregation10();

	/**
	 * Candidate 10-block aggregations: structural gate ({@code CNT >= minCnt})
	 * plus a spam-evidence lower bound ({@code SPAM_EVIDENCE >= minSpamEvidence}).
	 *
	 * <p>
	 * Since epic #300 the aggregation tables carry no per-row vote count; spam
	 * strength is the projected EMA in {@code SPAM_EVIDENCE}. The binary
	 * blocklist download wants wildcards whose <em>net</em> evidence (spam minus
	 * legit) clears the dongle's {@code min_range_votes}, but net evidence is
	 * not a clean indexed comparison. Net votes can never exceed spam votes, so
	 * {@code minSpamEvidence = projectedThreshold(minRange)} is a safe lower
	 * bound here (no false negatives); the exact net test runs in Java on the
	 * survivors. See
	 * {@link de.haumacher.phoneblock.db.DB#getCommunityBinarySources(int, long)}.
	 * </p>
	 */
	@Select("""
			select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_10
			where CNT >= #{minCnt} and SPAM_EVIDENCE >= #{minSpamEvidence}
			""")
	List<AggregationInfo> getAggregation10AboveThresholds(int minCnt, double minSpamEvidence);

	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_100 where PREFIX = #{prefix}")
	AggregationInfo getAggregation100(String prefix);

	@Select("select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_100")
	List<AggregationInfo> getAllAggregation100();

	/** Counterpart of {@link #getAggregation10AboveThresholds} for 100-blocks. */
	@Select("""
			select PREFIX, CNT, HEAT as heat, SPAM_EVIDENCE as spamEvidence, LEGIT_EVIDENCE as legitEvidence from NUMBERS_AGGREGATION_100
			where CNT >= #{minCnt} and SPAM_EVIDENCE >= #{minSpamEvidence}
			""")
	List<AggregationInfo> getAggregation100AboveThresholds(int minCnt, double minSpamEvidence);
	
	// #{minRawSpam} = maxRawSpam(1): only list related numbers that still show at least
	// one vote, not every row with a sliver of net evidence that rounds to 0 (#300).
	@Select("""
			SELECT s.PHONE FROM NUMBERS s
			WHERE s.PHONE > #{prefix}
			AND s.PHONE < concat(#{prefix}, 'Z')
			AND LENGTH(s.PHONE) = #{expectedLength}
			AND (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{minRawSpam}
			order by s.PHONE
			""")
	List<String> getRelatedNumbers(String prefix, int expectedLength, double minRawSpam);

	
	@Select("""
			select count(1) from NUMBERS
			where PHONE = #{phone}
			""")
	boolean isKnown(String phone);

	@Select("""
			select VOTES from NUMBERS
			where PHONE = #{phone}
			""")
	Integer getVotes(String phone);

	@Select("SELECT SUM(s.DOWN_VOTES) + SUM(s.UP_VOTES) FROM NUMBERS s")
	Integer getTotalVotes();
	
	@Select("SELECT SUM(s.SEARCHES) FROM NUMBERS s")
	Integer getTotalSearches();
	
	@Update("""
			update NUMBERS s
			set
				CALLS = CALLS + 1,
				s.UPDATED = greatest(s.UPDATED, #{now}),
				s.LASTPING = greatest(s.LASTPING, #{now}),
				s.HEAT = s.HEAT + #{heatInc},
				s.SPAM_EVIDENCE = s.SPAM_EVIDENCE + #{spamEvidenceInc}
			where
				PHONE = #{phone}
			""")
	int recordCall(String phone, long now, double heatInc, double spamEvidenceInc);
	
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			where UPDATED >= #{after} and (SPAM_EVIDENCE - LEGIT_EVIDENCE) >= #{minRawSpam}
			order by UPDATED desc
			""")
	List<DBNumberInfo> getLatestReports(long after, double minRawSpam);
	
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE from NUMBERS s
			where SPAM_EVIDENCE > LEGIT_EVIDENCE
			order by UPDATED desc
			limit #{limit}
			""")
	List<DBNumberInfo> getAll(int limit);
	
	// Trailing s.HEAT/SPAM_EVIDENCE/LEGIT_EVIDENCE columns engage the 19-argument
	// constructor of DBNumberInfo (confidence model, #334). Selects without those
	// columns continue to bind to the 16-arg constructor with EMAs defaulting to 0.
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			where s.PHONE = #{phone}
			""")
	DBNumberInfo getPhoneInfo(String phone);

	// USE INDEX (NUMBERS_SHA1_IDX) is essential: H2 has no column histograms,
	// so it estimates the SHA1 range scan pessimistically (~25-50 % of the
	// table) and otherwise picks an inferior index, scanning every
	// active row to filter SHA1 in memory (~60-150 ms per call, 15 k page
	// reads). Forced to NUMBERS_SHA1_IDX the same query touches ~10 rows
	// and 4 page reads. See issue #329.
	// The net-evidence filter uses the projected visibility threshold #{minRawSpam}
	// (= maxRawSpam(1)), not a bare SPAM_EVIDENCE > LEGIT_EVIDENCE: the latter lets
	// through numbers whose decoded net evidence rounds to 0 displayed votes, which
	// would surface as votes=0 entries in /check-prefix (#300). Keeps the result in
	// lock-step with DBNumberInfo.getVotes rounding.
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s USE INDEX (NUMBERS_SHA1_IDX)
			where s.SHA1 >= #{low} and s.SHA1 < #{high} and (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{minRawSpam}
			""")
	List<DBNumberInfo> getPhoneInfosByHashPrefix(byte[] low, byte[] high, double minRawSpam);
	
	@Select("""
			select #{prefix}, max(s.ADDED), max(s.UPDATED), max(s.LASTSEARCH), sum(s.CALLS), sum(s.VOTES), sum(s.LEGITIMATE), sum(s.PING), sum(s.POLL), sum(s.ADVERTISING), sum(s.GAMBLE), sum(s.FRAUD), sum(s.SEARCHES), max(s.LASTPING), sum(s.SPAM_EVIDENCE) as PUBLISHED_SPAM_EVIDENCE, sum(s.LEGIT_EVIDENCE) as PUBLISHED_LEGIT_EVIDENCE
			from NUMBERS s
			where
				s.PHONE > #{prefix}
				and s.PHONE < concat(#{prefix}, 'Z')
				and LENGTH(s.PHONE) = #{expectedLength}
			""")
	DBNumberInfo getPhoneInfoAggregate(String prefix, int expectedLength);
	
	// Skip decayed numbers whose displayed votes have faded to 0: the net
	// decoded evidence rounds to 0 once (SPAM_EVIDENCE - LEGIT_EVIDENCE) drops
	// below #{minRawSpam} = maxRawSpam(1) (the projected "displayed votes >= 1"
	// cutoff, in lock-step with DBNumberInfo.getVotes rounding). Plain
	// SPAM_EVIDENCE > LEGIT_EVIDENCE would still navigate to a number that shows
	// no votes. See #300.
	@Select("""
			select s.PHONE from NUMBERS s
			WHERE s.PHONE > #{phone}
			AND (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{minRawSpam}
			ORDER BY s.PHONE
			LIMIT 1
			""")
	String getNextPhone(String phone, double minRawSpam);

	@Select("""
			select s.PHONE from NUMBERS s
			WHERE s.PHONE < #{phone}
			AND (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{minRawSpam}
			ORDER BY s.PHONE DESC
			LIMIT 1
			""")
	String getPrevPhone(String phone, double minRawSpam);
	
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			ORDER BY s.VOTES DESC LIMIT #{cnt}
			""")
	List<DBNumberInfo> getTopSpammers(int cnt);
	
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			ORDER BY s.SEARCHES DESC LIMIT #{cnt}
			""")
	List<DBNumberInfo> getTopSearchesOverall(int cnt);
	
	// The net-evidence visibility filter (SPAM_EVIDENCE - LEGIT_EVIDENCE) is a
	// computed expression, so on its own it forces a full-table scan plus a
	// top-N ADDED sort over every (mostly faded) row. The leading
	// SPAM_EVIDENCE >= #{maxRawSpam} term is redundant for the result —
	// LEGIT_EVIDENCE is never negative, so the net filter already implies it —
	// but it is a plain column range that lets H2 seek the small set of visible
	// candidates through NUMBERS_SPAM_EVIDENCE_IDX and sort only those by ADDED.
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			WHERE SPAM_EVIDENCE >= #{maxRawSpam} AND (SPAM_EVIDENCE - LEGIT_EVIDENCE) >= #{maxRawSpam} AND ADDED > 0 ORDER BY ADDED DESC LIMIT 10
			""")
	List<DBNumberInfo> getLatestBlocklistEntries(double maxRawSpam);

	/**
	 * Heat-ranked blocklist (#336) — the top {@code limit} active spam numbers
	 * by current activity, for space-constrained clients (Fritz!Box phonebook,
	 * dongle local blocklist).
	 *
	 * <p>The visibility filter {@code SPAM_EVIDENCE >= maxRawSpam} (#342) is
	 * the decay-aware analogue of the old {@code VOTES >= minVotes} cut: the
	 * caller projects the configured {@code minVotes} threshold through
	 * {@link Ema#projectedThreshold} and the comparison happens against the
	 * raw EMA column, so the filter is index-backed and never calls
	 * {@code EXP()} per row. Heat decides the ordering within that set.</p>
	 */
	// Trailing HEAT/SPAM_EVIDENCE/LEGIT_EVIDENCE engage the 19-argument
	// DBNumberInfo constructor (#338) — toBlocklistEntry derives the displayed
	// `votes` from the decoded SPAM_EVIDENCE so blocklist consumers see the
	// same decay-aware semantic as the /api/check responses.
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE from NUMBERS s
			where (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{maxRawSpam}
			order by s.HEAT desc
			limit #{limit}
			""")
	List<DBNumberInfo> getBlocklistByHeat(double maxRawSpam, int limit);

	/**
	 * Dial-aware Heat-ranked blocklist (#340). Same shape as
	 * {@link #getBlocklistByHeat}, but ordered by the region-scoped Heat so the top-N reflects
	 * activity reported from the caller's region rather than a global mix.
	 *
	 * <p>{@code INNER JOIN} on {@code NUMBERS_LOCALE} drops numbers that have
	 * no signal in this dial at all — exactly the intended behaviour for a
	 * regional blocklist. The index {@code NUMBERS_LOCALE_HEAT_IDX} on
	 * {@code (DIAL, HEAT DESC)} backs the order-by; no {@code EXP()} per
	 * row, because every row in a given dial shares the same decay factor.</p>
	 */
	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE, s.HEAT, s.SPAM_EVIDENCE, s.LEGIT_EVIDENCE
			from NUMBERS_LOCALE l
			join NUMBERS s on s.PHONE = l.PHONE
			where l.DIAL = #{dial} and (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{maxRawSpam}
			order by l.HEAT desc
			limit #{limit}
			""")
	List<DBNumberInfo> getBlocklistByDialHeat(String dial, double maxRawSpam, int limit);

	/**
	 * Full blocklist for {@code /api/blocklist} (#342): the published state
	 * — bucket votes, dominant category and last activity all frozen at
	 * publication — filtered by the server-side visibility threshold. Reads
	 * only BLOCKLIST; the category/activity snapshot is denormalized (migration
	 * 43) so no per-row NUMBERS join is needed.
	 */
	@Select("""
			select b.PHONE, b.VOTES, b.LASTPING, b.CATEGORY
			from BLOCKLIST b
			where b.VOTES >= #{minVotes}
			order by b.PHONE
			""")
	List<DBBlocklistEntry> getBlocklist(int minVotes);
	
	/**
	 * Top searched spam numbers over a recent day window, ranked by their summed
	 * per-day search count (the status page's "today and yesterday" list). The
	 * count comes from {@code NUMBER_ACTIVITY}; the live {@code NUMBERS} row
	 * supplies the cumulative total, the last-search timestamp and the
	 * spam-visibility filter. A number that has gone quiet simply has no recent
	 * rows and drops out — there is no rotated counter left to freeze. Mapped by
	 * constructor position ({@link DBSearchInfo}): PHONE, window count, total,
	 * last-search.
	 *
	 * @param minDay lowest UTC epoch-day to include (inclusive).
	 */
	@Select("""
			select a.PHONE, cast(sum(a.SEARCHES) as int), s.SEARCHES, s.LASTSEARCH
			from NUMBER_ACTIVITY a join NUMBERS s on s.PHONE = a.PHONE
			where a.EPOCH_DAY >= #{minDay} and (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{minRawSpam}
			group by a.PHONE, s.SEARCHES, s.LASTSEARCH
			order by 2 desc
			limit #{limit}
			""")
	List<DBSearchInfo> getTopSearches(int minDay, double minRawSpam, int limit);
	
	/**
	 * Adds the given per-day increments to the {@code (number, day)} activity row,
	 * inserting it when absent. The single {@code MERGE} is atomic, so concurrent
	 * events for the same number and day accumulate without colliding.
	 *
	 * @param day UTC epoch-day (floor(epochMillis / 86400000)).
	 */
	@Update("""
			merge into NUMBER_ACTIVITY as t
			using (values (#{phone}, #{day}, #{searches}, #{calls}, #{votes})) as v(PHONE, EPOCH_DAY, SEARCHES, CALLS, VOTES)
				on t.PHONE = v.PHONE and t.EPOCH_DAY = v.EPOCH_DAY
			when matched then update set t.SEARCHES = t.SEARCHES + v.SEARCHES, t.CALLS = t.CALLS + v.CALLS, t.VOTES = t.VOTES + v.VOTES
			when not matched then insert (PHONE, EPOCH_DAY, SEARCHES, CALLS, VOTES) values (v.PHONE, v.EPOCH_DAY, v.SEARCHES, v.CALLS, v.VOTES)
			""")
	void mergeActivity(String phone, int day, int searches, int calls, int votes);

	/**
	 * Per-day activity rows for one number from {@code minDay} (inclusive, UTC
	 * epoch-day) onwards, ascending. Days without activity have no row; the caller
	 * fills the gaps with zero. Constructor-mapped ({@link DBDayActivity}):
	 * EPOCH_DAY, SEARCHES, CALLS, VOTES. The explicit {@code @ConstructorArgs} is
	 * required because the column names coincide with bean properties; without it
	 * MyBatis would auto-map by field reflection, which the Java module system
	 * blocks (the {@code db} package is not opened).
	 */
	@ConstructorArgs({
		@Arg(column = "EPOCH_DAY", javaType = int.class),
		@Arg(column = "SEARCHES", javaType = int.class),
		@Arg(column = "CALLS", javaType = int.class),
		@Arg(column = "VOTES", javaType = int.class),
	})
	@Select("""
			select a.EPOCH_DAY, a.SEARCHES, a.CALLS, a.VOTES from NUMBER_ACTIVITY a
			where a.PHONE = #{phone} and a.EPOCH_DAY >= #{minDay}
			order by a.EPOCH_DAY
			""")
	List<DBDayActivity> getNumberActivity(String phone, int minDay);

	/**
	 * Global per-day activity (search/call/vote increments summed across all
	 * numbers) from {@code minDay} (inclusive, UTC epoch-day) onwards, ascending.
	 * Each row is that day's activity directly — no baseline, no differencing — so
	 * first-appearance and sparse-number activity is counted in full.
	 * Constructor-mapped ({@link DBDayActivity}): EPOCH_DAY, SEARCHES, CALLS, VOTES.
	 */
	@ConstructorArgs({
		@Arg(column = "EPOCH_DAY", javaType = int.class),
		@Arg(column = "SEARCHES", javaType = int.class),
		@Arg(column = "CALLS", javaType = int.class),
		@Arg(column = "VOTES", javaType = int.class),
	})
	@Select("""
			select a.EPOCH_DAY, cast(sum(a.SEARCHES) as int) as SEARCHES, cast(sum(a.CALLS) as int) as CALLS, cast(sum(a.VOTES) as int) as VOTES from NUMBER_ACTIVITY a
			where a.EPOCH_DAY >= #{minDay}
			group by a.EPOCH_DAY
			order by a.EPOCH_DAY
			""")
	List<DBDayActivity> getGlobalActivity(int minDay);

	/**
	 * Retention prune: drops activity rows older than {@code minDay} (UTC
	 * epoch-day). Deltas are self-contained, so nothing has to survive as a
	 * baseline.
	 */
	@Delete("delete from NUMBER_ACTIVITY where EPOCH_DAY < #{minDay}")
	int deleteActivityBefore(int minDay);

	@Select(
		"""
		<script>
		select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE from NUMBERS s
		where s.PHONE in
		    <foreach item="item" index="index" collection="numbers" open="(" separator="," close=")">
		        #{item}
		    </foreach>
		</script>
		""")
	List<DBNumberInfo> getNumbers(Collection<String> numbers);

	@Select("""
			select s.PHONE, s.ADDED, s.UPDATED, s.LASTSEARCH, s.CALLS, s.VOTES, s.LEGITIMATE, s.PING, s.POLL, s.ADVERTISING, s.GAMBLE, s.FRAUD, s.SEARCHES, s.LASTPING, s.SPAM_EVIDENCE as PUBLISHED_SPAM_EVIDENCE, s.LEGIT_EVIDENCE as PUBLISHED_LEGIT_EVIDENCE from NUMBERS s
			""")
	List<DBNumberInfo> getReports();

	/**
	 * The published blocklist state (#342): bucket votes plus the activity
	 * class of the given region (where the spam reports come from, #340),
	 * both frozen at publication; tombstones excluded. Deterministic between
	 * sweeps — used by the CardDAV pipeline so the address-book ETag does not
	 * flap when the TTL-expired cache regenerates between two releases.
	 */
	@Select("""
			select b.PHONE, b.VOTES, coalesce(bl.HEAT, 0) as HEAT
			from BLOCKLIST b
			left join BLOCKLIST_LOCALE bl on bl.PHONE = b.PHONE and bl.DIAL = #{dial}
			where b.VOTES > 0
			""")
	List<DBBlocklistEntry> getPublishedReports(String dial);
	
	@Select("""
			select PHONE from WHITELIST
			""")
	Set<String> getWhiteList();
	
	@Select("""
			select count(1) from WHITELIST
			where PHONE = #{phone}
			""")
	boolean isWhiteListed(String phone);
	
	@Select("""
			select PHONE from NUMBERS
			where (SPAM_EVIDENCE - LEGIT_EVIDENCE) >= #{maxRawSpam}
			""")
	List<String> getBlockList(double maxRawSpam);

	// 'reported' = shows at least one vote but below the block threshold; 'blocked' = at or
	// above it. The lower bound is #{reportedFloor} = maxRawSpam(1), not a bare
	// SPAM_EVIDENCE > LEGIT_EVIDENCE, so numbers whose net evidence rounds to 0 votes are
	// counted as neither (#300).
	@Select("""
			SELECT CASE WHEN (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) < #{maxRawSpam} THEN 'reported' ELSE 'blocked' END state, COUNT(1) cnt FROM NUMBERS s
			where (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{reportedFloor}
			GROUP BY state
			ORDER BY state
			""")
	List<Statistics> getStatistics(double maxRawSpam, double reportedFloor);

	// Count of currently visible (blocked) numbers. The leading
	// SPAM_EVIDENCE >= #{maxRawSpam} is redundant with the net-evidence filter
	// (LEGIT_EVIDENCE is never negative) but lets H2 count through
	// NUMBERS_SPAM_EVIDENCE_IDX over just the visible set instead of
	// full-scanning NUMBERS — see getLatestBlocklistEntries for the same trick.
	@Select("""
			SELECT COUNT(1) FROM NUMBERS s
			WHERE s.SPAM_EVIDENCE >= #{maxRawSpam} AND (s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE) >= #{maxRawSpam}
			""")
	int getActiveBlocklistCount(double maxRawSpam);

	@Select("SELECT DIAL AS dial, COUNT(1) AS cnt FROM NUMBERS_LOCALE WHERE SPAM_EVIDENCE >= #{maxRawSpam} GROUP BY DIAL ORDER BY cnt DESC")
	List<DailyCount> getBlockedNumbersByCountry(double maxRawSpam);

	@Update("""
			update NUMBERS s
			set
				s.LEGITIMATE = s.LEGITIMATE + casewhen(#{rating}='A_LEGITIMATE', #{delta}, 0),
				s.PING = s.PING + casewhen(#{rating}='C_PING', #{delta}, 0),
				s.POLL = s.POLL + casewhen(#{rating}='D_POLL', #{delta}, 0),
				s.ADVERTISING = s.ADVERTISING + casewhen(#{rating}='E_ADVERTISING', #{delta}, 0),
				s.GAMBLE = s.GAMBLE + casewhen(#{rating}='F_GAMBLE', #{delta}, 0),
				s.FRAUD = s.FRAUD + casewhen(#{rating}='G_FRAUD', #{delta}, 0),
				s.UPDATED = greatest(s.UPDATED, #{now}),
				s.LASTPING = casewhen(#{delta} > 0, greatest(s.LASTPING, #{now}), s.LASTPING)
			where s.PHONE = #{phone}
			""")
	int updateRating(String phone, Rating rating, int delta, long now);

	@Update("""
			update NUMBERS s
			set
				s.SEARCHES = s.SEARCHES + 1,
				s.LASTSEARCH = GREATEST(s.LASTSEARCH, #{now}),
				s.LASTPING = GREATEST(s.LASTPING, #{now}),
				s.HEAT = s.HEAT + #{heatInc}
			where s.PHONE=#{phone}
			""")
	int incSearchCount(String phone, long now, double heatInc);

	@Select("""
			<script>
			select s.ID, s.PHONE, s.RATING, s.COMMENT, s.LOCALE, s.SERVICE, s.CREATED, s.UP, s.DOWN, s.USERID
			from COMMENTS s
			where s.PHONE=#{phone} and s.CLASSIFICATION &gt;= 0 and s.LOCALE in
			    <foreach item="item" index="index" collection="langs" open="(" separator="," close=")">
			        #{item}
			    </foreach>
			</script>
			""")
	List<DBUserComment> getComments(String phone, Collection<String> langs);

	@Select("""
			select s.ID, s.PHONE, s.RATING, s.COMMENT, s.LOCALE, s.SERVICE, s.CREATED, s.UP, s.DOWN, s.USERID
			from COMMENTS s
			where s.PHONE=#{phone} and s.CLASSIFICATION >= 0
			""")
	List<DBUserComment> getAnyComments(String phone);

	@Select("""
			<script>
			select s.ID, s.PHONE, s.RATING, s.COMMENT, s.LOCALE, s.SERVICE, s.CREATED, s.UP, s.DOWN, s.USERID
			from COMMENTS s
			where
				s.PHONE &gt; #{prefix}
				and s.PHONE &lt; concat(#{prefix}, 'Z')
				and LENGTH(s.PHONE) = #{expectedLength}
				and s.CLASSIFICATION &gt;= 0
				and s.LOCALE in
			    <foreach item="item" index="index" collection="langs" open="(" separator="," close=")">
			        #{item}
			    </foreach>
			</script>
			""")
	List<DBUserComment> getAllComments(String prefix, int expectedLength, Collection<String> langs);
	
	/**
	 * Adds a comment (or a rating-only row without text).
	 *
	 * <p>A row of a user (<code>userId</code> set) changes the category or comment of the user's
	 * report, so an active report in the partner export ledger is sent again (see
	 * {@link FeedReports}, #863). Imported comments have no user and never touch the ledger.</p>
	 */
	default void addComment(String id, String phone, Rating rating, String comment, String lang, String service, long created, Long userId) {
		insertComment(id, phone, rating, comment, lang, service, created, userId);
		if (userId != null) {
			feedTouch(userId.longValue(), phone, created);
		}
	}

	/**
	 * The plain insert of {@link #addComment(String, String, Rating, String, String, String, long, Long)}.
	 *
	 * <p>Never call directly: it bypasses the partner export ledger.</p>
	 */
	@Insert("""
			insert into COMMENTS (ID, PHONE, RATING, COMMENT, LOCALE, SERVICE, CREATED, USERID)
			values (#{id}, #{phone}, #{rating}, #{comment}, #{lang}, #{service}, #{created}, #{userId})
			""")
	void insertComment(String id, String phone, Rating rating, String comment, String lang, String service, long created, Long userId);

	/**
	 * Deletes an imported comment of the given source (e.g. a withdrawn partner report).
	 */
	@Delete("delete from COMMENTS where ID = #{id} and SERVICE = #{service} and USERID is null")
	int deleteServiceComment(String service, String id);

	@Select("select s.ID, s.PHONE, s.RATING, s.COMMENT, s.LOCALE, s.SERVICE, s.CREATED, s.UP, s.DOWN, s.USERID from COMMENTS s where USERID = #{userId} and PHONE = #{phone} limit 1")
	DBUserComment getUserComment(long userId, String phone);

	@Delete("delete from COMMENTS where USERID = #{userId} and PHONE = #{phone}")
	int deleteUserComments(long userId, String phone);

	/**
	 * Changes the comment of the user's rows for the number.
	 *
	 * <p>A changed comment sends an active report in the partner export ledger again (see
	 * {@link FeedReports}, #863).</p>
	 *
	 * @return The number of updated rows.
	 */
	default int updateUserComment(long userId, String phone, String comment, long now) {
		DBUserComment before = getUserComment(userId, phone);
		int updated = updateUserCommentText(userId, phone, comment);
		if (updated > 0 && (before == null || !Objects.equals(blankToNull(before.getComment()), blankToNull(comment)))) {
			feedTouch(userId, phone, now);
		}
		return updated;
	}

	/**
	 * The plain update of {@link #updateUserComment(long, String, String, long)}.
	 *
	 * <p>Never call directly: it bypasses the partner export ledger.</p>
	 */
	@Update("update COMMENTS set COMMENT = #{comment} where USERID = #{userId} and PHONE = #{phone}")
	int updateUserCommentText(long userId, String phone, String comment);

	/**
	 * Changes the rating of the user's rows for the number.
	 *
	 * <p>A changed rating sends an active report in the partner export ledger again (see
	 * {@link FeedReports}, #863).</p>
	 *
	 * @return The number of updated rows.
	 */
	default int updateUserRating(long userId, String phone, Rating rating, long now) {
		DBUserComment before = getUserComment(userId, phone);
		int updated = updateUserRatingValue(userId, phone, rating);
		if (updated > 0 && (before == null || before.getRating() != rating)) {
			feedTouch(userId, phone, now);
		}
		return updated;
	}

	/**
	 * The plain update of {@link #updateUserRating(long, String, Rating, long)}.
	 *
	 * <p>Never call directly: it bypasses the partner export ledger.</p>
	 */
	@Update("update COMMENTS set RATING = #{rating} where USERID = #{userId} and PHONE = #{phone}")
	int updateUserRatingValue(long userId, String phone, Rating rating);

	private static String blankToNull(String text) {
		return text == null || text.isBlank() ? null : text.strip();
	}

	@Select("""
			<script>
			select s.PHONE, s.COMMENT, s.RATING
			from COMMENTS s
			where s.USERID = #{userId}
			and s.PHONE in
			<foreach item="item" index="index" collection="phones" open="(" separator="," close=")">
				#{item}
			</foreach>
			</script>
			""")
	List<DBPhoneComment> getUserComments(long userId, Collection<String> phones);

	@Update("update COMMENTS s set s.UP = s.UP + #{up}, s.DOWN = s.DOWN + #{down} where s.ID = #{id}")
	int updateCommentVotes(String id, int up, int down);
	
	@Select("select s.LASTMETA from NUMBERS s where s.PHONE=#{phone}")
	Long getLastMetaSearch(String phone);
	
	/**
	 * Sets the LASTMETA timestamp, if the last meta search is older than the given limit.
	 *
	 * @return The number of updated rows. 0, if a concurrent request already claimed the
	 *         search.
	 */
	@Update("update NUMBERS s set s.LASTMETA=#{now} where s.PHONE=#{phone} and s.LASTMETA < #{olderThan}")
	int claimMetaSearch(String phone, long now, long olderThan);

	/**
	 * Atomically inserts or updates the LASTMETA timestamp for a phone number.
	 *
	 * <p>Uses H2's MERGE KEY syntax to avoid race conditions when multiple requests
	 * search for the same number simultaneously. This is atomic and will never fail
	 * with duplicate key violations.</p>
	 *
	 * <p>Note: In a race condition, ADDED may be overwritten by the second request,
	 * but since both requests happen at nearly the same time, this is acceptable.</p>
	 */
	// No SHA1 here: a meta-search placeholder row carries no spam evidence yet, so it must
	// not enter the reverse-lookup table (#300). The hash is populated later by
	// updatePhoneHashVisibility once an actual spam signal arrives.
	@Insert("MERGE INTO NUMBERS (PHONE, ADDED, LASTMETA) KEY (PHONE) VALUES (#{phone}, #{now}, #{now})")
	void mergeLastMetaSearch(String phone, long now);
	
	/**
	 * The summary of the given number in the given language (#160).
	 *
	 * <p>
	 * There is no fallback to another language: if the number has no summary in the given
	 * language, the result is {@code null}. The tags of a language and its fallbacks mean the
	 * same, e.g. {@code en-US} and {@code en}.
	 * </p>
	 *
	 * @param phone The phone ID.
	 * @param lang The language of the page, {@code null} for none.
	 */
	default String getSummary(String phone, Language lang) {
		if (lang == null) {
			return null;
		}
		List<String> langs = new ArrayList<>();
		langs.add(lang.tag);
		for (Locale fallback : lang.fallbacks) {
			langs.add(fallback.toLanguageTag());
		}
		return getSummaryIn(phone, lang.tag, langs);
	}

	/**
	 * The summary of the given number in one of the given equivalent language tags, preferring
	 * the exact tag.
	 */
	@Select("""
		<script>
		select COMMENT from SUMMARY s where s.PHONE = #{phone} and s.LANG in
		    <foreach item="item" collection="langs" open="(" separator="," close=")">#{item}</foreach>
		order by case when s.LANG = #{tag} then 0 else 1 end
		limit 1
		</script>
		""")
	String getSummaryIn(String phone, String tag, Collection<String> langs);
	
	@Insert("INSERT INTO SUMMARY (PHONE, LANG, COMMENT, CREATED) VALUES (#{phone}, #{lang}, #{comment}, #{created})")
	void insertSummary(String phone, String lang, String comment, Long created);
	
	@Update("UPDATE SUMMARY SET COMMENT = #{comment}, CREATED = #{created} WHERE PHONE = #{phone} AND LANG = #{lang}")
	int updateSummary(String phone, String lang, String comment, Long created);

	/**
	 * Publication sweep, addition/upgrade half (#342): merges the live
	 * visibility state into the BLOCKLIST table, quantized to vote buckets.
	 *
	 * <p>The source select picks every number whose live net evidence reaches
	 * the lowest bucket and computes its current bucket floor (2, 4, 10, 20,
	 * 50, 100). A BLOCKLIST row is written only when the bucket <em>changed</em>
	 * — numbers drifting inside their bucket cause no write at all, which is
	 * what keeps the H2 page churn of a sweep proportional to actual bucket
	 * flips. The redundant {@code SPAM_EVIDENCE >= t2} predicate makes the
	 * candidate scan an index range on {@code NUMBERS_SPAM_EVIDENCE_IDX}
	 * (legit evidence is non-negative, so it is a true superset).</p>
	 *
	 * <p>The bucket thresholds are per-sweep constants:
	 * {@code tN = DB.maxRawSpamAt(now, N)}.</p>
	 *
	 * @return number of rows inserted or updated — bucket flips only.
	 */
	@Update("""
		merge into BLOCKLIST b
		using (
			select s.PHONE,
				CASE WHEN s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t100} THEN 100
				     WHEN s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t50} THEN 50
				     WHEN s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t20} THEN 20
				     WHEN s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t10} THEN 10
				     WHEN s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t4} THEN 4
				     ELSE 2 END as VOTES,
				-- Dominant category, frozen here so the sync reads need no live
				-- NUMBERS join. Mirrors DB.dominantCategory: argmax with tie
				-- priority FRAUD > GAMBLE > ADVERTISING > POLL > PING, B_MISSED
				-- when all counters are zero (the all-zero guard must be first).
				CASE WHEN s.FRAUD = 0 AND s.GAMBLE = 0 AND s.ADVERTISING = 0 AND s.POLL = 0 AND s.PING = 0 THEN 'B_MISSED'
				     WHEN s.FRAUD       >= s.GAMBLE AND s.FRAUD >= s.ADVERTISING AND s.FRAUD >= s.POLL AND s.FRAUD >= s.PING THEN 'G_FRAUD'
				     WHEN s.GAMBLE      >= s.ADVERTISING AND s.GAMBLE >= s.POLL AND s.GAMBLE >= s.PING THEN 'F_GAMBLE'
				     WHEN s.ADVERTISING >= s.POLL AND s.ADVERTISING >= s.PING THEN 'E_ADVERTISING'
				     WHEN s.POLL        >= s.PING THEN 'D_POLL'
				     ELSE 'C_PING' END as CATEGORY,
				s.LASTPING as LASTPING
			from NUMBERS s
			where s.SPAM_EVIDENCE >= #{t2} and s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t2}
		) n on b.PHONE = n.PHONE
		when matched and b.VOTES <> n.VOTES then update set
			VOTES = n.VOTES, VERSION = #{version}, CATEGORY = n.CATEGORY, LASTPING = n.LASTPING
		when not matched then insert (PHONE, VOTES, VERSION, CATEGORY, LASTPING)
			values (n.PHONE, n.VOTES, #{version}, n.CATEGORY, n.LASTPING)
		""")
	int publishBlocklistUpdates(long version,
		double t2, double t4, double t10, double t20, double t50, double t100);

	/**
	 * Publication sweep, removal half (#342): tombstones every published
	 * number whose live net evidence dropped below the lowest bucket —
	 * whether by decay or by legitimate votes. The scan runs over the small
	 * BLOCKLIST table with a primary-key probe into NUMBERS per row.
	 *
	 * @return number of rows tombstoned.
	 */
	@Update("""
		update BLOCKLIST b set VOTES = 0, VERSION = #{version}
		where b.VOTES > 0
		  and not exists (select 1 from NUMBERS s
		      where s.PHONE = b.PHONE and s.SPAM_EVIDENCE - s.LEGIT_EVIDENCE >= #{t2})
		""")
	int publishBlocklistRemovals(long version, double t2);

	/**
	 * Publication sweep, per-region activity half (#340/#342): merges the
	 * log4 class of the decoded {@code NUMBERS_LOCALE.HEAT} into
	 * BLOCKLIST_LOCALE for every currently visible BLOCKLIST entry. The
	 * region is where the spam <em>reports</em> come from, not where the
	 * number originates — CardDAV ranks its capped per-region lists by this
	 * class. Writes only class flips; pure decay costs one class per two
	 * Heat half-lives (~4 weeks). Classes below 1 stay absent (rank 0);
	 * published rows decaying there are updated to 0 and swept by
	 * {@link #cleanupBlocklistLocale} once the number itself drops off.
	 *
	 * @return number of rows inserted or updated — class flips only.
	 */
	@Update("""
		merge into BLOCKLIST_LOCALE bl
		using (
			select l.PHONE, l.DIAL,
				CASE WHEN l.HEAT * #{heatDecode} < 1 THEN 0
				     ELSE CAST(FLOOR(LN(l.HEAT * #{heatDecode}) / LN(4)) AS INTEGER) END as HEAT
			from NUMBERS_LOCALE l
			join BLOCKLIST b on b.PHONE = l.PHONE
			where b.VOTES > 0
		) n on bl.PHONE = n.PHONE and bl.DIAL = n.DIAL
		when matched and bl.HEAT <> n.HEAT then update set HEAT = n.HEAT
		when not matched and n.HEAT > 0 then insert (PHONE, DIAL, HEAT)
			values (n.PHONE, n.DIAL, n.HEAT)
		""")
	int publishBlocklistLocale(double heatDecode);

	/**
	 * Removes the per-region rows of numbers that are no longer visible
	 * (tombstoned or pruned). Pure housekeeping — invisible numbers are
	 * filtered before ranking, so this never changes published content.
	 */
	@Delete("""
		delete from BLOCKLIST_LOCALE bl
		where not exists (select 1 from BLOCKLIST b
		    where b.PHONE = bl.PHONE and b.VOTES > 0)
		""")
	int cleanupBlocklistLocale();

	/**
	 * Removes tombstones that every client has had ample time to pick up.
	 *
	 * <p>The caller derives {@code maxVersion} from the pruning watermark
	 * (see {@code DB.publishBlocklist}): a property pair recording "version V
	 * existed at time T" proves every tombstone with {@code VERSION <= V} to
	 * be at least as old as T — no per-row timestamp needed. Incremental sync
	 * is forced to a full sync at least monthly, so an old tombstone only
	 * occupies space.</p>
	 */
	@Delete("delete from BLOCKLIST where VOTES = 0 and VERSION <= #{maxVersion}")
	int pruneBlocklistTombstones(long maxVersion);

	/**
	 * Gets all blocklist changes since the given version (#342).
	 *
	 * <p>Returns the frozen published state: bucket votes, dominant category and
	 * the activity timestamp as of publication. Tombstones ({@code votes = 0})
	 * signal removals. Reads only BLOCKLIST — the category and activity are
	 * denormalized columns (migration 43), so this hot incremental-sync path no
	 * longer joins the wide NUMBERS table once per row. The category is frozen
	 * at publication (refreshed on the next vote-bucket flip), consistent with
	 * the already-frozen votes; it only colors the entry's rating.</p>
	 */
	@Select("""
		select b.PHONE, b.VOTES, b.LASTPING, b.CATEGORY
		from BLOCKLIST b
		where b.VERSION > #{sinceVersion}
		order by b.VERSION, b.PHONE
		""")
	List<DBBlocklistEntry> getBlocklistChangesSince(long sinceVersion);

	/**
	 * Selects the next batch of faded numbers (#341), see {@code DB.deleteFadedNumbers}.
	 *
	 * <p>Keyset scan along the primary key: each batch starts after the last number of the
	 * previous one, so the whole cleanup reads {@code NUMBERS} once, even though numbers that are
	 * kept (comment, personal list) stay in the table.</p>
	 *
	 * @param after The last number of the previous batch, {@code ""} for the first one.
	 * @param maxEvidence Projected threshold both evidence columns must be below.
	 * @param maxHeat Projected threshold {@code HEAT} must be below.
	 * @param limit The batch size.
	 */
	@Select("""
		select n.PHONE from NUMBERS n
		where n.PHONE > #{after}
		  and n.SPAM_EVIDENCE < #{maxEvidence} and n.LEGIT_EVIDENCE < #{maxEvidence}
		  and n.HEAT < #{maxHeat}
		  and not exists (select 1 from COMMENTS c where c.PHONE = n.PHONE)
		  and not exists (select 1 from PERSONALIZATION p where p.PHONE = n.PHONE)
		order by n.PHONE
		limit #{limit}
		""")
	List<String> getFadedNumbers(String after, double maxEvidence, double maxHeat, int limit);

	/**
	 * Deletes the given numbers, if they are still faded (#341).
	 *
	 * <p>The conditions of {@link #getFadedNumbers(String, double, double, int)} are checked again,
	 * so that a number that received a vote, a comment or a personal entry since its selection
	 * is kept.</p>
	 */
	@Delete("""
		<script>
		delete from NUMBERS n
		where n.PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		  and n.SPAM_EVIDENCE &lt; #{maxEvidence} and n.LEGIT_EVIDENCE &lt; #{maxEvidence}
		  and n.HEAT &lt; #{maxHeat}
		  and not exists (select 1 from COMMENTS c where c.PHONE = n.PHONE)
		  and not exists (select 1 from PERSONALIZATION p where p.PHONE = n.PHONE)
		</script>
		""")
	int deleteFadedNumbers(Collection<String> phones, double maxEvidence, double maxHeat);

	/**
	 * Those of the given numbers that have a {@code NUMBERS} row.
	 */
	@Select("""
		<script>
		select PHONE from NUMBERS where PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		</script>
		""")
	List<String> getExistingNumbers(Collection<String> phones);

	/**
	 * Deletes the per-region rows of the given numbers.
	 */
	@Delete("""
		<script>
		delete from NUMBERS_LOCALE where PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		</script>
		""")
	int deleteNumbersLocale(Collection<String> phones);

	/**
	 * Deletes the per-day activity rows of the given numbers.
	 */
	@Delete("""
		<script>
		delete from NUMBER_ACTIVITY where PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		</script>
		""")
	int deleteNumberActivity(Collection<String> phones);

	/**
	 * Deletes the comment summaries of the given numbers, in all languages.
	 */
	@Delete("""
		<script>
		delete from SUMMARY where PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		</script>
		""")
	int deleteSummaries(Collection<String> phones);

	/**
	 * Deletes the FTC provenance rows of the given numbers.
	 *
	 * @param phones The numbers in international format ({@code +1...}), the key of
	 *        {@code FTC_REPORTS}, not the phone ID.
	 */
	@Delete("""
		<script>
		delete from FTC_REPORTS where PHONE in
		    <foreach item="item" collection="phones" open="(" separator="," close=")">#{item}</foreach>
		</script>
		""")
	int deleteFtcReports(Collection<String> phones);

}
