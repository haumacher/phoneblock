/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import static org.junit.jupiter.api.Assertions.*;

import java.util.Random;

import org.junit.jupiter.api.Test;

import jakarta.servlet.http.HttpSession;

/**
 * The shared check of image and spoken code (#362).
 */
public class TestCaptchaChallenge {

	private static final String IMAGE = "a7k2xm";
	private static final String AUDIO = "407193";

	private static HttpSession session() {
		HttpSession session = FakeSession.create();
		new CaptchaChallenge(IMAGE, AUDIO, "de", 42L).store(session);
		return session;
	}

	@Test
	void imageCodeAccepted() {
		assertTrue(CaptchaChallenge.consume(session(), IMAGE));
		assertTrue(CaptchaChallenge.consume(session(), "  " + IMAGE + " "));
	}

	@Test
	void audioCodeAccepted() {
		assertTrue(CaptchaChallenge.consume(session(), AUDIO));
	}

	@Test
	void audioCodeWithBlanks() {
		assertTrue(CaptchaChallenge.consume(session(), "407 193"));
		assertTrue(CaptchaChallenge.consume(session(), " 4 0 7 1 9 3 "));
		assertTrue(CaptchaChallenge.consume(session(), "407 193"));
	}

	@Test
	void audioCodeInOtherDigitScripts() {
		// Arabic-Indic and full-width digits, as typed on Arabic or Chinese keyboards.
		assertTrue(CaptchaChallenge.consume(session(), "٤٠٧١٩٣"));
		assertTrue(CaptchaChallenge.consume(session(), "４０７１９３"));
	}

	@Test
	void wrongInputRejected() {
		assertFalse(CaptchaChallenge.consume(session(), "407194"));
		assertFalse(CaptchaChallenge.consume(session(), "40719"));
		assertFalse(CaptchaChallenge.consume(session(), "407-193"));
		assertFalse(CaptchaChallenge.consume(session(), "A7K2XM"));
		assertFalse(CaptchaChallenge.consume(session(), "a7k 2xm"));
		assertFalse(CaptchaChallenge.consume(session(), ""));
		assertFalse(CaptchaChallenge.consume(session(), "   "));
		assertFalse(CaptchaChallenge.consume(session(), null));
	}

	@Test
	void imageCodeOnlyOnce() {
		HttpSession session = session();
		assertTrue(CaptchaChallenge.consume(session, IMAGE));
		assertFalse(CaptchaChallenge.consume(session, IMAGE));
	}

	@Test
	void audioCodeOnlyOnce() {
		HttpSession session = session();
		assertTrue(CaptchaChallenge.consume(session, AUDIO));
		assertFalse(CaptchaChallenge.consume(session, AUDIO));
	}

	@Test
	void imageUseVoidsAudio() {
		HttpSession session = session();
		assertTrue(CaptchaChallenge.consume(session, IMAGE));
		assertFalse(CaptchaChallenge.consume(session, AUDIO));
		assertNull(CaptchaChallenge.get(session));
	}

	@Test
	void audioUseVoidsImage() {
		HttpSession session = session();
		assertTrue(CaptchaChallenge.consume(session, AUDIO));
		assertFalse(CaptchaChallenge.consume(session, IMAGE));
	}

	@Test
	void failedAttemptVoidsBoth() {
		HttpSession session = session();
		assertFalse(CaptchaChallenge.consume(session, "wrong"));
		assertFalse(CaptchaChallenge.consume(session, IMAGE));

		session = session();
		assertFalse(CaptchaChallenge.consume(session, "000000"));
		assertFalse(CaptchaChallenge.consume(session, AUDIO));
	}

	@Test
	void noChallenge() {
		assertFalse(CaptchaChallenge.consume(FakeSession.create(), AUDIO));
		assertFalse(CaptchaChallenge.consume(null, AUDIO));
	}

	@Test
	void legacyStringAttributeIgnored() {
		// A session from before the update holds the image text as plain string.
		HttpSession session = FakeSession.create();
		session.setAttribute(CaptchaChallenge.SESSION_ATTR, IMAGE);
		assertNull(CaptchaChallenge.get(session));
		assertFalse(CaptchaChallenge.consume(session, IMAGE));
		assertNull(session.getAttribute(CaptchaChallenge.SESSION_ATTR));
	}

	@Test
	void createdCode() {
		Random rnd = new Random(1);
		for (int n = 0; n < 100; n++) {
			CaptchaChallenge challenge = CaptchaChallenge.create(IMAGE, "fr", rnd);
			assertTrue(challenge.audioCode().matches("[0-9]{6}"), challenge.audioCode());
			assertEquals(IMAGE, challenge.imageText());
			assertEquals("fr", challenge.langTag());
		}
	}

}
