/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.io.IOException;
import java.text.NumberFormat;
import java.time.Instant;
import java.time.LocalDate;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.time.format.DateTimeParseException;
import java.time.format.FormatStyle;
import java.util.ArrayList;
import java.util.Currency;
import java.util.List;
import java.util.Locale;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBContribution;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.util.I18N;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;
import jakarta.servlet.http.HttpSession;

/**
 * {@link HttpServlet} searching for a contribution that was not automatically assigned to a user.
 *
 * <p>
 * Every result is reported to the user on the settings page in the contributions section (#527).
 * </p>
 */
@WebServlet(urlPatterns = AssignContributionServlet.PATH)
public class AssignContributionServlet extends HttpServlet {

	private static final Logger LOG = LoggerFactory.getLogger(AssignContributionServlet.class);

	public static final String CONTRIB_DATE = "contrib-date";
	public static final String CONTRIB_NAME = "contrib-name";

	/**
	 * URL path where to reach the {@link AssignContributionServlet}.
	 */
	public static final String PATH = "/assign-contribution";

	public static final String SECTION_CONTRIBUTIONS = "sec-contributions";

	/**
	 * Number of days before and after the given date that are searched, if there is no
	 * contribution on the given day itself.
	 */
	static final int TOLERANCE_DAYS = 5;

	/**
	 * The outcome of an attempt to assign a contribution.
	 */
	public enum Outcome {
		/**
		 * A contribution was found and assigned to the user.
		 */
		ASSIGNED(false),

		/**
		 * The contribution found is already assigned to the user.
		 */
		ALREADY_OWN(false),

		/**
		 * No matching contribution, or the matching contribution is assigned to another user.
		 */
		NOT_FOUND(true),

		/**
		 * More than one contribution matches.
		 */
		AMBIGUOUS(true),

		/**
		 * Neither name nor date was given.
		 */
		MISSING_NAME_AND_DATE(true),

		/**
		 * No name was given.
		 */
		MISSING_NAME(true),

		/**
		 * No date was given.
		 */
		MISSING_DATE(true),

		/**
		 * The given date cannot be parsed.
		 */
		INVALID_DATE(true),

		/**
		 * An e-mail address was given instead of the name of the account holder.
		 */
		EMAIL_AS_NAME(true),

		;

		private final boolean _warning;

		private Outcome(boolean warning) {
			_warning = warning;
		}

		/**
		 * Whether the message for this outcome is shown as warning.
		 */
		public boolean isWarning() {
			return _warning;
		}

		/**
		 * The key of the message in {@code Messages_*.properties}.
		 */
		public String messageKey() {
			return "contribution." + name().toLowerCase(Locale.ROOT).replace('_', '-');
		}
	}

