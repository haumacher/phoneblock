/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render;

import static org.junit.jupiter.api.Assertions.*;

import java.util.Arrays;
import java.util.Collections;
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

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.CaptchaAudioServlet;
import de.haumacher.phoneblock.app.LoginServlet;
import de.haumacher.phoneblock.app.api.model.PhoneInfo;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.api.model.SearchResult;
import de.haumacher.phoneblock.app.oauth.PhoneBlockConfigFactory;
import de.haumacher.phoneblock.db.Ratings;
import de.haumacher.phoneblock.shared.Language;

/**
 * The "listen to the code" button next to the captcha image (#362) in both forms
 * (e-mail login, rating without account), in every language: a real button
 * reachable with the keyboard before the code field, with a text for screen
 * readers, an announced error message and a link for browsers without script.
 */
public class TestCaptchaAudioButton {

	private static final String CONTEXT_PATH = TemplateTestEngine.CONTEXT_PATH;

	/** Synthetic number. */
	private static final String PHONE = "004930123456";

	private static final TemplateEngine ENGINE = TemplateTestEngine.create();

	static Stream<Arguments> forms() {
		return Arrays.stream(Language.all()).flatMap(lang -> Stream.of(
			Arguments.of(lang.tag, "/login", "login-captcha-audio", "login-captcha"),
			Arguments.of(lang.tag, "/mobile/login", "login-captcha-audio", "login-captcha"),
			Arguments.of(lang.tag, "/phone-info", "rating-captcha-audio", "rating-captcha")));
	}

	@ParameterizedTest
	@MethodSource("forms")
	void audioButton(String langTag, String page, String buttonId, String inputId) {
		Document doc = render(langTag, page);

		Set<String> ids = new HashSet<>();
		for (Element element : doc.select("[id]")) {
			assertTrue(ids.add(element.id()), "Duplicate ID '" + element.id() + "'.");
		}

		List<Element> buttons = doc.select("[data-captcha-audio]");
		assertEquals(1, buttons.size(), "One audio button.");
		Element button = buttons.get(0);
		assertEquals(buttonId, button.id());

		// A native button: focusable, activated with Enter and Space, no form submit.
		assertEquals("button", button.tagName());
		assertEquals("button", button.attr("type"));
		assertFalse(button.hasAttr("tabindex"), "Must stay in the natural tab order.");
		assertFalse(button.hasAttr("disabled"));
		assertFalse(button.text().isBlank(), "Button needs a text for screen readers.");
		for (Element icon : button.select("i")) {
			assertEquals("true", icon.attr("aria-hidden"), "Icon must be hidden from screen readers.");
		}

		assertTrue(button.attr("data-src").startsWith(CONTEXT_PATH + CaptchaAudioServlet.PATH + "?" + CaptchaAudioServlet.ID_PARAM + "="), button.attr("data-src"));

		// Inside the form, before the code field.
		Element input = doc.getElementById(inputId);
		assertNotNull(input, "No captcha field.");
		assertEquals("captcha", input.attr("name"));
		assertSame(input.closest("form"), button.closest("form"));
		List<Element> focusable = doc.select("button, input:not([type=hidden]), a[href], textarea, select");
		assertTrue(focusable.indexOf(button) < focusable.indexOf(input), "Button must come before the code field.");
		assertEquals(1, doc.select("label[for=" + inputId + "]").size(), "Code field needs a label.");

		// Error message, announced when shown.
		Element error = doc.getElementById(buttonId + "-error");
		assertNotNull(error, "No error message.");
		assertEquals("alert", error.attr("role"));
		// Hidden by Bulma's is-hidden: the hidden attribute alone loses against .help { display: block }.
		assertTrue(error.hasClass("is-hidden"), "Error must be hidden until a load fails.");
		assertFalse(error.text().isBlank());

		// The choice: the image is shown, the play button only after "Stattdessen Audio anhören".
		Element choice = button.closest("[data-captcha-choice]");
		assertNotNull(choice, "Image and audio form one choice.");
		Element image = choice.selectFirst("img[data-captcha-image]");
		assertNotNull(image, "Captcha image inside the choice.");
		assertFalse(image.hasClass("is-hidden"), "The image is shown first.");
		assertTrue(button.hasClass("is-hidden"), "Play button only after switching.");
		Element toggle = choice.selectFirst("[data-captcha-switch]");
		assertNotNull(toggle, "No switch to audio.");
		assertEquals("button", toggle.tagName());
		assertEquals("button", toggle.attr("type"));
		assertEquals(buttonId, toggle.attr("aria-controls"));
		assertFalse(toggle.text().isBlank());
		assertTrue(toggle.hasClass("is-hidden"), "Switch is shown by script only (useless without it).");
		assertEquals(1, doc.select("img[alt=Captcha], img[data-captcha-image]").size(), "Exactly one captcha image.");

		// Without script: a link to the recording.
		Element noscript = button.parent().selectFirst("noscript");
		assertNotNull(noscript, "No fallback without script.");
		Element link = Jsoup.parse(noscript.html()).selectFirst("a[href]");
		assertNotNull(link);
		assertEquals(button.attr("data-src"), link.attr("href"));
		assertFalse(link.text().isBlank());
	}

