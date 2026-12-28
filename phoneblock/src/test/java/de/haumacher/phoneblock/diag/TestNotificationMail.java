/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import org.jsoup.Jsoup;
import org.jsoup.nodes.Document;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.mail.MailTexts;
import de.haumacher.phoneblock.shared.Language;

/**
 * Tests the texts of the {@link NotificationMail} in all languages.
 */
public class TestNotificationMail {

	/** 2027-01-15. */
	private static final long LAST_CONTACT = 1_800_000_000_000L;

	private static final String SETTINGS = "https://phoneblock.net/phoneblock/settings";
	private static final String OPT_OUT = "/settings#myMailNotifications";

	private static final List<ProblemCheck> CHECKS = NotificationService.checks(name -> true, 3, 10);

	/** Each kind of mail has its own subject, all values, and the hint how to turn it off. */
	@Test
	void testEachKind() {
		for (Language language : Language.all()) {
			Set<String> subjects = new HashSet<>();
			for (ProblemCheck check : CHECKS) {
				String context = language + "/" + check.name();
				NotificationMail mail = compose(language, Map.of(check, List.of(problem("device-1"))), dongle("device-1", "Oma"));
				subjects.add(mail.subject());
				checkFrame(context, mail);

				Document html = Jsoup.parse(mail.html());
				assertEquals(0, html.select("h3").size(), context);
				assertEquals(0, html.select("li").size(), context);

				String text = latinDigits(html.text());
				switch (check.name()) {
					case "address-book" -> assertTrue(text.contains("user-1") && text.contains("2027"), context + ": " + text);
					case "answerbot-disabled" -> assertTrue(text.contains("user-1") && text.contains("device-1")
						&& text.contains("408 <Timeout>") && text.contains("2027"), context + ": " + text);
					case "dongle-silent" -> assertTrue(text.contains("\"Oma\"") && text.contains("2027"), context + ": " + text);
					default -> assertTrue(text.contains("\"Oma\""), context + ": " + text);
				}
			}
			assertEquals(CHECKS.size(), subjects.size(), language + ": " + subjects);
		}
	}

	/** All sections, a list of all dongles, and a name with HTML in it. */
	@Test
	void testAllKinds() {
		String name = "<img src=x> & \"Co\"";
		for (Language language : Language.all()) {
			Map<ProblemCheck, List<Problem>> problems = new LinkedHashMap<>();
			CHECKS.forEach(check -> problems.put(check, List.of(problem("device-1"), problem("device-2"))));
			NotificationMail mail = compose(language, problems, dongle("device-1", name), dongle("device-2", "PhoneBlock-Dongle"));
			checkFrame(language.tag, mail);

			assertTrue(mail.html().contains("&lt;img src=x&gt; &amp; &quot;Co&quot;"), mail.html());
			Document html = Jsoup.parse(mail.html());
			assertEquals(1, html.select("img").size(), language + ": only the logo");
			assertEquals(2, html.select("li").size(), language.tag);
			assertEquals(1, html.select("a[href=" + SETTINGS + "#myAPIKeys]").size(), language.tag);

			String text = latinDigits(MailTexts.plainText(mail.html()));
			assertEquals(2, text.lines().filter(line -> line.startsWith("- ") && line.contains("2027")).count(), text);
			assertTrue(text.replace('\n', ' ').contains(name), text);
		}
	}

	/** A user who never fetched the address book is told so, instead of an empty date. */
	@Test
	void testNeverFetched() {
		Set<String> texts = new HashSet<>();
		for (Language language : Language.all()) {
			NotificationMail mail = compose(language,
				Map.of(CHECKS.get(1), List.of(new Problem("user-1", "user-1", 0, null, false))));
			assertFalse(Jsoup.parse(mail.html()).text().contains("1970"), mail.html());
			assertEquals(1, Jsoup.parse(mail.html()).select("code").size(), language + ": only the user name");
			texts.add(mail.html());
		}
		assertEquals(Language.all().length, texts.size());
	}

	/** What every mail has, in the HTML and in the text part. */
	private static void checkFrame(String context, NotificationMail mail) {
		assertFalse(mail.html().contains("th:") || mail.html().contains("${"), context + ": " + mail.html());
		Document html = Jsoup.parse(mail.html());
		assertEquals(1, html.select("title").size(), context);
		assertFalse(mail.subject().isBlank(), context);
		assertEquals(1, html.select("h2").size(), context);
		assertTrue(html.select("h2").text().contains("Max Muster"), context + ": legacy display name");

		assertEquals(1, html.select("a[href$=" + OPT_OUT + "]").size(), context);
		String hint = html.select("a[href$=" + OPT_OUT + "]").parents().first().text();
		assertTrue(hint.length() > OPT_OUT.length() + 45, context + ": " + hint);

		String text = MailTexts.plainText(mail.html()).replace('\n', ' ');
		assertTrue(text.contains(hint), context + ": " + text);
	}

	/** Dates are written in the digits of the language. */
	private static String latinDigits(String text) {
		StringBuilder result = new StringBuilder();
		text.chars().forEach(c -> result.append((char) (Character.isDigit(c) ? '0' + Character.digit(c, 10) : c)));
		return result.toString();
	}

	private static NotificationMail compose(Language language, Map<ProblemCheck, List<Problem>> problems, UserDongle... dongles) {
		UserSettings user = UserSettings.create().setLogin("user-1").setDisplayName("max.muster@example.com").setLang(language.tag);
		return NotificationMail.compose(user, problems, List.of(dongles));
	}

	private static Problem problem(String originId) {
		return new Problem(originId, "user-1", LAST_CONTACT, "408 <Timeout>", false);
	}

	private static UserDongle dongle(String id, String label) {
		UserDongle dongle = new UserDongle();
		dongle.setDeviceId(id);
		dongle.setLabel(label);
		dongle.setLastAccess(LAST_CONTACT);
		return dongle;
	}
}
