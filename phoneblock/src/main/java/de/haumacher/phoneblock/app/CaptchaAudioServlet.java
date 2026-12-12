/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.io.IOException;

import de.haumacher.phoneblock.captcha.AudioCaptcha;
import de.haumacher.phoneblock.captcha.CaptchaChallenge;
import de.haumacher.phoneblock.captcha.DigitClips;
import de.haumacher.phoneblock.shared.Language;
import de.haumacher.phoneblock.util.I18N;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Delivers the spoken code of the session's running captcha as WAV recording
 * (#362).
 *
 * <p>
 * Each captcha has its own URL ({@link #url(CaptchaChallenge)}): a request for
 * another than the running captcha is refused, so a browser can neither play a
 * cached recording of an earlier page nor get the code of a page opened in
 * another tab. Requesting it again plays the identical recording, so byte
 * ranges (which Firefox requests for media) are answered consistently with 206.
 * </p>
 */
@WebServlet(urlPatterns = CaptchaAudioServlet.PATH)
public class CaptchaAudioServlet extends HttpServlet {

	/**
	 * Path of the recording.
	 */
	public static final String PATH = "/captcha-audio";

	/**
	 * Parameter carrying the {@link CaptchaChallenge#audioId() ID} of the recording.
	 */
	public static final String ID_PARAM = "c";

	/**
	 * The path (without context path) of the given challenge's recording.
	 */
	public static String url(CaptchaChallenge challenge) {
		return PATH + "?" + ID_PARAM + "=" + challenge.audioId();
	}

	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		resp.setHeader("Cache-Control", "no-store");

		CaptchaChallenge challenge = CaptchaChallenge.get(req.getSession(false));
		if (challenge == null || !challenge.audioId().equals(req.getParameter(ID_PARAM))) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND,
				I18N.getMessage(req, "error.captcha.audio.no-challenge"));
			return;
		}

		DigitClips clips = DigitClips.forLanguage(Language.fromTag(challenge.langTag()));
		byte[] wav = AudioCaptcha.render(challenge.audioCode(), clips, challenge.audioSeed());

		resp.setHeader("Accept-Ranges", "bytes");
		resp.setContentType("audio/wav");

		long[] range = parseRange(req.getHeader("Range"), wav.length);
		if (range == null) {
			resp.setContentLength(wav.length);
			resp.getOutputStream().write(wav);
			return;
		}
		if (range.length == 0) {
			resp.setStatus(HttpServletResponse.SC_REQUESTED_RANGE_NOT_SATISFIABLE);
			resp.setHeader("Content-Range", "bytes */" + wav.length);
			return;
		}
		int from = (int) range[0];
		int to = (int) range[1];
		resp.setStatus(HttpServletResponse.SC_PARTIAL_CONTENT);
		resp.setHeader("Content-Range", "bytes " + from + "-" + to + "/" + wav.length);
		resp.setContentLength(to - from + 1);
		resp.getOutputStream().write(wav, from, to - from + 1);
	}

	/**
	 * Parses a single byte range ({@code bytes=a-b}, {@code bytes=a-}, {@code bytes=-n}).
	 *
	 * @return {@code null} to send the whole recording (no or unsupported range header), an empty
	 *         array if the range cannot be satisfied, otherwise the first and last byte (inclusive).
	 */
	static long[] parseRange(String header, int length) {
		if (header == null || !header.startsWith("bytes=") || header.indexOf(',') >= 0) {
			return null;
		}
		String spec = header.substring("bytes=".length()).trim();
		int dash = spec.indexOf('-');
		if (dash < 0) {
			return null;
		}
		try {
			String first = spec.substring(0, dash).trim();
			String last = spec.substring(dash + 1).trim();
			long from;
			long to;
			if (first.isEmpty()) {
				if (last.isEmpty()) {
					return null;
				}
				long suffix = Long.parseLong(last);
				if (suffix <= 0) {
					return new long[0];
				}
				from = Math.max(0, length - suffix);
				to = length - 1;
			} else {
				from = Long.parseLong(first);
				to = last.isEmpty() ? length - 1 : Math.min(Long.parseLong(last), length - 1);
			}
			if (from >= length || from > to) {
				return new long[0];
			}
			return new long[] { from, to };
		} catch (NumberFormatException ex) {
			return null;
		}
	}

}
