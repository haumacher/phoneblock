/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import java.io.Serializable;
import java.util.Random;

import jakarta.servlet.http.HttpSession;

/**
 * The running captcha of a session: the text in the image and the spoken digit
 * code (#362).
 *
 * <p>
 * Either code solves the captcha. The challenge is consumed by the first
 * attempt, successful or not, so after a wrong guess both codes are void.
 * </p>
 *
 * @param imageText The text in the captcha image.
 * @param audioCode The digits of the spoken code.
 * @param langTag The language the code is read out in.
 * @param audioSeed Determines the composition of the recording, so that listening
 *        again plays the same recording.
 */
public record CaptchaChallenge(String imageText, String audioCode, String langTag, long audioSeed)
		implements Serializable {

	/**
	 * Session attribute holding the {@link CaptchaChallenge}.
	 */
	public static final String SESSION_ATTR = "captcha";

	/**
	 * Creates a challenge for the given image text with a fresh spoken code.
	 *
	 * @param rnd The (secure) random source.
	 */
	public static CaptchaChallenge create(String imageText, String langTag, Random rnd) {
		return new CaptchaChallenge(imageText, AudioCaptcha.createCode(rnd), langTag, rnd.nextLong());
	}

	/**
	 * The ID of this challenge's recording, part of its URL.
	 *
	 * <p>
	 * Each challenge has its own recording URL, so that a browser never plays a
	 * cached recording of an earlier challenge (Firefox keeps media despite
	 * {@code no-store}), and a stale page asks for a recording that no longer
	 * exists instead of getting the code of another page. Derived from the seed
	 * by a mixing function, so the URL does not show the seed itself.
	 * </p>
	 */
	public String audioId() {
		long z = audioSeed + 0x9E3779B97F4A7C15L;
		z = (z ^ (z >>> 30)) * 0xBF58476D1CE4E5B9L;
		z = (z ^ (z >>> 27)) * 0x94D049BB133111EBL;
		z = z ^ (z >>> 31);
		return Long.toUnsignedString(z, 36);
	}

	/**
	 * Whether the given input solves this challenge.
	 *
	 * <p>
	 * The image text must match exactly (surrounding blanks ignored), the spoken
	 * code may contain blanks between the digits.
	 * </p>
	 */
	public boolean matches(String input) {
		if (input == null) {
			return false;
		}
		String trimmed = input.trim();
		if (!trimmed.isEmpty() && trimmed.equals(imageText)) {
			return true;
		}
		String digits = AudioCaptcha.normalizeInput(input);
		return digits != null && !digits.isEmpty() && digits.equals(audioCode);
	}

	/**
	 * Installs the challenge in the given session, replacing a previous one.
	 */
	public void store(HttpSession session) {
		session.setAttribute(SESSION_ATTR, this);
	}

	/**
	 * The running challenge of the given session, or {@code null}.
	 */
	public static CaptchaChallenge get(HttpSession session) {
		if (session == null) {
			return null;
		}
		Object value = session.getAttribute(SESSION_ATTR);
		return value instanceof CaptchaChallenge challenge ? challenge : null;
	}

	/**
	 * Checks the input against the running challenge of the session and removes
	 * the challenge, whatever the result.
	 *
	 * @return Whether there was a running challenge and the input solved it with
	 *         the image text or the spoken code.
	 */
	public static boolean consume(HttpSession session, String input) {
		CaptchaChallenge challenge = get(session);
		if (session != null) {
			session.removeAttribute(SESSION_ATTR);
		}
		return challenge != null && challenge.matches(input);
	}

}
