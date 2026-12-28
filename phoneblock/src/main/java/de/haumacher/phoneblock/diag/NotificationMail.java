/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.text.DateFormat;
import java.util.ArrayList;
import java.util.Collection;
import java.util.Comparator;
import java.util.Date;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import org.jsoup.Jsoup;

import de.haumacher.phoneblock.app.SettingsServlet;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DongleNames;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.mail.MailServiceImpl;
import de.haumacher.phoneblock.mail.MailTemplateEngine;
import de.haumacher.phoneblock.shared.Language;

/**
 * The mail telling a user about all their problems, with one section for each kind of problem.
 *
 * @param lang The language tag of the texts.
 * @param subject The subject, taken from the title of the body: that of the problem, or a common one for
 *        several kinds of problems.
 * @param html The body.
 */
public record NotificationMail(String lang, String subject, String html) {

	private static final String TEMPLATE = "notification-mail";

	/** Longest list of dongles in a mail. */
	private static final int MAX_DONGLES = 10;

	/**
	 * Renders the mail for the given problems of a user.
	 *
	 * <p>
	 * A dongle is called by the name its user gave it. If one without a name is concerned and the user
	 * has several, the mail lists them all with their last contact, so that the user finds out which
	 * one it is.
	 * </p>
	 *
	 * @param tokens The tokens of all dongles of the user, see {@link DiagnosticsMapper#dongleTokens(String)}.
	 */
	static NotificationMail compose(UserSettings user, Map<ProblemCheck, List<Problem>> problems,
			Collection<UserDongle> tokens) {
		Language language = Language.fromTag(user.getLang());
		DateFormat day = DateFormat.getDateInstance(DateFormat.LONG, language.locale);
		DateFormat time = DateFormat.getDateTimeInstance(DateFormat.DEFAULT, DateFormat.DEFAULT, language.locale);
		Map<String, UserDongle> dongles = byDevice(tokens);

		// The values are looked up by name in the template.
		Map<String, List<Map<String, String>>> sections = new HashMap<>();
		boolean unnamed = false;
		for (Map.Entry<ProblemCheck, List<Problem>> entry : problems.entrySet()) {
			List<Map<String, String>> section = new ArrayList<>();
			for (Problem problem : entry.getValue()) {
				UserDongle dongle = dongles.get(problem.originId());
				unnamed |= dongle != null && !dongle.hasName();

				long lastContact = dongle == null ? problem.lastContact() : dongle.getLastAccess();
				Map<String, String> values = new HashMap<>();
				values.put("id", problem.originId());
				values.put("dongle", describe(dongles, problem.originId()));
				values.put("message", problem.message());
				values.put("lastDay", lastContact == 0 ? null : day.format(new Date(lastContact)));
				values.put("lastTime", lastContact == 0 ? null : time.format(new Date(lastContact)));
				section.add(values);
			}
			sections.put(entry.getKey().name(), section);
		}

		Map<String, Object> variables = MailServiceImpl.buildVariables(user);
		variables.put("name", DB.toDisplayName(user.getDisplayName()));
		variables.put("problems", sections);
		variables.put("optOut", variables.get("settings") + "#" + SettingsServlet.SECTION_MAIL_NOTIFICATIONS);
		variables.put("dongles", unnamed && dongles.size() > 1 ? list(dongles, day) : List.of());
		String html = MailTemplateEngine.getInstance().processTemplate(language, TEMPLATE, variables);
		return new NotificationMail(language.tag, Jsoup.parse(html).title(), html);
	}

	/** The dongles by device ID, with the name and the last contact of all their tokens. */
	private static Map<String, UserDongle> byDevice(Collection<UserDongle> tokens) {
		Map<String, UserDongle> result = new LinkedHashMap<>();
		for (UserDongle token : tokens) {
			UserDongle dongle = result.putIfAbsent(token.getDeviceId(), token);
			if (dongle != null) {
				if (!dongle.hasName()) {
					dongle.setLabel(token.getLabel());
				}
				dongle.setLastAccess(Math.max(dongle.getLastAccess(), token.getLastAccess()));
			}
		}
		return result;
	}

	/** The name of a dongle, or its ID if it has none or if another one has the same name. */
	private static String describe(Map<String, UserDongle> dongles, String deviceId) {
		UserDongle dongle = dongles.get(deviceId);
		if (dongle == null) {
			return "(ID " + deviceId + ")";
		}
		String id = "(ID " + dongle.shortId() + ")";
		if (!dongle.hasName()) {
			return id;
		}
		String name = "\"" + dongle.getLabel() + "\"";
		boolean unique = dongles.values().stream().filter(other -> dongle.getLabel().equals(other.getLabel())).count() == 1;
		return unique ? name : name + " " + id;
	}

	private static List<String> list(Map<String, UserDongle> dongles, DateFormat day) {
		return dongles.entrySet().stream()
			.filter(entry -> entry.getValue().getLastAccess() > 0)
			.sorted(Comparator.comparingLong(entry -> -entry.getValue().getLastAccess()))
			.limit(MAX_DONGLES)
			.map(entry -> (entry.getValue().hasName() ? "" : DongleNames.DEFAULT + " ")
				+ describe(dongles, entry.getKey()) + ": " + day.format(new Date(entry.getValue().getLastAccess())))
			.toList();
	}
}
