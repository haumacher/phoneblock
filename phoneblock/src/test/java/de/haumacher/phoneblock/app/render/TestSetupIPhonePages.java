/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render;

import static org.junit.jupiter.api.Assertions.*;

import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Properties;
import java.util.stream.Stream;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.Arguments;
import org.junit.jupiter.params.provider.MethodSource;
import org.thymeleaf.IEngineConfiguration;
import org.thymeleaf.TemplateEngine;
import org.thymeleaf.context.Context;
import org.thymeleaf.context.IExpressionContext;
import org.thymeleaf.context.ITemplateContext;
import org.thymeleaf.linkbuilder.StandardLinkBuilder;
import org.thymeleaf.messageresolver.AbstractMessageResolver;
import org.thymeleaf.templatemode.TemplateMode;
import org.thymeleaf.templateresolver.FileTemplateResolver;

import de.haumacher.phoneblock.shared.Language;
import de.haumacher.phoneblock.util.I18N;

/**
 * Renders the iPhone setup pages (app page and the deprecated CardDAV sub-page) with the real
 * templates and message bundles.
 */
public class TestSetupIPhonePages {

	private static final Path TEMPLATES = Path.of("src/main/webapp/WEB-INF/templates");

	private static final Path MESSAGES_DIR = Path.of("src/main/java");

	private static final String CONTEXT_PATH = "/phoneblock";

	private static final String APP_STORE_URL = "https://apps.apple.com/de/app/rufnummernsperre/id6832275076";

	/** Synthetic credentials, no real account. */
	private static final String USER_NAME = "00000000-0000-4000-8000-000000000000";

	private static final String TOKEN = "pbt_synthetic-test-token";

	private static final TemplateEngine ENGINE = createEngine();

	static Stream<Arguments> variants() {
		return Stream.of(
			Arguments.of("de", false),
			Arguments.of("de", true),
			Arguments.of("en-US", false),
			Arguments.of("en-US", true));
	}

	@ParameterizedTest
	@MethodSource("variants")
	void appPage(String langTag, boolean loggedIn) {
		String html = render(langTag, "/setup-iphone", loggedIn);

		assertTrue(html.contains("href=\"" + APP_STORE_URL + "\""), "App Store link missing.");
		assertTrue(html.contains("Rufnummernsperre"), "App name missing.");
		assertTrue(html.contains("iOS 17"), "iOS requirement missing.");
		assertTrue(html.contains("id=\"carddavLink\" href=\"" + CONTEXT_PATH + "/setup-iphone-carddav\""),
			"Link to the CardDAV page missing.");
		assertFalse(html.toLowerCase(Locale.ROOT).contains("testflight"), "TestFlight beta still advertised.");
		assertTitle(html, langTag, "page.setup-iphone.title");
	}

	@ParameterizedTest
	@MethodSource("variants")
	void cardDavPage(String langTag, boolean loggedIn) {
		String html = render(langTag, "/setup-iphone-carddav", loggedIn);

		assertTrue(html.contains("id=\"deprecated\""), "Deprecation note missing.");
		assertTrue(html.contains("id=\"appLink\" href=\"" + CONTEXT_PATH + "/setup-iphone\""), "Link back to the app page missing.");
		assertTrue(html.contains(CONTEXT_PATH + "/login?location=/setup-iphone-carddav\""),
			"Login does not return to the CardDAV page.");
		assertTrue(html.contains("id=\"url\">https://phoneblock.net" + CONTEXT_PATH + "/contacts/</code>"), "Server URL missing.");
		assertTrue(html.contains("id=\"url_\""), "Copy button for the server URL missing.");

		if (loggedIn) {
			assertTrue(html.contains("id=\"login\">" + USER_NAME + "</code>"), "User name missing.");
			assertTrue(html.contains("id=\"login_\""), "Copy button for the user name missing.");
			assertTrue(html.contains("id=\"passwd\">" + TOKEN + "</code>"), "Password missing.");
			assertTrue(html.contains("id=\"passwd_\""), "Copy button for the password missing.");
		} else {
			assertFalse(html.contains("id=\"login\""), "User name shown without login.");
			assertFalse(html.contains("id=\"passwd\""), "Password shown without login.");
		}
		assertFalse(html.toLowerCase(Locale.ROOT).contains("testflight"), "TestFlight beta still advertised.");
		assertTitle(html, langTag, "page.setup-iphone-carddav.title");
	}

	/**
	 * No locale still advertises the retired TestFlight beta.
	 */
	@Test
	void noTestFlightInAnyTemplate() throws IOException {
		try (Stream<Path> files = Files.walk(TEMPLATES)) {
			List<Path> hits = files
				.filter(Files::isRegularFile)
				.filter(f -> f.toString().endsWith(".html"))
				.filter(f -> read(f).toLowerCase(Locale.ROOT).contains("testflight"))
				.toList();
			assertEquals(List.of(), hits);
		}
	}

