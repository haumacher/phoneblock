/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render;

import static org.junit.jupiter.api.Assertions.*;

import java.util.Collections;
import java.util.stream.Stream;

import org.jsoup.Jsoup;
import org.jsoup.nodes.Document;
import org.jsoup.nodes.Element;
import org.jsoup.select.Elements;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.Arguments;
import org.junit.jupiter.params.provider.MethodSource;
import org.thymeleaf.TemplateEngine;
import org.thymeleaf.context.Context;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.PhoneInfo;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.api.model.SearchResult;
import de.haumacher.phoneblock.db.Ratings;
import de.haumacher.phoneblock.shared.Language;

/**
 * The summary paragraph of the number page carries the language and direction of the page
 * (#160): the summary is only shown in the language of the page.
 */
public class TestPhoneInfoSummary {

	private static final String CONTEXT_PATH = TemplateTestEngine.CONTEXT_PATH;

	/** Synthetic number. */
	private static final String PHONE = "004930123456";

	/** Synthetic summary text. */
	private static final String SUMMARY = "Synthetic summary text 4711.";

	private static final TemplateEngine ENGINE = TemplateTestEngine.create();

	static Stream<Arguments> languages() {
		return Stream.of(
			Arguments.of("de", "ltr"),
			Arguments.of("en-US", "ltr"),
			Arguments.of("ar", "rtl"));
	}

	@ParameterizedTest
	@MethodSource("languages")
	void withSummary(String langTag, String dir) {
		Document doc = render(langTag, SUMMARY);

		Elements paragraphs = summaryParagraphs(doc);
		assertEquals(1, paragraphs.size(), "Summary not shown.");
		Element summary = paragraphs.get(0);
		assertEquals(langTag, summary.attr("lang"));
		assertEquals(dir, summary.attr("dir"));
		assertEquals(dir, doc.body().attr("dir"));
	}

	@ParameterizedTest
	@MethodSource("languages")
	void withoutSummary(String langTag, String dir) {
		Document doc = render(langTag, null);

		assertEquals(0, summaryParagraphs(doc).size(), "Summary shown although there is none.");
		assertEquals(dir, doc.body().attr("dir"));

		// The general text about the number is still there.
		assertFalse(doc.select(".message-body p").isEmpty());
	}

	private static Elements summaryParagraphs(Document doc) {
		return doc.select(".message-body p:containsOwn(" + SUMMARY + ")");
	}

	private static Document render(String langTag, String aiSummary) {
		Language lang = Language.fromTag(langTag);
		assertEquals(langTag, lang.tag);

		PhoneNumer number = NumberAnalyzer.analyze(PHONE, "+49");
		PhoneInfo info = PhoneInfo.create().setPhone(PHONE).setVotes(5).setRating(Rating.G_FRAUD);
		SearchResult searchResult = SearchResult.create()
			.setPhoneId(PHONE)
			.setNumber(number)
			.setInfo(info)
			.setAiSummary(aiSummary)
			.setTopRating(Rating.G_FRAUD);

		String page = "/nums/" + PHONE;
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
		ctx.setVariable("loggedIn", Boolean.FALSE);
		ctx.setVariable("captchaSrc", "data:image/png;base64, AAAA");

		// As set by SearchServlet.
		ctx.setVariable("titleText", "Title");
		ctx.setVariable("descriptionText", "Description");
		ctx.setVariable("searchResult", searchResult);
		ctx.setVariable("info", info);
		ctx.setVariable("number", number);
		ctx.setVariable("rating", Rating.G_FRAUD);
		ctx.setVariable("ratingCssClass", Ratings.getCssClass(Rating.G_FRAUD));
		ctx.setVariable("ratingLabelKey", Ratings.getLabelKey(Rating.G_FRAUD));
		ctx.setVariable("state", "blocked");
		ctx.setVariable("comments", Collections.emptyList());
		ctx.setVariable("relatedNumbers", Collections.emptyList());

		return Jsoup.parse(ENGINE.process("/" + lang.tag + "/phone-info", ctx));
	}

}
