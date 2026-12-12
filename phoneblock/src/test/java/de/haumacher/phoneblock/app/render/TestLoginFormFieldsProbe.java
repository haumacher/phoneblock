/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render;

import static org.junit.jupiter.api.Assertions.*;

import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.stream.Stream;

import org.jsoup.Jsoup;
import org.jsoup.nodes.Document;
import org.jsoup.nodes.Element;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.Arguments;
import org.junit.jupiter.params.provider.MethodSource;
import org.thymeleaf.TemplateEngine;
import org.thymeleaf.context.Context;

import de.haumacher.phoneblock.app.LoginServlet;
import de.haumacher.phoneblock.app.oauth.PhoneBlockConfigFactory;
import de.haumacher.phoneblock.shared.Language;

/**
 * Probe for #357: the same checks as {@link TestLoginFormFields} on the pages
 * re-rendered after a failed login, with error messages, prefilled e-mail and a
 * return location set.
 */
public class TestLoginFormFieldsProbe {

	private static final String CONTEXT_PATH = TemplateTestEngine.CONTEXT_PATH;

	/** Synthetic account, no real user. */
	private static final String USER_NAME = "00000000-0000-4000-8000-000000000000";

	private static final TemplateEngine ENGINE = TemplateTestEngine.create();

	static Stream<Arguments> loginPages() {
		return Stream.of("de", "en-US", "ar").flatMap(lang -> Stream.of(
			Arguments.of(lang, "/login", true),
			Arguments.of(lang, "/mobile/login", false)));
	}

	static Stream<Arguments> languages() {
		return Stream.of(Arguments.of("de"), Arguments.of("en-US"), Arguments.of("ar"));
	}

	@ParameterizedTest
	@MethodSource("loginPages")
	void loginPage(String langTag, String page, boolean web) {
		Document doc = render(langTag, page, false);

		assertUniqueIds(doc);
		assertLabelsConnected(doc);

		Element userName = field(doc, "login-username");
		assertEquals("text", userName.attr("type"));
		assertEquals(LoginServlet.USER_NAME_PARAM, userName.attr("name"));
		assertEquals("username", userName.attr("autocomplete"));
		assertEquals("none", userName.attr("autocapitalize"));
		assertEquals("false", userName.attr("spellcheck"));

		Element password = field(doc, "login-password");
		assertEquals("password", password.attr("type"));
		assertEquals(LoginServlet.PASSWORD_PARAM, password.attr("name"));
		assertEquals("current-password", password.attr("autocomplete"));

		assertSame(userName.closest("form"), password.closest("form"), "User name and password in different forms.");
		assertEquals(CONTEXT_PATH + LoginServlet.PATH, userName.closest("form").attr("action"));

		Element email = field(doc, "login-email");
		assertEquals("email", email.attr("type"));
		assertEquals("email", email.attr("name"));
		assertEquals("email", email.attr("autocomplete"));
		assertEquals(CONTEXT_PATH + (web ? "/login-web" : "/login-mobile"), email.closest("form").attr("action"));

		Element captcha = field(doc, "login-captcha");
		assertEquals("captcha", captcha.attr("name"));
		assertEquals("off", captcha.attr("autocomplete"));

		assertEquals(1, doc.select("input[name=force_client][value=" + PhoneBlockConfigFactory.GOOGLE_CLIENT + "]").size(),
			"Google login form missing.");

		assertEquals("ar".equals(langTag) ? "rtl" : "ltr", doc.body().attr("dir"));
	}

	@ParameterizedTest
	@MethodSource("languages")
	void changeEmailPage(String langTag) {
		Document doc = render(langTag, "/change-email", true);

		assertUniqueIds(doc);
		assertLabelsConnected(doc);

		Element email = field(doc, "new-email");
		assertEquals("email", email.attr("type"));
		assertEquals("newEmail", email.attr("name"));
		assertEquals("email", email.attr("autocomplete"));
		assertEquals(CONTEXT_PATH + "/change-email", email.closest("form").attr("action"));
	}

	/**
	 * The input with the given ID, which must have a non-empty label connected to it.
	 */
	private static Element field(Document doc, String id) {
		Element input = doc.getElementById(id);
		assertNotNull(input, "No field with ID '" + id + "'.");
		assertEquals("input", input.tagName());

		List<Element> labels = doc.select("label[for=" + id + "]");
		assertEquals(1, labels.size(), "No label for '" + id + "'.");
		assertFalse(labels.get(0).text().isBlank(), "Empty label for '" + id + "'.");
		return input;
	}

	private static void assertUniqueIds(Document doc) {
		Set<String> ids = new HashSet<>();
		for (Element element : doc.select("[id]")) {
			assertTrue(ids.add(element.id()), "Duplicate ID '" + element.id() + "'.");
		}
	}

	private static void assertLabelsConnected(Document doc) {
		for (Element label : doc.select("label[for]")) {
			Element target = doc.getElementById(label.attr("for"));
			assertNotNull(target, "Label '" + label.text() + "' points to missing ID '" + label.attr("for") + "'.");
			assertTrue(Set.of("input", "select", "textarea").contains(target.tagName()),
				"Label '" + label.text() + "' points to a " + target.tagName() + ".");
		}
	}

	private static Document render(String langTag, String page, boolean loggedIn) {
		Language lang = Language.fromTag(langTag);
		assertEquals(langTag, lang.tag);

		Context ctx = new Context(lang.locale);
		ctx.setVariable("currentLang", lang);
		ctx.setVariable("languages", Language.all());
		ctx.setVariable("currentPage", page);
		ctx.setVariable("contextPath", CONTEXT_PATH);
		ctx.setVariable("canonical", "https://phoneblock.net" + CONTEXT_PATH + page);
		ctx.setVariable("props", DefaultController.props());
		ctx.setVariable("deps", new TemplateTestEngine.AnyPath());
		ctx.setVariable("android", Boolean.FALSE);
		ctx.setVariable("iphone", Boolean.FALSE);
		ctx.setVariable("fritzbox", Boolean.FALSE);
		ctx.setVariable("inMobileApp", Boolean.FALSE);
		ctx.setVariable("loggedIn", Boolean.valueOf(loggedIn));
		if (loggedIn) {
			ctx.setVariable("userName", USER_NAME);
		}

		// As set by AbstractLoginController.
		ctx.setVariable("googleClient", PhoneBlockConfigFactory.GOOGLE_CLIENT);
		ctx.setVariable("loginAction", LoginServlet.PATH);
		ctx.setVariable("rememberParam", LoginServlet.REMEMBER_ME_PARAM);
		ctx.setVariable("userNameParam", LoginServlet.USER_NAME_PARAM);
		ctx.setVariable("passwordParam", LoginServlet.PASSWORD_PARAM);
		ctx.setVariable("captchaSrc", "data:image/png;base64, AAAA");
		// Probe: the page after a failed attempt, with every error and prefilled value set.
		ctx.setVariable("loginError", Boolean.TRUE);
		ctx.setVariable("emailMessage", "Ungültige E-Mail-Adresse");
		ctx.setVariable("captchaMessage", "Falscher Code");
		ctx.setVariable("email", "user1@example.com");
		ctx.setVariable("location", "/phoneblock/settings");

		// As set by MobileLoginController.
		ctx.setVariable("appId", "");
		ctx.setVariable("tokenLabel", "");
		ctx.setVariable("callback", "");
		ctx.setVariable("state", "");

		return Jsoup.parse(ENGINE.process("/" + lang.tag + page, ctx));
	}

}