	/**
	 * The new page exists in every locale and has its title and description in every bundle.
	 */
	@Test
	void cardDavPageInAllLocales() throws IOException {
		for (Language lang : Language.all()) {
			assertTrue(Files.isRegularFile(TEMPLATES.resolve(lang.tag).resolve("setup-iphone-carddav.html")),
				"Template missing for " + lang.tag);
		}

		try (Stream<Path> files = Files.list(MESSAGES_DIR)) {
			List<Path> bundles = files.filter(f -> f.getFileName().toString().matches("Messages_.+\\.properties")).toList();
			assertFalse(bundles.isEmpty());
			for (Path bundle : bundles) {
				Properties props = new Properties();
				try (InputStream in = Files.newInputStream(bundle)) {
					props.load(in);
				}
				for (String key : List.of("page.setup-iphone-carddav.title", "page.setup-iphone-carddav.description")) {
					String value = props.getProperty(key);
					assertTrue(value != null && !value.isBlank(), key + " missing in " + bundle.getFileName());
				}
			}
		}
	}

	private static void assertTitle(String html, String langTag, String titleKey) {
		String title = I18N.getMessage(Language.fromTag(langTag).locale, titleKey);
		assertTrue(html.contains(title), "Page title '" + title + "' missing.");
	}

	private static String render(String langTag, String page, boolean loggedIn) {
		Language lang = Language.fromTag(langTag);
		assertEquals(langTag, lang.tag);

		Context ctx = new Context(lang.locale);
		ctx.setVariable("currentLang", lang);
		ctx.setVariable("languages", Language.all());
		ctx.setVariable("currentPage", page);
		ctx.setVariable("contextPath", CONTEXT_PATH);
		ctx.setVariable("canonical", "https://phoneblock.net" + CONTEXT_PATH + page);
		ctx.setVariable("location", page);
		ctx.setVariable("props", DefaultController.props());
		ctx.setVariable("deps", new AnyPath());
		ctx.setVariable("android", Boolean.FALSE);
		ctx.setVariable("iphone", Boolean.TRUE);
		ctx.setVariable("fritzbox", Boolean.FALSE);
		ctx.setVariable("inMobileApp", Boolean.FALSE);
		ctx.setVariable("loggedIn", Boolean.valueOf(loggedIn));
		if (loggedIn) {
			ctx.setVariable("userName", USER_NAME);
			ctx.setVariable("token", TOKEN);
		}

		return ENGINE.process("/" + lang.tag + page, ctx);
	}

	private static String read(Path file) {
		try {
			return Files.readString(file, StandardCharsets.UTF_8);
		} catch (IOException ex) {
			throw new RuntimeException(ex);
		}
	}

	/**
	 * Same template lookup and message resolution as {@link ContentFilter}, but from the source
	 * directory and without a servlet context.
	 */
	private static TemplateEngine createEngine() {
		FileTemplateResolver resolver = new FileTemplateResolver() {
			@Override
			protected String computeResourceName(IEngineConfiguration configuration, String ownerTemplate,
					String template, String prefix, String suffix, boolean forceSuffix,
					Map<String, String> templateAliases, Map<String, Object> templateResolutionAttributes) {
				if (ownerTemplate != null && !template.startsWith("/")) {
					int dirSep = ownerTemplate.lastIndexOf('/');
					if (dirSep >= 0) {
						template = ownerTemplate.substring(0, dirSep + 1) + template;
					}
				}
				return super.computeResourceName(configuration, ownerTemplate, template, prefix, suffix, forceSuffix,
					templateAliases, templateResolutionAttributes);
			}
		};
		resolver.setTemplateMode(TemplateMode.HTML);
		resolver.setPrefix(TEMPLATES.toAbsolutePath().toString());
		resolver.setSuffix(ContentFilter.TEMPLATE_SUFFIX);
		resolver.setCharacterEncoding("UTF-8");
		resolver.setCacheable(false);

		TemplateEngine engine = new TemplateEngine();
		engine.setTemplateResolver(resolver);
		engine.setMessageResolver(new AbstractMessageResolver() {
			@Override
			public String resolveMessage(ITemplateContext context, Class<?> origin, String key, Object[] messageParameters) {
				return I18N.getMessage(context.getLocale(), key, messageParameters);
			}

			@Override
			public String createAbsentMessageRepresentation(ITemplateContext context, Class<?> origin, String key,
					Object[] messageParameters) {
				throw new AssertionError("Missing message: " + key);
			}
		});
		engine.setLinkBuilder(new StandardLinkBuilder() {
			@Override
			protected String computeContextPath(IExpressionContext context, String base, Map<String, Object> parameters) {
				return CONTEXT_PATH;
			}
		});
		engine.addDialect(new PBDialect());
		return engine;
	}

	/**
	 * Stand-in for the web jar paths: any dependency resolves to some path.
	 */
	@SuppressWarnings("serial")
	private static final class AnyPath extends HashMap<String, Object> {
		@Override
		public Object get(Object key) {
			return "/webjars/" + key;
		}
	}

}
