/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.*;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.captcha.CaptchaChallenge;
import de.haumacher.phoneblock.captcha.FakeSession;
import de.haumacher.phoneblock.captcha.Wav;
import de.haumacher.phoneblock.util.I18N;
import jakarta.servlet.ServletException;
import jakarta.servlet.ServletOutputStream;
import jakarta.servlet.WriteListener;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;
import jakarta.servlet.http.HttpSession;

/**
 * The recording of the spoken captcha code (#362).
 */
public class TestCaptchaAudioServlet {

	private final CaptchaAudioServlet _servlet = new CaptchaAudioServlet();

	static class Result {
		int status = HttpServletResponse.SC_OK;
		String contentType;
		final Map<String, String> headers = new HashMap<>();
		final ByteArrayOutputStream body = new ByteArrayOutputStream();
		final StringWriter text = new StringWriter();
	}

	@Test
	void noSession() throws Exception {
		Result result = get(null);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, result.status);
		assertEquals("no-store", result.headers.get("Cache-Control"));
		assertEquals(I18N.getMessage(Locale.GERMAN, "error.captcha.audio.no-challenge"), result.text.toString());
	}

	@Test
	void noRunningCaptcha() throws Exception {
		HttpSession session = FakeSession.create();
		Result result = get(session);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, result.status);
		assertFalse(result.text.toString().isBlank());

		// A consumed captcha is not running any more.
		new CaptchaChallenge("a7k2xm", "407193", "de", 1L).store(session);
		CaptchaChallenge.consume(session, "wrong");
		assertEquals(HttpServletResponse.SC_NOT_FOUND, get(session).status);
	}

	@Test
	void recording() throws Exception {
		HttpSession session = FakeSession.create();
		new CaptchaChallenge("a7k2xm", "407193", "en-US", 77L).store(session);

		Result result = get(session);
		assertEquals(HttpServletResponse.SC_OK, result.status);
		assertEquals("audio/wav", result.contentType);
		assertEquals("no-store", result.headers.get("Cache-Control"));
		byte[] wav = result.body.toByteArray();
		assertEquals(Integer.toString(wav.length), result.headers.get("Content-Length"));
		Wav.Samples samples = Wav.read(wav);
		assertTrue(samples.data().length > samples.sampleRate() * 3, "At least 3 s for six digits.");

		// Listening again plays the same recording; the captcha stays valid.
		assertArrayEquals(wav, get(session).body.toByteArray());
		assertTrue(CaptchaChallenge.consume(session, "407193"));
	}

	private Result get(HttpSession session) throws ServletException, IOException {
		HttpServletRequest req = (HttpServletRequest) Proxy.newProxyInstance(getClass().getClassLoader(),
			new Class<?>[] { HttpServletRequest.class }, (proxy, method, args) -> {
				switch (method.getName()) {
					case "getSession": return session;
					case "getLocale": return Locale.GERMAN;
					case "getMethod": return "GET";
					default: return defaultValue(method.getReturnType());
				}
			});

		Result result = new Result();
		PrintWriter writer = new PrintWriter(result.text);
		ServletOutputStream out = new ServletOutputStream() {
			@Override
			public void write(int b) {
				result.body.write(b);
			}

			@Override
			public void write(byte[] b, int off, int len) {
				result.body.write(b, off, len);
			}

			@Override
			public boolean isReady() {
				return true;
			}

			@Override
			public void setWriteListener(WriteListener listener) {
				// Not used.
			}
		};
		HttpServletResponse resp = (HttpServletResponse) Proxy.newProxyInstance(getClass().getClassLoader(),
			new Class<?>[] { HttpServletResponse.class }, (proxy, method, args) -> {
				switch (method.getName()) {
					case "setStatus": result.status = (Integer) args[0]; return null;
					case "setHeader": result.headers.put((String) args[0], (String) args[1]); return null;
					case "setContentType": result.contentType = (String) args[0]; return null;
					case "setContentLength": result.headers.put("Content-Length", args[0].toString()); return null;
					case "getWriter": return writer;
					case "getOutputStream": return out;
					default: return defaultValue(method.getReturnType());
				}
			});

		_servlet.doGet(req, resp);
		writer.flush();
		return result;
	}

	private static Object defaultValue(Class<?> type) {
		if (type == boolean.class) return Boolean.FALSE;
		if (type == int.class) return 0;
		if (type == long.class) return 0L;
		return null;
	}

}
