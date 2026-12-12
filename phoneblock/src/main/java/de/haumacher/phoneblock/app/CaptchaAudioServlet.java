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
 * Requesting it again plays the identical recording. The response must not be
 * cached: a new page creates a new captcha under the same URL.
 * </p>
 */
@WebServlet(urlPatterns = CaptchaAudioServlet.PATH)
public class CaptchaAudioServlet extends HttpServlet {

	/**
	 * Path of the recording.
	 */
	public static final String PATH = "/captcha-audio";

	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		resp.setHeader("Cache-Control", "no-store");

		CaptchaChallenge challenge = CaptchaChallenge.get(req.getSession(false));
		if (challenge == null) {
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_NOT_FOUND,
				I18N.getMessage(req, "error.captcha.audio.no-challenge"));
			return;
		}

		DigitClips clips = DigitClips.forLanguage(Language.fromTag(challenge.langTag()));
		byte[] wav = AudioCaptcha.render(challenge.audioCode(), clips, challenge.audioSeed());

		resp.setContentType("audio/wav");
		resp.setContentLength(wav.length);
		resp.getOutputStream().write(wav);
	}

}
