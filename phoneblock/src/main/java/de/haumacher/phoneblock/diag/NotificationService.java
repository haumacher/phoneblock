/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import static de.haumacher.phoneblock.diag.DiagnosticsConfig.boolProp;
import static de.haumacher.phoneblock.diag.DiagnosticsConfig.intProp;

import java.util.ArrayList;
import java.util.Collection;
import java.util.Date;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import java.util.function.Predicate;
import java.util.function.Supplier;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBUserSettings;
import de.haumacher.phoneblock.db.IDBService;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.mail.MailService;
import jakarta.servlet.ServletContextEvent;
import jakarta.servlet.ServletContextListener;

/**
 * Tells users about problems of their installation: once a day, all {@link ProblemCheck}s are
 * evaluated, and each user concerned gets a single mail about everything new.
 *
 * <p>
 * A user gets one mail per case. A case is opened in {@code DIAG_NOTIFICATION} when its mail was sent,
 * and closed when the problem is gone. Whoever gets no mail (switched off in the settings, no address,
 * over the limit of the day) has no case, so that the mail follows if the problem still exists later.
 * </p>
 */
public class NotificationService implements ServletContextListener {

	private static final Logger LOG = LoggerFactory.getLogger(NotificationService.class);

	/** Why a user with a problem gets no mail. */
	public enum Reason {
		/** The user got a mail about all their problems before. */
		ALREADY_NOTIFIED,

		/** There is no e-mail address, or the account no longer exists. */
		NO_ADDRESS,

		/** The user has turned off these mails in the settings. */
		OPTED_OUT,

		/** The mails about these problems are switched off in the configuration. */
		SWITCHED_OFF,

		/** Too many new problems at once, see {@link ProblemCheck#outageLimit()}. */
		OUTAGE,

		/** Rendering or sending the mail failed. */
		FAILED;
	}

	/**
	 * What a check has found.
	 *
	 * @param devices The number of devices (or address books, or answerbots) with the problem.
	 * @param users The number of users concerned.
	 * @param newUsers The number of those that were not told yet.
	 * @param failed Whether the check could not be evaluated.
	 */
	public record CheckResult(String name, boolean enabled, int devices, int users, int newUsers, boolean failed) {}

	/**
	 * The outcome of a run.
	 *
	 * @param mails The number of mails sent.
	 * @param waiting The number of further mails that wait for the next run because of the limit of their checks.
	 * @param withheld The users with a problem that get no mail, by login name.
	 * @param preview The mail for the user given to {@link NotificationService#dryRun(long, String)}.
	 */
	public record Result(List<CheckResult> checks, int mails, int waiting, Map<String, Reason> withheld,
			NotificationMail preview) {}

	/** The problems of a user, by the check that found them. */
	private static class UserProblems {
		/** All of them. */
		final Map<ProblemCheck, List<Problem>> _all = new LinkedHashMap<>();

		/** Those to send a mail about. */
		final Map<ProblemCheck, List<Problem>> _due = new LinkedHashMap<>();

		/** Why the mail about a new problem is not sent, whatever the user has set. */
		Reason _blocked;

		static void add(Map<ProblemCheck, List<Problem>> problems, ProblemCheck check, Problem problem) {
			problems.computeIfAbsent(check, key -> new ArrayList<>()).add(problem);
		}
	}

	/** The last step of a run: sends a mail and records its cases. */
	private interface Delivery {
		/** Whether the mail was sent. */
		boolean deliver(SqlSession session, DBUserSettings user, NotificationMail mail,
				Map<ProblemCheck, List<Problem>> problems);
	}

	private static NotificationService _instance;

	private final IDBService _db;
	private final Supplier<MailService> _mail;

	private List<ProblemCheck> _checks;

	/** The number of mails of a run about the problems of each single check. */
	private int _mailLimit;

	/**
	 * Creates a {@link NotificationService} that reads its settings when the application starts.
	 *
	 * @param mail The service to send with, supplies <code>null</code> if none is configured.
	 */
	public NotificationService(IDBService db, Supplier<MailService> mail) {
		_db = db;
		_mail = mail;
	}

	/** Creates a {@link NotificationService} with the given settings. */
	NotificationService(IDBService db, Supplier<MailService> mail, List<ProblemCheck> checks, int mailLimit) {
		this(db, mail);
		_checks = checks;
		_mailLimit = mailLimit;
	}

	/** The service of the running application. */
	public static NotificationService getInstance() {
		return _instance;
	}

	@Override
	public void contextInitialized(ServletContextEvent sce) {
		DB db = _db.db();
		_checks = checks(NotificationService::mailsEnabled, intProp("quietDays", 3), intProp("silenceDays", 10));
		_mailLimit = intProp("mailsPerDay", 100);

		Date first = db.schedule(18, this::runDaily);
		_instance = this;
		LOG.info("Scheduled notification mails: {} (switched on: {}, each at most {} per day).", first,
			_checks.stream().filter(ProblemCheck::enabled).map(ProblemCheck::name).toList(), _mailLimit);
	}

