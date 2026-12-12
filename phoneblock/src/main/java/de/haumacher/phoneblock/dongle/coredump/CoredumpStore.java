/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.dongle.coredump;

import java.io.File;
import java.time.LocalDateTime;
import java.time.ZoneOffset;
import java.time.format.DateTimeFormatter;
import java.time.format.DateTimeParseException;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.jndi.JNDIProperties;

/**
 * The on-disk layout of uploaded dongle core dumps, shared by the upload
 * endpoint ({@link CoredumpServlet}) and the admin API that lists and serves
 * them ({@code /api/admin/diag/coredumps}).
 *
 * <p>Layout: {@code <coredump.dir>/<firmware-version>/<user>-<yyyyMMdd-HHmmss>.coredump}.
 * Both path components are restricted to {@code [A-Za-z0-9._-]} by
 * {@link #sanitizeToken(String, String)} on write, and the same rule is checked
 * on read, so no request can address a file outside the storage directory.</p>
 */
public class CoredumpStore {

	private static final Logger LOG = LoggerFactory.getLogger(CoredumpStore.class);

	/** File extension of a completely written dump. */
	public static final String SUFFIX = ".coredump";

	/** Timestamp format in the file name (UTC). */
	static final DateTimeFormatter TIMESTAMP =
		DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss").withZone(ZoneOffset.UTC);

	private static final Pattern SAFE_TOKEN = Pattern.compile("[A-Za-z0-9._-]{1,128}");

	private static final Pattern FILE_NAME = Pattern.compile("(.+)-(\\d{8}-\\d{6})" + Pattern.quote(SUFFIX));

	/**
	 * One stored dump.
	 *
	 * @param fw The firmware version directory.
	 * @param name The file name within that directory.
	 * @param user The uploading user (the authenticated login name).
	 * @param created Upload time in Unix milliseconds (from the file name, the
	 *        file's modification time as fallback).
	 * @param size The file size in bytes.
	 * @param file The file itself.
	 */
	public record Entry(String fw, String name, String user, long created, long size, File file) {
		/** The id used in URLs: {@code <fw>/<name>}. */
		public String id() {
			return fw + "/" + name;
		}
	}

	private final File _baseDir;

	/**
	 * Creates a {@link CoredumpStore} on the given base directory.
	 */
	public CoredumpStore(File baseDir) {
		_baseDir = baseDir;
	}

	/**
	 * The store configured via JNDI {@code coredump/dir} (system property
	 * {@code coredump.dir}), or {@code null} if storage is not configured.
	 */
	public static CoredumpStore configured() {
		try {
			String value = new JNDIProperties().lookupString("coredump.dir");
			if (value == null || value.isBlank()) {
				return null;
			}
			return new CoredumpStore(new File(value));
		} catch (Exception ex) {
			LOG.warn("JNDI lookup for coredump/dir failed: {}", ex.getMessage());
			return null;
		}
	}

	/**
	 * The base directory.
	 */
	public File getBaseDir() {
		return _baseDir;
	}

	/**
	 * The file a new dump of the given user for the given firmware version is
	 * written to.
	 */
	public File newDumpFile(String fw, String user, long now) {
		File versionDir = new File(_baseDir, sanitizeToken(fw, "unknown"));
		return new File(versionDir,
			sanitizeToken(user, "anonymous") + "-" + TIMESTAMP.format(java.time.Instant.ofEpochMilli(now)) + SUFFIX);
	}

	/**
	 * Lists the stored dumps, newest first.
	 *
	 * @param fw Restrict to this firmware version, or {@code null} for all.
	 * @param user Restrict to this user, or {@code null} for all.
	 * @param since Only dumps created at or after this Unix-millis timestamp.
	 * @param limit Maximum number of entries.
	 */
	public List<Entry> list(String fw, String user, long since, int limit) {
		List<Entry> result = new ArrayList<>();
		File[] versionDirs;
		if (fw != null) {
			if (!isSafe(fw)) {
				return result;
			}
			versionDirs = new File[] { new File(_baseDir, fw) };
		} else {
			versionDirs = _baseDir.listFiles(File::isDirectory);
		}
		if (versionDirs == null) {
			return result;
		}
		for (File versionDir : versionDirs) {
			File[] files = versionDir.listFiles(f -> f.isFile() && f.getName().endsWith(SUFFIX));
			if (files == null) {
				continue;
			}
			for (File file : files) {
				Entry entry = entry(versionDir.getName(), file);
				if (user != null && !user.equals(entry.user())) {
					continue;
				}
				if (entry.created() < since) {
					continue;
				}
				result.add(entry);
			}
		}
		result.sort(Comparator.comparingLong(Entry::created).reversed().thenComparing(Entry::id));
		if (result.size() > limit) {
			return new ArrayList<>(result.subList(0, Math.max(0, limit)));
		}
		return result;
	}

	/**
	 * Looks up a single dump by its firmware version and file name.
	 *
	 * @return The entry, or {@code null} if the name is not a valid dump name
	 *         or no such dump exists.
	 */
	public Entry get(String fw, String name) {
		if (!isSafe(fw) || !isSafe(name) || !name.endsWith(SUFFIX)) {
			return null;
		}
		File file = new File(new File(_baseDir, fw), name);
		if (!file.isFile()) {
			return null;
		}
		return entry(fw, file);
	}

	private static Entry entry(String fw, File file) {
		String name = file.getName();
		String user = name.substring(0, name.length() - SUFFIX.length());
		long created = file.lastModified();
		Matcher matcher = FILE_NAME.matcher(name);
		if (matcher.matches()) {
			user = matcher.group(1);
			try {
				created = LocalDateTime.parse(matcher.group(2), TIMESTAMP).toInstant(ZoneOffset.UTC).toEpochMilli();
			} catch (DateTimeParseException ex) {
				// Keep the modification time.
			}
		}
		return new Entry(fw, name, user, created, file.length(), file);
	}

	/**
	 * Whether the given path component is one {@link #sanitizeToken(String, String)}
	 * could have produced.
	 */
	static boolean isSafe(String token) {
		return token != null && SAFE_TOKEN.matcher(token).matches() && !token.equals(".") && !token.equals("..");
	}

	/**
	 * Whitelist firmware version and user name to a filename-safe charset.
	 * Anything outside [A-Za-z0-9._-] becomes '_'. Empty or null falls
	 * back to {@code fallback} so we never produce an empty path segment.
	 */
	static String sanitizeToken(String value, String fallback) {
		if (value == null) return fallback;
		StringBuilder sb = new StringBuilder(value.length());
		for (int i = 0; i < value.length(); i++) {
			char c = value.charAt(i);
			boolean ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
					|| (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
			sb.append(ok ? c : '_');
		}
		String out = sb.toString();
		if (out.isEmpty() || out.equals(".") || out.equals("..")) return fallback;
		// Hard-cap to a sane length for path-component sanity.
		if (out.length() > 64) out = out.substring(0, 64);
		return out;
	}
}
