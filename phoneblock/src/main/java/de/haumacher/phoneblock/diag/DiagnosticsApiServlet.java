/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.diag;

import java.io.IOException;
import java.io.OutputStream;
import java.io.StringReader;
import java.io.StringWriter;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.regex.Pattern;
import java.util.regex.PatternSyntaxException;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.msgbuf.json.JsonReader;
import de.haumacher.msgbuf.json.JsonToken;
import de.haumacher.msgbuf.json.JsonWriter;
import de.haumacher.msgbuf.server.io.ReaderAdapter;
import de.haumacher.msgbuf.server.io.WriterAdapter;
import de.haumacher.phoneblock.app.LoginFilter;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.dongle.coredump.CoredumpStore;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * The diagnostics introspection REST API ({@code /api/admin/diag/*}) — the
 * primitive an agent (optionally via a thin MCP wrapper) drives to look at the
 * aggregated log signatures, to maintain the scrub rules and to see who gets which
 * mail (see {@link NotificationService}). Pure data API: the interactive Swagger UI
 * and the OpenAPI document that describe it are served by
 * {@link de.haumacher.phoneblock.app.api.AdminApiServlet} under the
 * {@code /api/admin/} umbrella (diagnostics is its first area), so this servlet
 * carries no docs plumbing.
 *
 * <p>Auth: every route requires the {@code accessDiagnostics} token capability;
 * activating or disabling a scrub rule, downloading a core dump and sending sample
 * mails additionally require {@code accessAdmin}. Both are enforced here (mirroring
 * the token-scope pattern of the other endpoints).</p>
 */
@WebServlet(urlPatterns = DiagnosticsApiServlet.URL_PATTERN)
public class DiagnosticsApiServlet extends HttpServlet {

	private static final Logger LOG = LoggerFactory.getLogger(DiagnosticsApiServlet.class);

	/** The servlet path (matched by {@code BasicLoginFilter} for the capability check). */
	public static final String SERVLET_PATH = "/api/admin/diag";

	/** The full URL pattern this servlet is mapped to. */
	public static final String URL_PATTERN = SERVLET_PATH + "/*";

	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		if (!authorize(req, resp, false)) {
			return;
		}
		String path = path(req);
		if (path.equals("/coredumps")) {
			listCoredumps(req, resp);
			return;
		}
		if (path.startsWith("/coredumps/")) {
			downloadCoredump(req, resp, path.substring("/coredumps/".length()));
			return;
		}
		try (SqlSession session = DBService.getInstance().openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			if (path.equals("/signatures")) {
				listSignatures(req, resp, mapper);
			} else if (path.startsWith("/signatures/")) {
				signatureDetail(resp, mapper, path.substring("/signatures/".length()));
			} else if (path.equals("/scrub")) {
				listScrub(req, resp, mapper);
			} else if (path.equals("/notifications")) {
				listNotifications(req, resp, mapper);
			} else if (path.equals("/ingest/status")) {
				ingestStatus(resp, mapper);
			} else if (path.startsWith("/origins/") && path.endsWith("/timeline")) {
				originTimeline(req, resp, mapper, path);
			} else {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND, "Unknown resource: " + path);
			}
		}
	}

	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		if (!authorize(req, resp, false)) {
			return;
		}
		String path = path(req);
		if (path.equals("/mail/dryrun")) {
			mailDryRun(req, resp);
			return;
		}
		try (SqlSession session = DBService.getInstance().openSession()) {
			DiagnosticsMapper mapper = session.getMapper(DiagnosticsMapper.class);
			if (path.equals("/scrub")) {
				createScrub(req, resp, session, mapper);
			} else if (path.matches("/scrub/\\d+/state")) {
				setScrubState(req, resp, session, mapper, scrubId(path));
			} else if (path.equals("/scrub/audit")) {
				auditSamples(req, resp, mapper);
			} else {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND, "Unknown resource: " + path);
			}
		}
	}

	// ---- Read ----

	private void listSignatures(HttpServletRequest req, HttpServletResponse resp, DiagnosticsMapper mapper)
			throws IOException {
		String source = trimToNull(req.getParameter("source"));
		int limit = intParam(req, "limit", 100);
		List<SignatureRow> all = mapper.listSignatures(source);
		writeJson(resp, w -> {
			w.beginArray();
			int n = 0;
			for (SignatureRow s : all) {
				if (n++ >= limit) {
					break;
				}
				writeSignature(w, s);
			}
			w.endArray();
		});
	}

	private void signatureDetail(HttpServletResponse resp, DiagnosticsMapper mapper, String sigId) throws IOException {
		SignatureRow sig = mapper.getSignature(sigId);
		if (sig == null) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND, "No such signature.");
			return;
		}
		List<Map<String, Object>> samples = mapper.listSamples(sigId, 20);
		writeJson(resp, w -> {
			w.beginObject();
			w.name("signature");
			writeSignature(w, sig);
			w.name("samples").beginArray();
			for (Map<String, Object> s : samples) {
				w.beginObject();
				w.name("receivedMs").value(asLong(s.get("RECEIVEDMS")));
				w.name("severity").value(str(s.get("SEVERITY")));
				// Optional source-specific attribute: the reporter uptime in seconds
				// (the dongle fills it; other sources leave it null).
				w.name("uptimeS");
				writeValue(w, s.get("UPTIMES"));
				w.name("tag").value(str(s.get("TAG")));
				w.name("originId").value(str(s.get("ORIGINID")));
				w.name("message").value(str(s.get("MESSAGESCRUBBED")));
				w.endObject();
			}
			w.endArray();
			w.endObject();
		});
	}

	// ---- Core dumps ----

	/**
	 * Lists the core dumps dongles uploaded to {@code /api/dongle/coredump},
	 * newest first.
	 */
	private void listCoredumps(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		CoredumpStore store = coredumpStore(resp);
		if (store == null) {
			return;
		}
		List<CoredumpStore.Entry> entries = store.list(
			trimToNull(req.getParameter("fw")),
			trimToNull(req.getParameter("user")),
			parseLong(req.getParameter("since"), 0),
			intParam(req, "limit", 100));
		writeJson(resp, w -> {
			w.beginArray();
			for (CoredumpStore.Entry e : entries) {
				w.beginObject();
				w.name("id").value(e.id());
				w.name("fw").value(e.fw());
				w.name("name").value(e.name());
				w.name("user").value(e.user());
				w.name("created").value(e.created());
				w.name("size").value(e.size());
				w.endObject();
			}
			w.endArray();
		});
	}

	/**
	 * Serves one raw core dump ({@code /coredumps/<fw>/<name>}). Admin-gated: a
	 * dump is an unscrubbed RAM image and may carry the device's credentials.
	 */
	private void downloadCoredump(HttpServletRequest req, HttpServletResponse resp, String id) throws IOException {
		if (!authorize(req, resp, true, "Downloading a core dump requires the admin capability.")) {
			return;
		}
		CoredumpStore store = coredumpStore(resp);
		if (store == null) {
			return;
		}
		int slash = id.indexOf('/');
		CoredumpStore.Entry entry = slash < 0 ? null : store.get(id.substring(0, slash), id.substring(slash + 1));
		if (entry == null) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND, "No such core dump: " + id);
			return;
		}
		resp.setContentType("application/octet-stream");
		resp.setContentLengthLong(entry.size());
		resp.setHeader("Content-Disposition", "attachment; filename=\"" + entry.name() + "\"");
		try (OutputStream out = resp.getOutputStream()) {
			Files.copy(entry.file().toPath(), out);
		}
	}

	private static CoredumpStore coredumpStore(HttpServletResponse resp) throws IOException {
		CoredumpStore store = CoredumpStore.configured();
		if (store == null) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_SERVICE_UNAVAILABLE,
				"Core dump storage is not configured (JNDI coredump/dir).");
		}
		return store;
	}

	private void listScrub(HttpServletRequest req, HttpServletResponse resp, DiagnosticsMapper mapper)
			throws IOException {
		List<DiagScrubRule> rules = mapper.listScrubRules(trimToNull(req.getParameter("state")));
		writeJson(resp, w -> {
			w.beginArray();
			for (DiagScrubRule r : rules) {
				writeScrub(w, r);
			}
			w.endArray();
		});
	}

	private void listNotifications(HttpServletRequest req, HttpServletResponse resp, DiagnosticsMapper mapper)
			throws IOException {
		String source = trimToNull(req.getParameter("source"));
		String check = trimToNull(req.getParameter("check"));
		String state = trimToNull(req.getParameter("state"));
		long since = parseLong(req.getParameter("since"), 0);
		int limit = intParam(req, "limit", 200);
		List<Map<String, Object>> rows = mapper.listNotifications(source, check, state, since, limit);
		writeJson(resp, w -> writeRows(w, rows));
	}

	private void ingestStatus(HttpServletResponse resp, DiagnosticsMapper mapper) throws IOException {
		IngestCursor cursor = mapper.getCursor("server");
		long now = System.currentTimeMillis();
		long lastTs = cursor == null ? 0 : cursor.getLastLineTs();
		writeJson(resp, w -> {
			w.beginObject();
			w.name("streamId").value("server");
			w.name("segmentCount").value(cursor == null ? -1 : cursor.getSegmentCount());
			w.name("byteOffset").value(cursor == null ? 0 : cursor.getByteOffset());
			w.name("lastLineTs").value(lastTs);
			w.name("lagMs").value(lastTs == 0 ? -1 : now - lastTs);
			w.name("signatures").value(mapper.countSignatures());
			w.name("originSignatures").value(mapper.countOriginSignatures());
			w.name("totalEvents").value(mapper.totalEvents());
			w.name("samples").value(mapper.countAllSamples());
			w.endObject();
		});
	}

	private void originTimeline(HttpServletRequest req, HttpServletResponse resp, DiagnosticsMapper mapper,
			String path) throws IOException {
		// "/origins/<source>/<originId>/timeline"
		String middle = path.substring("/origins/".length(), path.length() - "/timeline".length());
		int slash = middle.indexOf('/');
		if (slash < 0) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
				"Path must be /origins/{source}/{originId}/timeline.");
			return;
		}
		String source = middle.substring(0, slash);
		String originId = middle.substring(slash + 1);
		long since = parseLong(req.getParameter("since"), 0);
		List<Map<String, Object>> rows = mapper.originTimeline(source, originId, since);
		writeJson(resp, w -> writeRows(w, rows));
	}

	// ---- Author / experiment (scrub) ----

	/**
	 * Creates a scrub rule. A new rule only ever <em>adds</em> masking
	 * (tightening), so it lands {@code LIVE} immediately under
	 * {@code accessDiagnostics} — matching the design's asymmetric gate. The
	 * relaxing direction (disabling a rule) is the admin-gated
	 * {@code /scrub/{id}/state} transition.
	 */
	private void createScrub(HttpServletRequest req, HttpServletResponse resp, SqlSession session,
			DiagnosticsMapper mapper) throws IOException {
		Map<String, String> body = readObject(req);
		String pattern = body.get("pattern");
		if (pattern == null || pattern.isBlank()) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST, "pattern is required.");
			return;
		}
		try {
			Pattern.compile(pattern);
		} catch (PatternSyntaxException ex) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST, "Invalid pattern: " + ex.getMessage());
			return;
		}
		String appliesTo = body.getOrDefault("appliesTo", DiagScrubRule.BOTH);
		if (!DiagScrubRule.BOTH.equals(appliesTo) && !DiagScrubRule.SIGNATURE.equals(appliesTo)
				&& !DiagScrubRule.SAMPLE.equals(appliesTo)) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
				"appliesTo must be SIGNATURE, SAMPLE or BOTH.");
			return;
		}
		// A new rule defaults to DRAFT (the model default): masking is layered onto
		// the built-in scrubber only for LIVE rows, so an agent can propose a rule and
		// audit it against real samples before it shapes any signature. Creating one
		// directly LIVE is a promotion and carries the same admin gate as
		// POST /scrub/{id}/state.
		String state = body.getOrDefault("state", DiagScrubRule.DRAFT);
		if (!DiagScrubRule.DRAFT.equals(state) && !DiagScrubRule.LIVE.equals(state)
				&& !DiagScrubRule.DISABLED.equals(state)) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
				"state must be one of DRAFT, LIVE, DISABLED.");
			return;
		}
		if (DiagScrubRule.LIVE.equals(state) && !authorize(req, resp, true)) {
			return;
		}
		DiagScrubRule rule = new DiagScrubRule();
		rule.setName(body.getOrDefault("name", ""));
		rule.setSource(trimToNull(body.get("source")));
		rule.setPattern(pattern);
		rule.setReplacement(body.getOrDefault("replacement", ""));
		rule.setAppliesTo(appliesTo);
		rule.setState(state);
		rule.setVersion(1);
		rule.setAuthor(LoginFilter.getAuthenticatedUser(req));
		rule.setUpdated(System.currentTimeMillis());
		mapper.insertScrubRule(rule);
		bumpRulesetVersion(session);
		session.commit();
		LOG.info("Diagnostics scrub rule {} created {} by {}.", rule.getId(), rule.getState(), rule.getAuthor());
		writeJson(resp, w -> writeScrub(w, rule));
	}

	/**
	 * Changes a scrub rule's state. Disabling relaxes the anonymizer (retains more
	 * text) and re-enabling re-tightens; both are outward-affecting anonymizer
	 * changes, so this transition requires {@code accessAdmin}.
	 */
	private void setScrubState(HttpServletRequest req, HttpServletResponse resp, SqlSession session,
			DiagnosticsMapper mapper, long id) throws IOException {
		if (!authorize(req, resp, true)) {
			return;
		}
		Map<String, String> body = readObject(req);
		String state = body.get("state");
		if (!DiagScrubRule.LIVE.equals(state) && !DiagScrubRule.DISABLED.equals(state)
				&& !DiagScrubRule.DRAFT.equals(state)) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
				"state must be one of DRAFT, LIVE, DISABLED.");
			return;
		}
		if (mapper.getScrubRule(id) == null) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND, "No such scrub rule.");
			return;
		}
		mapper.setScrubRuleState(id, state, System.currentTimeMillis());
		bumpRulesetVersion(session);
		session.commit();
		LOG.info("Diagnostics scrub rule {} state -> {} by {}.", id, state, LoginFilter.getAuthenticatedUser(req));
		writeJson(resp, w -> {
			w.beginObject();
			w.name("id").value(id);
			w.name("state").value(state);
			w.endObject();
		});
	}

	/**
	 * Scans retained samples for PII shapes that survived scrubbing. With a
	 * {@code candidatePattern} it reports the samples that pattern would newly
	 * mask (so an agent can test a proposed scrub rule against real data); without
	 * one it applies a set of built-in "suspicious shape" probes. No side effects.
	 */
	private void auditSamples(HttpServletRequest req, HttpServletResponse resp, DiagnosticsMapper mapper)
			throws IOException {
		Map<String, String> body = readObject(req);
		String source = trimToNull(body.get("source"));
		int limit = parseInt(body.get("limit"), 500);
		List<Pattern> probes = new ArrayList<>();
		String candidate = trimToNull(body.get("candidatePattern"));
		if (candidate != null) {
			try {
				probes.add(Pattern.compile(candidate));
			} catch (PatternSyntaxException ex) {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
					"Invalid candidatePattern: " + ex.getMessage());
				return;
			}
		} else {
			// Default probes: email-ish, IPv4, and a long bare digit run (a phone or
			// account number that the conservative baseline leaves untouched).
			probes.add(Pattern.compile("[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}"));
			probes.add(Pattern.compile("\\b(?:\\d{1,3}\\.){3}\\d{1,3}\\b"));
			probes.add(Pattern.compile("\\b\\d{7,}\\b"));
		}
		List<Map<String, Object>> samples = mapper.recentSamples(source, limit);
		List<Map<String, Object>> matches = new ArrayList<>();
		for (Map<String, Object> s : samples) {
			String message = str(s.get("message"));
			for (Pattern p : probes) {
				if (p.matcher(message).find()) {
					matches.add(s);
					break;
				}
			}
		}
		writeJson(resp, w -> {
			w.beginObject();
			w.name("scanned").value(samples.size());
			w.name("matched").value(matches.size());
			w.name("matches");
			writeRows(w, matches);
			w.endObject();
		});
	}

	/**
	 * Shows what the next daily run of the notification mails would do. Sends nothing, except sample
	 * mails to the calling admin on request.
	 */
	private void mailDryRun(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		Map<String, String> body = readObject(req);
		String user = trimToNull(body.get("user"));
		boolean samples = Boolean.parseBoolean(body.get("samples"));
		if (samples && !authorize(req, resp, true, "Sending sample mails requires the admin capability.")) {
			return;
		}

		NotificationService service = NotificationService.getInstance();
		long now = System.currentTimeMillis();
		int samplesSent = 0;
		if (samples) {
			UserSettings admin = DBService.getInstance().getSettings(LoginFilter.getAuthenticatedUser(req));
			if (admin.getEmail() == null || admin.getEmail().isBlank()) {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
					"Your account has no e-mail address to send the sample mails to.");
				return;
			}
			if (!service.canSend()) {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_SERVICE_UNAVAILABLE, "No mail service configured.");
				return;
			}
			samplesSent = service.sendSamples(admin, now);
		}

		int sent = samplesSent;
		NotificationService.Result result = service.dryRun(now, user);
		writeJson(resp, w -> {
			w.beginObject();
			w.name("checks").beginArray();
			for (NotificationService.CheckResult check : result.checks()) {
				w.beginObject();
				w.name("name").value(check.name());
				w.name("enabled").value(check.enabled());
				w.name("devices").value(check.devices());
				w.name("users").value(check.users());
				w.name("newUsers").value(check.newUsers());
				w.name("failed").value(check.failed());
				w.endObject();
			}
			w.endArray();
			w.name("mails").value(result.mails());
			w.name("waiting").value(result.waiting());
			w.name("withheld").beginArray();
			for (Map.Entry<String, NotificationService.Reason> entry : result.withheld().entrySet()) {
				w.beginObject();
				w.name("userId").value(entry.getKey());
				w.name("reason").value(entry.getValue().name());
				w.endObject();
			}
			w.endArray();
			w.name("samplesSent").value(sent);
			w.name("preview");
			NotificationMail preview = result.preview();
			if (preview == null) {
				w.nullValue();
			} else {
				w.beginObject();
				w.name("lang").value(preview.lang());
				w.name("subject").value(preview.subject());
				w.name("html").value(preview.html());
				w.endObject();
			}
			w.endObject();
		});
	}

	// ---- helpers ----

	/**
	 * Enforces the token capability. {@code needAdmin=false} requires
	 * {@code accessDiagnostics}; {@code true} additionally requires
	 * {@code accessAdmin}. Writes the error response and returns {@code false} when
	 * unauthorized.
	 */
	private boolean authorize(HttpServletRequest req, HttpServletResponse resp, boolean needAdmin) throws IOException {
		return authorize(req, resp, needAdmin, "Changing the active scrub rules requires the admin capability.");
	}

	private boolean authorize(HttpServletRequest req, HttpServletResponse resp, boolean needAdmin,
			String adminMessage) throws IOException {
		AuthToken auth = LoginFilter.getAuthorization(req);
		if (auth == null || !auth.isAccessDiagnostics()) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_UNAUTHORIZED,
				"A token with the diagnostics capability is required.");
			return false;
		}
		if (needAdmin && !auth.isAccessAdmin()) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_FORBIDDEN, adminMessage);
			return false;
		}
		return true;
	}

	private void bumpRulesetVersion(SqlSession session) {
		de.haumacher.phoneblock.db.Users users = session.getMapper(de.haumacher.phoneblock.db.Users.class);
		String current = users.getProperty("diag.ruleset.version");
		long next = parseLong(current, 0) + 1;
		users.updateProperty("diag.ruleset.version", Long.toString(next));
	}

	private static void writeSignature(JsonWriter w, SignatureRow s) throws IOException {
		w.beginObject();
		w.name("sigId").value(s.getSigId());
		w.name("source").value(s.getSource());
		w.name("signature").value(s.getSignature());
		w.name("tag").value(s.getTag());
		w.name("totalEvents").value(s.getTotalEvents());
		w.name("firstSeen").value(s.getFirstSeen());
		w.name("lastSeen").value(s.getLastSeen());
		w.endObject();
	}

	private static void writeScrub(JsonWriter w, DiagScrubRule r) throws IOException {
		w.beginObject();
		w.name("id").value(r.getId());
		w.name("name").value(r.getName());
		w.name("source"); nullable(w, r.getSource());
		w.name("pattern").value(r.getPattern());
		w.name("replacement").value(r.getReplacement());
		w.name("appliesTo").value(r.getAppliesTo());
		w.name("state").value(r.getState());
		w.name("version").value(r.getVersion());
		w.name("author").value(r.getAuthor());
		w.name("updated").value(r.getUpdated());
		w.endObject();
	}

	/** Writes a list of column-keyed rows as a JSON array of objects. */
	private static void writeRows(JsonWriter w, List<Map<String, Object>> rows) throws IOException {
		w.beginArray();
		for (Map<String, Object> row : rows) {
			w.beginObject();
			for (Map.Entry<String, Object> e : row.entrySet()) {
				w.name(e.getKey());
				writeValue(w, e.getValue());
			}
			w.endObject();
		}
		w.endArray();
	}

	private static void writeValue(JsonWriter w, Object v) throws IOException {
		if (v == null) {
			w.nullValue();
		} else if (v instanceof Boolean b) {
			w.value(b.booleanValue());
		} else if (v instanceof Number n) {
			w.value(n.longValue());
		} else {
			w.value(v.toString());
		}
	}

	private static void nullable(JsonWriter w, String v) throws IOException {
		if (v == null) {
			w.nullValue();
		} else {
			w.value(v);
		}
	}

	private interface JsonBody {
		void write(JsonWriter w) throws IOException;
	}

	private static void writeJson(HttpServletResponse resp, JsonBody body) throws IOException {
		resp.setContentType("application/json");
		resp.setCharacterEncoding("UTF-8");
		try (JsonWriter w = new JsonWriter(new WriterAdapter(resp.getWriter()))) {
			body.write(w);
		}
	}

	/** The simple values of the JSON object in the request, none if there is no body. */
	private static Map<String, String> readObject(HttpServletRequest req) throws IOException {
		Map<String, String> m = new HashMap<>();
		StringWriter body = new StringWriter();
		req.getReader().transferTo(body);
		if (body.toString().isBlank()) {
			return m;
		}
		try (JsonReader in = new JsonReader(new ReaderAdapter(new StringReader(body.toString())))) {
			in.setLenient(true);
			in.beginObject();
			while (in.hasNext()) {
				String name = in.nextName();
				JsonToken t = in.peek();
				if (t == JsonToken.NULL) {
					in.nextNull();
				} else if (t == JsonToken.BOOLEAN) {
					m.put(name, Boolean.toString(in.nextBoolean()));
				} else if (t == JsonToken.NUMBER) {
					m.put(name, Long.toString(in.nextLong()));
				} else if (t == JsonToken.STRING) {
					m.put(name, in.nextString());
				} else {
					in.skipValue();
				}
			}
			in.endObject();
		}
		return m;
	}

	private static String path(HttpServletRequest req) {
		String p = req.getPathInfo();
		return p == null ? "/" : p;
	}

	private static long scrubId(String path) {
		// "/scrub/<id>/state"
		String s = path.substring("/scrub/".length());
		return parseLong(s.substring(0, s.indexOf('/')), -1);
	}

	private static String trimToNull(String s) {
		return s == null || s.isBlank() ? null : s.trim();
	}

	private static int intParam(HttpServletRequest req, String name, int def) {
		return parseInt(req.getParameter(name), def);
	}

	private static int parseInt(String s, int def) {
		try {
			return s == null ? def : Integer.parseInt(s.trim());
		} catch (NumberFormatException ex) {
			return def;
		}
	}

	private static long parseLong(String s, long def) {
		try {
			return s == null ? def : Long.parseLong(s.trim());
		} catch (NumberFormatException ex) {
			return def;
		}
	}

	private static long asLong(Object o) {
		return o instanceof Number n ? n.longValue() : 0;
	}

	private static String str(Object o) {
		return o == null ? "" : o.toString();
	}
}