	/**
	 * The switch of the check with the given name. Only the mails about a disabled answerbot are on by
	 * default: they have always been sent.
	 */
	static boolean mailsEnabled(String check) {
		return boolProp("mails/" + check, check.equals(AnswerbotCheck.NAME));
	}

	/**
	 * All checks, in the order in which their users get the mails.
	 *
	 * @param enabled Whether the mails of the check with the given name are switched on.
	 */
	static List<ProblemCheck> checks(Predicate<String> enabled, int quietDays, int silenceDays) {
		return List.of(
			DongleLogCheck.internetExposed(enabled.test(DongleLogCheck.EXPOSED), quietDays),
			new AddressBookCheck(enabled.test(AddressBookCheck.NAME)),
			new AnswerbotCheck(enabled.test(AnswerbotCheck.NAME)),
			DongleLogCheck.registrationRejected(enabled.test(DongleLogCheck.REJECTED), quietDays),
			new DongleSilenceCheck(enabled.test(DongleSilenceCheck.NAME), silenceDays));
	}

	@Override
	public void contextDestroyed(ServletContextEvent sce) {
		// The schedule ends with the DB.
		_instance = null;
	}

	/** Evaluates all checks and sends the mails. */
	public void runDaily() {
		try {
			run(System.currentTimeMillis());
		} catch (Exception ex) {
			LOG.error("Failed to send notification mails.", ex);
		}
	}

	Result run(long now) {
		MailService mail = _mail.get();
		if (mail == null) {
			LOG.warn("No mail service, notification mails cannot be sent.");
		}
		Result result = run(now, false, null, (session, user, message, problems) -> {
			if (mail == null || !mail.sendNotificationMail(user, message.subject(), message.html())) {
				return false;
			}
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			problems.forEach((check, found) -> {
				for (Problem problem : found) {
					mapper.openCase(check.source(), problem.originId(), problem.userId(), check.name(), now);
				}
				check.onSent(session, user);
			});
			return true;
		});
		LOG.info("Notification mails: {} sent, {} waiting, {} users without mail; {}", result.mails(), result.waiting(),
			result.withheld().size(), result.checks());
		return result;
	}

	/**
	 * Does the same as the daily run, but sends nothing and leaves the database unchanged.
	 *
	 * @param previewUser The login name of the user whose mail to return, or <code>null</code>. For a
	 *        user who gets none in this run, it is the mail about all their problems.
	 */
	public Result dryRun(long now, String previewUser) {
		return run(now, true, previewUser, (session, user, message, problems) -> true);
	}

	/** Only one run at a time: the next one sees the cases of the one before. */
	private synchronized Result run(long now, boolean dryRun, String previewUser, Delivery delivery) {
		try (SqlSession session = _db.db().openSession()) {
			try {
				List<CheckResult> checkResults = new ArrayList<>();
				Map<String, UserProblems> problemsByUser = new LinkedHashMap<>();
				for (ProblemCheck check : _checks) {
					checkResults.add(evaluate(session, check, problemsByUser, now));
				}
				if (!dryRun) {
					session.commit();
				}

				Users users = session.getMapper(Users.class);
				int mails = 0;
				int waiting = 0;
				Map<ProblemCheck, Integer> mailsByCheck = new HashMap<>();
				Map<String, Reason> withheld = new LinkedHashMap<>();
				for (Map.Entry<String, UserProblems> entry : problemsByUser.entrySet()) {
					String userId = entry.getKey();
					try {
						DBUserSettings user = users.getSettingsRaw(userId);
						Reason reason = withholdReason(user, entry.getValue());
						if (reason != null) {
							withheld.put(userId, reason);
						} else if (entry.getValue()._due.keySet().stream()
								.allMatch(check -> mailsByCheck.getOrDefault(check, 0) >= _mailLimit)) {
							// A single check below its limit is enough to send the mail, with all new problems.
							waiting++;
						} else if (delivery.deliver(session, user, compose(session, user, entry.getValue()._due),
								entry.getValue()._due)) {
							mails++;
							entry.getValue()._due.keySet().forEach(check -> mailsByCheck.merge(check, 1, Integer::sum));
							if (!dryRun) {
								// The mail is out: whatever happens to the rest of the run, it must not be sent again.
								session.commit();
							}
						} else {
							withheld.put(userId, Reason.FAILED);
						}
					} catch (Exception ex) {
						LOG.error("Failed to notify user '{}'.", userId, ex);
						withheld.put(userId, Reason.FAILED);
						if (!dryRun) {
							session.rollback(true);
						}
					}
				}
				return new Result(checkResults, mails, waiting, withheld,
					preview(session, previewUser, problemsByUser.get(previewUser)));
			} finally {
				// Undoes the closing of cases in a dry run, otherwise everything is committed.
				session.rollback(true);
			}
		}
	}

