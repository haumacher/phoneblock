/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import java.util.List;

import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Insert;
import org.apache.ibatis.annotations.Select;
import org.apache.ibatis.annotations.Update;

import de.haumacher.phoneblock.app.api.model.Rating;

/**
 * The ledger of the partner export {@code FEED_REPORTS} (see
 * <code>docs/plans/2026-11-23-partner-report-exchange-design.md</code>, issue #863).
 *
 * <p>
 * One row per (user, phone) of an exact personal block: the time of the last change
 * ({@code CHANGED}), whether the report was withdrawn ({@code DELETED}), and whether the partner
 * has received it ({@code DELIVERED}). The partner feed reads only this table.
 * </p>
 *
 * <p>
 * The write side is maintained at the chokepoints, so that no path can miss it:
 * {@link BlockList#addPersonalization(long, String, byte[], long)} and
 * {@link BlockList#removePersonalization(long, String, long)} (both mappers extend this interface),
 * the user comment writes of {@link SpamReports} ({@link SpamReports#addComment},
 * {@link SpamReports#updateUserComment}, {@link SpamReports#updateUserRating}) and
 * {@link DB#deleteUser(String)}. Imports never write a personal block and never a comment with a
 * user, so they never create a row.
 * </p>
 */
public interface FeedReports {

	/**
	 * A row of the export ledger, enriched with the user's rating and comment for the number (both
	 * <code>null</code>, if the user has no {@code COMMENTS} row for it, and always for a deletion).
	 */
	record FeedRow(long userId, String phone, long changed, boolean deleted, Rating rating, String comment) {}

	// ---- write side, only through the hooks named in the class comment ----

	/**
	 * Sets an existing row back to an active report changed at <code>now</code>.
	 */
	@Update("""
			update FEED_REPORTS set CHANGED = #{now}, DELETED = false
			where USERID = #{userId} and PHONE = #{phone}
			""")
	int feedReactivate(long userId, String phone, long now);

	/**
	 * Inserts a new, not yet delivered report. Conditional like
	 * {@link BlockList#addPersonalization(long, String, byte[], long)}.
	 */
	@Insert("""
			insert into FEED_REPORTS (USERID, PHONE, CHANGED, DELETED, DELIVERED)
			select v.USERID, v.PHONE, #{now}, false, false
			from (values (#{userId}, #{phone})) v (USERID, PHONE)
			where not exists (
				select 1 from FEED_REPORTS e where e.USERID = v.USERID and e.PHONE = v.PHONE
			)
			""")
	int feedInsert(long userId, String phone, long now);

	/**
	 * Records that the user blocked the number at <code>now</code>: creates the report, or sets a
	 * withdrawn one back to a report.
	 */
	default void feedReport(long userId, String phone, long now) {
		if (feedReactivate(userId, phone, now) == 0) {
			feedInsert(userId, phone, now);
		}
	}

	/**
	 * Records an edit (category or comment) of an active report, so that it is sent again.
	 */
	@Update("""
			update FEED_REPORTS set CHANGED = #{now}
			where USERID = #{userId} and PHONE = #{phone} and not DELETED
			""")
	int feedTouch(long userId, String phone, long now);

	/**
	 * Turns a delivered active report into a deletion at <code>now</code>.
	 */
	@Update("""
			update FEED_REPORTS set DELETED = true, CHANGED = #{now}
			where USERID = #{userId} and PHONE = #{phone} and DELIVERED and not DELETED
			""")
	int feedWithdrawDelivered(long userId, String phone, long now);

	/**
	 * Drops a report the partner never received.
	 */
	@Delete("""
			delete from FEED_REPORTS
			where USERID = #{userId} and PHONE = #{phone} and not DELIVERED
			""")
	int feedDropUndelivered(long userId, String phone);

	/**
	 * Records that the user removed the block at <code>now</code>: a delivered report becomes a
	 * deletion, an undelivered one is dropped (the partner never hears about it).
	 */
	default void feedWithdraw(long userId, String phone, long now) {
		feedWithdrawDelivered(userId, phone, now);
		feedDropUndelivered(userId, phone);
	}

	/**
	 * {@link #feedWithdrawDelivered(long, String, long)} for all reports of a user.
	 */
	@Update("""
			update FEED_REPORTS set DELETED = true, CHANGED = #{now}
			where USERID = #{userId} and DELIVERED and not DELETED
			""")
	int feedWithdrawUserDelivered(long userId, long now);

	/**
	 * {@link #feedDropUndelivered(long, String)} for all reports of a user.
	 */
	@Delete("delete from FEED_REPORTS where USERID = #{userId} and not DELIVERED")
	int feedDropUserUndelivered(long userId);

	/**
	 * Withdraws all reports of a user, whose account is deleted.
	 */
	default void feedWithdrawUser(long userId, long now) {
		feedWithdrawUserDelivered(userId, now);
		feedDropUserUndelivered(userId);
	}

	// ---- read side, partner feed ----

	/**
	 * The ledger rows changed in <code>[from, to)</code>, ordered by change time, a deletion before
	 * a report at the same time.
	 *
	 * <p>
	 * Active reports are selected only for numbers with at least <code>minVotes</code> community
	 * votes ({@code NUMBERS.VOTES}, all sources) at query time (corroboration filter), and joined
	 * with the newest {@code COMMENTS} row of the same user for the same number. Deletions are
	 * selected only with <code>includeDeleted</code>, without the vote filter.
	 * </p>
	 */
	@Select("""
			select f.USERID, f.PHONE, f.CHANGED, f.DELETED, c.RATING, c.COMMENT
			from FEED_REPORTS f
			left outer join NUMBERS n on n.PHONE = f.PHONE and not f.DELETED
			left outer join COMMENTS c on not f.DELETED and c.ID = (
				select c2.ID from COMMENTS c2
				where c2.USERID = f.USERID and c2.PHONE = f.PHONE
				order by c2.CREATED desc, c2.ID desc
				limit 1
			)
			where f.CHANGED >= #{from}
			and f.CHANGED < #{to}
			and (
				(not f.DELETED and n.VOTES >= #{minVotes})
				or (f.DELETED and #{includeDeleted})
			)
			order by f.CHANGED, f.DELETED desc, f.USERID, f.PHONE
			""")
	List<FeedRow> getFeedRows(long from, long to, int minVotes, boolean includeDeleted);

	/**
	 * Marks an active report as received by the partner.
	 */
	@Update("""
			update FEED_REPORTS set DELIVERED = true
			where USERID = #{userId} and PHONE = #{phone} and not DELETED
			""")
	int markDelivered(long userId, String phone);

	/**
	 * Removes the deletions changed before the given time.
	 */
	@Delete("delete from FEED_REPORTS where DELETED and CHANGED < #{before}")
	int pruneDeletions(long before);

}
