/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.util.ArrayList;
import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.stream.Collectors;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.db.DBUserSettings;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.mail.MailService;

/**
 * The live {@link Notifier} of one diagnostics run: collects the problems of all {@code LIVE}+
 * {@code USER} rules, sends each user a single mail about all of them ({@link #sendMails(long)}),
 * and logs a {@code DEV} alert for firmware/server-bug rules.
 *
 * <p>Guards, in order: the global mail kill switch ({@code diag.mail.enabled},
 * default off), the global and per-user daily caps (counted in mails), a resolvable recipient,
 * and a template in the user's language. A problem whose mail is held back gets no case, so that
 * a later run reports it again.</p>
 */
public class MailNotifier implements Notifier {

	private static final Logger LOG = LoggerFactory.getLogger(MailNotifier.class);

	private static final long DAY_MS = 86_400_000L;

	/** Template with the greeting and the closing around the {@code {problems}} of a mail. */
	static final String FRAME_KEY = "help-frame";

	/** A rendered mail. */
	record Mail(String lang, String subject, String body) {}

	private final SqlSession _session;
	private final MailService _mail;
	private final int _userDailyCap;
	private final int _globalDailyCap;

	private final Map<String, List<UserProblem>> _problemsByUser = new LinkedHashMap<>();

	/**
	 * Creates a {@link MailNotifier}.
	 *
	 * @param session The session of the run, committed after each mail.
	 * @param mail The service to send with, or <code>null</code> to send nothing.
	 */
	public MailNotifier(SqlSession session, MailService mail, int userDailyCap, int globalDailyCap) {
		_session = session;
		_mail = mail;
		_userDailyCap = userDailyCap;
		_globalDailyCap = globalDailyCap;
	}

	@Override
	public void notifyUser(UserProblem problem) {
		if (problem.userId() == null || problem.rule().getTemplateKey() == null) {
			return;
		}
		_problemsByUser.computeIfAbsent(problem.userId(), user -> new ArrayList<>()).add(problem);
	}

	@Override
	public void notifyDev(DiagRule rule, String source, String originId, String userId) {
		LOG.warn("Diagnostics DEV alert [{}]: rule '{}' (#{}) on {} origin {} (user {}).",
			rule.getCategory(), rule.getName(), rule.getId(), source, originId, userId);
	}

	/**
	 * Sends one mail to each user with reported problems.
	 *
	 * @return The number of mails sent.
	 */
	public int sendMails(long now) {
		if (_problemsByUser.isEmpty() || _mail == null) {
			return 0;
		}
		Users users = _session.getMapper(Users.class);
		if (!Boolean.parseBoolean(users.getProperty("diag.mail.enabled"))) {
			return 0; // kill switch (default off) — no user mail until enabled.
		}

		DiagnosticsMapper mapper = _session.getMapper(DiagnosticsMapper.class);
		List<String> receivers = mapper.mailsSentSince(now - DAY_MS);
		Map<String, Long> mailsByUser = receivers.stream()
			.collect(Collectors.groupingBy(user -> user, Collectors.counting()));

		int sent = 0;
		for (Map.Entry<String, List<UserProblem>> entry : _problemsByUser.entrySet()) {
			String userId = entry.getKey();
			if (mailsByUser.getOrDefault(userId, 0L) >= _userDailyCap) {
				continue; // The next mail has everything that is still a problem then.
			}
			if (receivers.size() + sent >= _globalDailyCap) {
				LOG.warn("Diagnostics mail global daily cap ({}) reached — holding back further mails.", _globalDailyCap);
				break;
			}
			if (sendMail(mapper, users, userId, entry.getValue())) {
				for (UserProblem problem : entry.getValue()) {
					problem.recordSent(mapper, now);
				}
				// The mail is out: whatever happens to the rest of the run, it must not be sent again.
				_session.commit();
				sent++;
			}
		}
		if (sent > 0) {
			LOG.info("Diagnostics: {} mail(s) sent.", sent);
		}
		return sent;
	}

	private boolean sendMail(DiagnosticsMapper mapper, Users users, String userId, List<UserProblem> problems) {
		try {
			DBUserSettings settings = users.getSettingsRaw(userId);
			if (settings == null || settings.getEmail() == null || settings.getEmail().isBlank()) {
				return false;
			}
			Mail mail = compose(mapper, settings.getLang(), problems);
			return mail != null && _mail.sendDiagnosticsMail(settings, mail.subject(), mail.body());
		} catch (Exception ex) {
			LOG.error("Diagnostics user notification failed.", ex);
			return false;
		}
	}

	/**
	 * Renders the mail about the given problems of one user: one section per template that names all
	 * devices concerned. With a single section, the mail has the subject of its template.
	 *
	 * @return The mail, or <code>null</code> if a template is missing.
	 */
	static Mail compose(DiagnosticsMapper mapper, String userLang, Collection<UserProblem> problems) {
		DiagTemplate frame = resolveTemplate(mapper, FRAME_KEY, userLang);
		if (frame == null || !frame.getBody().contains("{problems}")) {
			LOG.warn("No diagnostics template '{}' with a place for the problems — cannot mail.", FRAME_KEY);
			return null;
		}

		Map<String, List<UserProblem>> byTemplate = new LinkedHashMap<>();
		for (UserProblem problem : problems) {
			byTemplate.computeIfAbsent(problem.rule().getTemplateKey(), key -> new ArrayList<>()).add(problem);
		}

		String subject = frame.getSubject();
		StringBuilder sections = new StringBuilder();
		for (Map.Entry<String, List<UserProblem>> entry : byTemplate.entrySet()) {
			DiagTemplate template = resolveTemplate(mapper, entry.getKey(), userLang);
			if (template == null) {
				LOG.warn("No diagnostics template '{}' — cannot mail.", entry.getKey());
				return null;
			}
			UserProblem first = entry.getValue().get(0);
			Set<String> devices = new LinkedHashSet<>();
			for (UserProblem problem : entry.getValue()) {
				devices.add(problem.originId());
			}
			Map<String, String> vars = Map.of(
				"deviceId", String.join(", ", devices),
				"source", first.source(),
				"category", first.rule().getCategory(),
				"userId", first.userId());
			sections.append(render(template.getBody(), vars));
			if (byTemplate.size() == 1) {
				subject = render(template.getSubject(), vars);
			}
		}
		return new Mail(frame.getLang(), subject, render(frame.getBody(), Map.of("problems", sections.toString())));
	}

	/**
	 * Picks the template in the user's language, falling back to English (the
	 * international default) and only then to German.
	 */
	static DiagTemplate resolveTemplate(DiagnosticsMapper dm, String templateKey, String userLang) {
		String lang = userLang == null || userLang.isBlank() ? "en" : userLang;
		for (String candidate : new String[] {lang, "en", "de"}) {
			DiagTemplate tpl = dm.getTemplate(templateKey, candidate);
			if (tpl != null) {
				return tpl;
			}
		}
		return null;
	}

	/** Safe {@code {placeholder}} substitution — no code, no expression evaluation. */
	static String render(String template, Map<String, String> vars) {
		String s = template;
		for (Map.Entry<String, String> e : vars.entrySet()) {
			s = s.replace("{" + e.getKey() + "}", e.getValue() == null ? "" : e.getValue());
		}
		return s;
	}
}