	/** Runs a check, closes its cases that are over and collects the problems found. */
	private static CheckResult evaluate(SqlSession session, ProblemCheck check, Map<String, UserProblems> problemsByUser,
			long now) {
		try {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			List<Problem> problems = check.find(session, now);

			Map<String, Long> openCases = new HashMap<>();
			for (OriginRow openCase : mapper.openCases(check.name())) {
				openCases.put(openCase.getOriginId(), openCase.getLastSeen());
			}

			List<Problem> newProblems = new ArrayList<>();
			for (Problem problem : problems) {
				Long sent = openCases.get(problem.originId());
				boolean sameCase = sent != null && sent >= problem.lastContact();
				if (sameCase) {
					openCases.remove(problem.originId());
				} else if (!problem.reported()) {
					newProblems.add(problem);
				}
			}
			for (String originId : openCases.keySet()) {
				mapper.closeCase(check.name(), originId, now);
			}

			boolean outage = newProblems.size() > check.outageLimit();
			if (outage) {
				LOG.warn("Excessive number of new problems found by check '{}' ({}), sending no mails about them.",
					check.name(), newProblems.size());
			}

			Set<Problem> isNew = new HashSet<>(newProblems);
			for (Problem problem : problems) {
				if (problem.userId() == null) {
					continue;
				}
				UserProblems user = problemsByUser.computeIfAbsent(problem.userId(), key -> new UserProblems());
				UserProblems.add(user._all, check, problem);
				if (isNew.contains(problem)) {
					if (outage) {
						user._blocked = Reason.OUTAGE;
					} else if (!check.enabled()) {
						user._blocked = Reason.SWITCHED_OFF;
					} else {
						UserProblems.add(user._due, check, problem);
					}
				}
			}
			return new CheckResult(check.name(), check.enabled(), problems.size(), countUsers(problems),
				countUsers(newProblems), false);
		} catch (Exception ex) {
			LOG.error("Check '{}' failed.", check.name(), ex);
			return new CheckResult(check.name(), check.enabled(), 0, 0, 0, true);
		}
	}

	private static int countUsers(Collection<Problem> problems) {
		return (int) problems.stream().map(Problem::userId).filter(Objects::nonNull).distinct().count();
	}

	/** Why the given user gets no mail, <code>null</code> if there is no reason. */
	private static Reason withholdReason(UserSettings user, UserProblems problems) {
		if (problems._due.isEmpty() && problems._blocked == null) {
			return Reason.ALREADY_NOTIFIED;
		}
		if (user == null || user.getEmail() == null || user.getEmail().isBlank()) {
			return Reason.NO_ADDRESS;
		}
		if (!user.isMailNotifications()) {
			return Reason.OPTED_OUT;
		}
		return problems._due.isEmpty() ? problems._blocked : null;
	}

	private static NotificationMail preview(SqlSession session, String userId, UserProblems problems) {
		DBUserSettings user = problems == null ? null : session.getMapper(Users.class).getSettingsRaw(userId);
		return user == null ? null : compose(session, user, problems._due.isEmpty() ? problems._all : problems._due);
	}

	private static NotificationMail compose(SqlSession session, UserSettings user,
			Map<ProblemCheck, List<Problem>> problems) {
		return NotificationMail.compose(user, problems,
			session.getMapper(DiagnosticsMapper.class).dongleTokens(user.getLogin()));
	}

	/** Whether there is a mail service to send with. */
	public boolean canSend() {
		return _mail.get() != null;
	}

	/**
	 * Sends one mail for each kind of problem with made-up data to the given user. Records nothing. Needs
	 * a mail service, see {@link #canSend()}.
	 *
	 * @return The number of mails sent.
	 */
	public int sendSamples(UserSettings receiver, long now) {
		MailService mail = _mail.get();
		UserDongle dongle = new UserDongle();
		dongle.setDeviceId("sample");
		dongle.setLabel("Sample");
		dongle.setLastAccess(now - 12 * DB.MILLIS_PER_DAY);

		int sent = 0;
		for (ProblemCheck check : _checks) {
			Problem problem = new Problem(dongle.getDeviceId(), receiver.getLogin(), dongle.getLastAccess(),
				"408 Request Timeout", false);
			NotificationMail message = NotificationMail.compose(receiver, Map.of(check, List.of(problem)), List.of(dongle));
			if (mail.sendNotificationMail(receiver, message.subject(), message.html())) {
				sent++;
			}
		}
		return sent;
	}
}
