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

	@Test
	void urlPerCaptcha() throws Exception {
		HttpSession session = FakeSession.create();
		CaptchaChallenge first = new CaptchaChallenge("a7k2xm", "407193", "de", 1L);
		CaptchaChallenge second = new CaptchaChallenge("b8m3yn", "518204", "de", 2L);
		assertNotEquals(CaptchaAudioServlet.url(first), CaptchaAudioServlet.url(second));
		assertFalse(CaptchaAudioServlet.url(first).contains("=1"), "the seed is not shown");

		first.store(session);
		assertEquals(HttpServletResponse.SC_OK, get(session, first.audioId(), null).status);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, get(session, null, null).status);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, get(session, "x" + first.audioId(), null).status);

		// A new page starts a new captcha: the old URL no longer plays anything.
		second.store(session);
		Result stale = get(session, first.audioId(), null);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, stale.status);
		assertEquals(I18N.getMessage(Locale.GERMAN, "error.captcha.audio.no-challenge"), stale.text.toString());
	}

	@Test
	void ranges() throws Exception {
		HttpSession session = FakeSession.create();
		CaptchaChallenge challenge = new CaptchaChallenge("a7k2xm", "407193", "en-US", 77L);
		challenge.store(session);
		byte[] wav = get(session).body.toByteArray();
		int n = wav.length;

		Result head = get(session, challenge.audioId(), "bytes=0-99");
		assertEquals(HttpServletResponse.SC_PARTIAL_CONTENT, head.status);
		assertEquals("bytes 0-99/" + n, head.headers.get("Content-Range"));
		assertEquals("100", head.headers.get("Content-Length"));
		assertEquals("bytes", head.headers.get("Accept-Ranges"));
		assertArrayEquals(java.util.Arrays.copyOfRange(wav, 0, 100), head.body.toByteArray());

		Result tail = get(session, challenge.audioId(), "bytes=100-");
		assertEquals(HttpServletResponse.SC_PARTIAL_CONTENT, tail.status);
		assertArrayEquals(java.util.Arrays.copyOfRange(wav, 100, n), tail.body.toByteArray());

		Result suffix = get(session, challenge.audioId(), "bytes=-10");
		assertArrayEquals(java.util.Arrays.copyOfRange(wav, n - 10, n), suffix.body.toByteArray());

		Result open = get(session, challenge.audioId(), "bytes=0-");
		assertEquals(HttpServletResponse.SC_PARTIAL_CONTENT, open.status);
		assertArrayEquals(wav, open.body.toByteArray());

		assertEquals(HttpServletResponse.SC_REQUESTED_RANGE_NOT_SATISFIABLE,
			get(session, challenge.audioId(), "bytes=" + n + "-").status);
		assertEquals(HttpServletResponse.SC_OK, get(session, challenge.audioId(), "bytes=0-1,5-9").status,
			"several ranges: whole recording");
	}

	/**
	 * Probe: the Firefox sequence that showed the old digits and then failed. Page 1 loads the
	 * start of its recording, the user returns to the page (new captcha), the browser asks for
	 * the rest of the old resource by range: refused instead of mixing two recordings; the new
	 * page's URL serves its own recording, consistent across ranges.
	 */
	@Test
	void firefoxReturnToPage() throws Exception {
		HttpSession session = FakeSession.create();
		CaptchaChallenge page1 = new CaptchaChallenge("a7k2xm", "407193", "de", 11L);
		page1.store(session);
		Result start = get(session, page1.audioId(), "bytes=0-");
		assertEquals(HttpServletResponse.SC_PARTIAL_CONTENT, start.status);

		CaptchaChallenge page2 = new CaptchaChallenge("b8m3yn", "518204", "de", 12L);
		page2.store(session);
		assertEquals(HttpServletResponse.SC_NOT_FOUND, get(session, page1.audioId(), "bytes=4096-").status);

		byte[] whole = get(session, page2.audioId(), null).body.toByteArray();
		byte[] a = get(session, page2.audioId(), "bytes=0-4095").body.toByteArray();
		byte[] b = get(session, page2.audioId(), "bytes=4096-").body.toByteArray();
		byte[] joined = new byte[a.length + b.length];
		System.arraycopy(a, 0, joined, 0, a.length);
		System.arraycopy(b, 0, joined, a.length, b.length);
		assertArrayEquals(whole, joined);
		assertFalse(java.util.Arrays.equals(whole, start.body.toByteArray()), "another captcha, another recording");
		assertTrue(CaptchaChallenge.consume(session, "518204"));
	}

	private Result get(HttpSession session) throws ServletException, IOException {
		CaptchaChallenge challenge = CaptchaChallenge.get(session);
		return get(session, challenge == null ? null : challenge.audioId(), null);
	}

	private Result get(HttpSession session, String id, String range) throws ServletException, IOException {
		HttpServletRequest req = (HttpServletRequest) Proxy.newProxyInstance(getClass().getClassLoader(),
			new Class<?>[] { HttpServletRequest.class }, (proxy, method, args) -> {
				switch (method.getName()) {
					case "getSession": return session;
					case "getLocale": return Locale.GERMAN;
					case "getMethod": return "GET";
					case "getParameter": return CaptchaAudioServlet.ID_PARAM.equals(args[0]) ? id : null;
					case "getHeader": return "Range".equalsIgnoreCase((String) args[0]) ? range : null;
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