	/**
	 * Result of {@link AssignContributionServlet#assignContribution(Users, long, String, String, ZoneId)}.
	 *
	 * @param outcome What happened.
	 * @param contribution The contribution that was assigned (or was already assigned to the user),
	 *        <code>null</code> for all other outcomes.
	 */
	public record Result(Outcome outcome, DBContribution contribution) {
		static Result of(Outcome outcome) {
			return new Result(outcome, null);
		}
	}

	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		showSettings(req, resp);
	}

	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String userName = LoginFilter.getAuthenticatedUser(req);
		if (userName == null) {
			showSettings(req, resp);
			return;
		}

		String name = req.getParameter(CONTRIB_NAME);
		String date = req.getParameter(CONTRIB_DATE);

		DB db = DBService.getInstance();

		Result result = null;
		try (SqlSession session = db.openSession()) {
			Users users = session.getMapper(Users.class);
			Long userIdOpt = users.getUserId(userName);

			if (userIdOpt != null) {
				result = assignContribution(users, userIdOpt.longValue(), name, date, ZoneId.systemDefault());
				if (result.outcome() == Outcome.ASSIGNED) {
					session.commit();
				}
			}
		}

		if (result != null) {
			HttpSession httpSession = req.getSession();
			httpSession.setAttribute("settingsMessage",
				message(I18N.getUserLanguage(req).locale, result, ZoneId.systemDefault()));
			if (result.outcome().isWarning()) {
				httpSession.setAttribute(SettingsServlet.SETTINGS_MESSAGE_WARNING, Boolean.TRUE);
			} else {
				httpSession.removeAttribute(SettingsServlet.SETTINGS_MESSAGE_WARNING);
			}
			httpSession.setAttribute(SettingsServlet.SETTINGS_MESSAGE_SECTION, SECTION_CONTRIBUTIONS);
		}

		showSettings(req, resp);
	}

	/**
	 * Searches the contribution described by the user and assigns it to the user, if it is found
	 * unambiguously.
	 *
	 * <p>
	 * The name must match the sender of the contribution in full, ignoring case and extra spaces. A
	 * contribution received on the given day wins. Only if there is none, the
	 * {@link #TOLERANCE_DAYS} before and after are searched. A contribution is assigned only if
	 * exactly one contribution that is not yet assigned matches. Contributions assigned to other
	 * users are ignored, so that the result is the same as if they did not exist.
	 * </p>
	 *
	 * <p>
	 * The caller must commit the session, if the outcome is {@link Outcome#ASSIGNED}.
	 * </p>
	 *
	 * @param users The DB mapper.
	 * @param userId The ID of the user searching.
	 * @param name The sender name as entered by the user.
	 * @param date The date of the transfer as entered by the user ({@code yyyy-MM-dd}).
	 * @param zone The time zone in which contribution dates are recorded.
	 */
	public static Result assignContribution(Users users, long userId, String name, String date, ZoneId zone) {
		boolean hasName = name != null && !name.isBlank();
		boolean hasDate = date != null && !date.isBlank();
		if (!hasName || !hasDate) {
			LOG.info("Missing information to assign contribution to user {}: name given={}, date given={}.", userId,
				hasName, hasDate);
			return Result.of(!hasName && !hasDate ? Outcome.MISSING_NAME_AND_DATE
				: (hasName ? Outcome.MISSING_DATE : Outcome.MISSING_NAME));
		}

		if (name.indexOf('@') >= 0) {
			LOG.info("E-mail address given as sender name to assign contribution to user {}.", userId);
			return Result.of(Outcome.EMAIL_AS_NAME);
		}

		LocalDate day;
		try {
			day = LocalDate.parse(date.strip());
		} catch (DateTimeParseException ex) {
			LOG.info("Invalid date received from user {} (length {}).", userId, date.length());
			return Result.of(Outcome.INVALID_DATE);
		}

		String sender = normalizeName(name);

		List<DBContribution> exact = users.searchContribution(sender, userId,
			startOf(day, zone), startOf(day.plusDays(1), zone));
		if (!exact.isEmpty()) {
			return decide(users, userId, exact, "exact");
		}

		List<DBContribution> near = users.searchContribution(sender, userId,
			startOf(day.minusDays(TOLERANCE_DAYS), zone), startOf(day.plusDays(TOLERANCE_DAYS + 1), zone));
		return decide(users, userId, near, "tolerance");
	}

	private static Result decide(Users users, long userId, List<DBContribution> candidates, String match) {
		List<DBContribution> unassigned = new ArrayList<>();
		DBContribution own = null;
		for (DBContribution candidate : candidates) {
			if (candidate.getUserId() == null) {
				unassigned.add(candidate);
			} else if (candidate.getUserId().longValue() == userId) {
				own = candidate;
			}
		}

		if (unassigned.size() == 1) {
			DBContribution contribution = unassigned.get(0);
			int cnt = users.assignContributionUser(contribution.getTx(), userId);
			if (cnt == 1) {
				users.addContribution(userId, contribution.getAmount());
				contribution.setUserId(userId);
				LOG.info("Assigned contribution {} to user {} ({} match).", contribution.getId(), userId, match);
				return new Result(Outcome.ASSIGNED, contribution);
			}

			// Assigned concurrently by somebody else.
			LOG.warn("Contribution {} was assigned concurrently, rejecting assign to user {}.", contribution.getId(), userId);
			return Result.of(Outcome.NOT_FOUND);
		}

		if (unassigned.size() > 1) {
			LOG.warn("No unique contribution found ({} unassigned matches, {} match) for user {}.",
				unassigned.size(), match, userId);
			return Result.of(Outcome.AMBIGUOUS);
		}

		if (own != null) {
			LOG.info("Contribution {} is already assigned to user {}.", own.getId(), userId);
			return new Result(Outcome.ALREADY_OWN, own);
		}

		LOG.info("No contribution found for user {}.", userId);
		return Result.of(Outcome.NOT_FOUND);
	}

	/**
	 * Normalizes a sender name the same way as the search does with the stored sender: lower case,
	 * no leading or trailing space, and single spaces between words.
	 */
	static String normalizeName(String name) {
		return name.strip().toLowerCase(Locale.ROOT).replaceAll("\\s+", " ");
	}

	private static long startOf(LocalDate day, ZoneId zone) {
		return day.atStartOfDay(zone).toInstant().toEpochMilli();
	}

	/**
	 * The message for the user that reports the given result.
	 */
	public static String message(Locale locale, Result result, ZoneId zone) {
		String key = result.outcome().messageKey();
		DBContribution contribution = result.contribution();
		if (contribution == null) {
			return I18N.getMessage(locale, key);
		}

		NumberFormat currency = NumberFormat.getCurrencyInstance(locale);
		currency.setCurrency(Currency.getInstance("EUR"));
		String amount = currency.format(contribution.getAmount() / 100.0);
		String received = DateTimeFormatter.ofLocalizedDate(FormatStyle.MEDIUM).withLocale(locale)
			.format(Instant.ofEpochMilli(contribution.getReceived()).atZone(zone).toLocalDate());
		// No MessageFormat: Apostrophes in translations (e.g. French "l'") would be swallowed.
		return I18N.getMessage(locale, key).replace("{0}", amount).replace("{1}", received);
	}

	private void showSettings(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		resp.sendRedirect(req.getContextPath() + SettingsServlet.PATH + "#" + SECTION_CONTRIBUTIONS);
	}

}