	private static Document render(String langTag, String page) {
		Language lang = Language.fromTag(langTag);
		assertEquals(langTag, lang.tag);

		Context ctx = new Context(lang.locale);
		String url = "/phone-info".equals(page) ? "/nums/" + PHONE : page;
		ctx.setVariable("currentLang", lang);
		ctx.setVariable("languages", Language.all());
		ctx.setVariable("currentPage", url);
		ctx.setVariable("contextPath", CONTEXT_PATH);
		ctx.setVariable("canonical", "https://phoneblock.net" + CONTEXT_PATH + url);
		ctx.setVariable("props", DefaultController.props());
		ctx.setVariable("deps", new TemplateTestEngine.AnyPath());
		ctx.setVariable("android", Boolean.FALSE);
		ctx.setVariable("iphone", Boolean.FALSE);
		ctx.setVariable("fritzbox", Boolean.FALSE);
		ctx.setVariable("inMobileApp", Boolean.FALSE);
		ctx.setVariable("loggedIn", Boolean.FALSE);

		// As set by AbstractLoginController.addCaptcha().
		ctx.setVariable("captchaSrc", "data:image/png;base64, AAAA");
		ctx.setVariable("captchaAudio", CaptchaAudioServlet.url(new de.haumacher.phoneblock.captcha.CaptchaChallenge("a7k2xm", "407193", "de", 5L)));

		if ("/phone-info".equals(page)) {
			// As set by SearchServlet.
			PhoneNumer number = NumberAnalyzer.analyze(PHONE, "+49");
			PhoneInfo info = PhoneInfo.create().setPhone(PHONE).setVotes(5).setRating(Rating.G_FRAUD);
			ctx.setVariable("titleText", "Title");
			ctx.setVariable("descriptionText", "Description");
			ctx.setVariable("searchResult", SearchResult.create().setPhoneId(PHONE).setNumber(number).setInfo(info)
				.setTopRating(Rating.G_FRAUD));
			ctx.setVariable("info", info);
			ctx.setVariable("number", number);
			ctx.setVariable("rating", Rating.G_FRAUD);
			ctx.setVariable("ratingCssClass", Ratings.getCssClass(Rating.G_FRAUD));
			ctx.setVariable("ratingLabelKey", Ratings.getLabelKey(Rating.G_FRAUD));
			ctx.setVariable("state", "blocked");
			ctx.setVariable("comments", Collections.emptyList());
			ctx.setVariable("relatedNumbers", Collections.emptyList());
		} else {
			// As set by AbstractLoginController and MobileLoginController.
			ctx.setVariable("googleClient", PhoneBlockConfigFactory.GOOGLE_CLIENT);
			ctx.setVariable("loginAction", LoginServlet.PATH);
			ctx.setVariable("rememberParam", LoginServlet.REMEMBER_ME_PARAM);
			ctx.setVariable("userNameParam", LoginServlet.USER_NAME_PARAM);
			ctx.setVariable("passwordParam", LoginServlet.PASSWORD_PARAM);
			ctx.setVariable("appId", "");
			ctx.setVariable("tokenLabel", "");
			ctx.setVariable("callback", "");
			ctx.setVariable("state", "");
		}

		return Jsoup.parse(ENGINE.process("/" + lang.tag + page, ctx));
	}

}
