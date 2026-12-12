/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.dongle.coredump;

import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.app.LoginFilter;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Receives a raw ESP-IDF core dump that the PhoneBlock dongle uploads on
 * the boot following a panic. The payload is the verbatim flash region
 * written by {@code esp_core_dump_to_flash}, not an ELF — decode with
 * {@code esp-coredump info_corefile -t raw -c <file.coredump>
 * phoneblock_dongle.elf}, where the matching {@code phoneblock_dongle.elf}
 * lives in the CDN release directory.
 *
 * <p>Stored dumps are listed and downloaded through the admin API
 * ({@code /api/admin/diag/coredumps}, see {@link CoredumpStore}).
 *
 * <p>Storage location is configured via JNDI {@code coredump/dir}. If the
 * key is unset the servlet returns 503 — the dongle treats that as
 * "keep the dump for the next boot", so flipping storage on later
 * reclaims dumps that crashed devices already carry.
 */
@WebServlet(urlPatterns = CoredumpServlet.URL_PATTERN)
public class CoredumpServlet extends HttpServlet {

	private static final Logger LOG = LoggerFactory.getLogger(CoredumpServlet.class);

	public static final String URL_PATTERN = "/api/dongle/coredump";

	/**
	 * Hard cap on the request body. Matches the dongle's coredump
	 * partition size (52 KB, see partitions.csv) — anything larger is
	 * either a buggy client or an abuse probe and is rejected without
	 * touching disk.
	 */
	static final int MAX_BODY_BYTES = 52 * 1024;

	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String userName = LoginFilter.getAuthenticatedUser(req);
		if (userName == null) {
			// Not using ServletUtil.sendAuthenticationRequest here: this
			// is a non-interactive Bearer-token endpoint, no WWW-Authenticate
			// challenge is appropriate.
			resp.setStatus(HttpServletResponse.SC_UNAUTHORIZED);
			return;
		}

		CoredumpStore store = CoredumpStore.configured();
		if (store == null) {
			// JNDI key unset — the dongle keeps its dump and tries on the
			// next boot, so the operator can flip storage on without
			// losing dumps already in the field.
			resp.setStatus(HttpServletResponse.SC_SERVICE_UNAVAILABLE);
			return;
		}

		// Cheap pre-check on the declared length before we start streaming.
		int declared = req.getContentLength();
		if (declared > MAX_BODY_BYTES) {
			resp.setStatus(HttpServletResponse.SC_REQUEST_ENTITY_TOO_LARGE);
			return;
		}

		File finalFile = store.newDumpFile(req.getParameter("fw"), userName, System.currentTimeMillis());
		File versionDir = finalFile.getParentFile();
		if (!versionDir.exists() && !versionDir.mkdirs()) {
			LOG.error("Failed to create coredump directory: {}", versionDir);
			resp.setStatus(HttpServletResponse.SC_INTERNAL_SERVER_ERROR);
			return;
		}

		File tmpFile = new File(versionDir, finalFile.getName() + ".tmp");

		try (InputStream in = req.getInputStream();
		     BufferedOutputStream out = new BufferedOutputStream(new FileOutputStream(tmpFile))) {
			byte[] chunk = new byte[8 * 1024];
			int total = 0;
			while (true) {
				int read = in.read(chunk);
				if (read < 0) break;
				total += read;
				if (total > MAX_BODY_BYTES) {
					out.close();
					tmpFile.delete();
					resp.setStatus(HttpServletResponse.SC_REQUEST_ENTITY_TOO_LARGE);
					return;
				}
				out.write(chunk, 0, read);
			}
			out.flush();
		} catch (IOException ex) {
			tmpFile.delete();
			throw ex;
		}

		// Atomic flip: readers (the admin API listing, CoredumpStore) only
		// ever see the fully-written file.
		Files.move(tmpFile.toPath(), finalFile.toPath(), StandardCopyOption.ATOMIC_MOVE);

		LOG.info("Stored coredump from user '{}' ({} bytes) at {}",
			userName, finalFile.length(), finalFile);
		resp.setStatus(HttpServletResponse.SC_NO_CONTENT);
	}
}
