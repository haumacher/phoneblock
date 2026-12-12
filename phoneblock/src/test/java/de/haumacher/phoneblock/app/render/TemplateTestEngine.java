/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render;

import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;

import org.thymeleaf.IEngineConfiguration;
import org.thymeleaf.TemplateEngine;
import org.thymeleaf.context.IExpressionContext;
import org.thymeleaf.context.ITemplateContext;
import org.thymeleaf.linkbuilder.StandardLinkBuilder;
import org.thymeleaf.messageresolver.AbstractMessageResolver;
import org.thymeleaf.templatemode.TemplateMode;
import org.thymeleaf.templateresolver.FileTemplateResolver;

import de.haumacher.phoneblock.util.I18N;

/**
 * Template engine for tests that render the real templates and message bundles.
 */
final class TemplateTestEngine {

	static final Path TEMPLATES = Path.of("src/main/webapp/WEB-INF/templates");

	static final String CONTEXT_PATH = "/phoneblock";

	private TemplateTestEngine() {
		// Static utility.
	}

	/**
	 * Same template lookup and message resolution as {@link ContentFilter}, but from the source
	 * directory and without a servlet context.
	 */
	static TemplateEngine create() {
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
	static final class AnyPath extends HashMap<String, Object> {
		@Override
		public Object get(Object key) {
			return "/webjars/" + key;
		}
	}

}
