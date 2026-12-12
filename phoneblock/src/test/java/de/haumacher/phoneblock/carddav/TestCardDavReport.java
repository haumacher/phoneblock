/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.BufferedReader;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.PrintWriter;
import java.io.StringReader;
import java.lang.reflect.Proxy;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.carddav.CardDavRequestParser.MultiGetRequest;
import de.haumacher.phoneblock.carddav.CardDavRequestParser.QueryRequest;
import de.haumacher.phoneblock.carddav.resource.AddressBookResource;
import de.haumacher.phoneblock.carddav.resource.AddressResource;
import de.haumacher.phoneblock.carddav.resource.Resource;
import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.carddav.schema.DavSchema;
import jakarta.servlet.ReadListener;
import jakarta.servlet.ServletInputStream;
import jakarta.servlet.ServletOutputStream;
import jakarta.servlet.WriteListener;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Test case for the {@code REPORT} requests of {@link CardDavServlet}, in particular
 * {@code addressbook-query} (#866).
 */
public class TestCardDavReport {

	private static final String ROOT_URL = "https://phoneblock.net/phoneblock/contacts";
	private static final String SERVER_ROOT = "/phoneblock/contacts";
	private static final String BOOK_PATH = "/addresses/alice/";

	private static final String HEAD = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	private static final String NS = " xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\"";

	/** The request the dongle sends to subscribe to an address book (#765). */
	private static final String DONGLE_QUERY = HEAD
		+ "<C:addressbook-query" + NS + ">"
		+ "<D:prop><D:getetag/><C:address-data><C:prop name=\"TEL\"/></C:address-data></D:prop>"
		+ "</C:addressbook-query>";

	private static final NumberBlock BUCKET =
		new NumberBlock("+49301", Arrays.asList("+493011000", "+493011001"));
	private static final NumberBlock SINGLE =
		new NumberBlock("+493029999", List.of("+493029999"));
	private static final NumberBlock WILDCARD =
		new NumberBlock("+4930888*", List.of("+4930888*"));

	private static AddressBookResource book() {
		return new AddressBookResource(ROOT_URL, SERVER_ROOT, BOOK_PATH, "alice",
			List.of(BUCKET, SINGLE, WILDCARD), "book-etag");
	}

	private static String query(String filter) {
		return HEAD + "<C:addressbook-query" + NS + ">"
			+ "<D:prop><D:getetag/><C:address-data/></D:prop>"
			+ filter
			+ "</C:addressbook-query>";
	}

	private static String multiGet(Resource book) {
		StringBuilder body = new StringBuilder(HEAD + "<C:addressbook-multiget" + NS + ">"
			+ "<D:prop><D:getetag/><C:address-data/></D:prop>");
		for (Resource child : book.list()) {
			body.append("<D:href>").append(child.url(book)).append("</D:href>");
		}
		return body.append("</C:addressbook-multiget>").toString();
	}

	// ===== Parser =====

	@Test
	void parse_dongleQuery() throws Exception {
		QueryRequest query = assertInstanceOf(QueryRequest.class, parse(DONGLE_QUERY));
		assertEquals(List.of(DavSchema.DAV_GETETAG, CardDavSchema.CARDDAV_ADDRESS_DATA), query.properties());
		assertTrue(query.conditions().isEmpty());
		assertFalse(query.limit());
	}

	@Test
	void parse_filterVariants() throws Exception {
		assertTrue(parseQuery(query("")).conditions().isEmpty(), "missing filter");
		assertTrue(parseQuery(query("<C:filter/>")).conditions().isEmpty(), "empty filter");
		assertTrue(parseQuery(query("<C:filter test=\"anyof\"/>")).conditions().isEmpty(), "anyof without children");
		assertTrue(parseQuery(query("<C:filter test=\"allof\"></C:filter>")).conditions().isEmpty(), "allof without children");

		QueryRequest condition = parseQuery(query("<C:filter><C:prop-filter name=\"TEL\">"
			+ "<C:text-match match-type=\"equals\">+493029999</C:text-match></C:prop-filter></C:filter>"));
		assertEquals(1, condition.conditions().size());
		assertEquals("prop-filter", condition.conditions().get(0).getLocalPart());

		assertTrue(parseQuery(query("<C:filter/><C:limit><C:nresults>10</C:nresults></C:limit>")).limit());
	}

	@Test
	void parse_multiGetUnchanged() throws Exception {
		MultiGetRequest multiGet = assertInstanceOf(MultiGetRequest.class, parse(multiGet(book())));
		assertEquals(3, multiGet.hrefs().size());
		assertEquals(List.of(DavSchema.DAV_GETETAG, CardDavSchema.CARDDAV_ADDRESS_DATA), multiGet.properties());
	}

	@Test
	void parse_otherReport() throws Exception {
		assertNull(parse(HEAD + "<D:sync-collection xmlns:D=\"DAV:\"><D:sync-token/></D:sync-collection>"));
	}

	// ===== Servlet =====

	@Test
	void query_returnsAllContacts_likeMultiGet() throws Exception {
		AddressBookResource book = book();
		for (String filter : List.of("", "<C:filter/>", "<C:filter test=\"anyof\"/>")) {
			Result query = report(book, query(filter), null);
			Result multiGet = report(book, multiGet(book), null);

			assertEquals(207, query.status, filter);
			assertEquals("application/xml", query.contentType);
			assertEquals("\"book-etag\"", query.headers.get("ETag"));
			assertEquals(multiGet.body(), query.body(), filter);
			assertEquals(3, query.body().split("<response>", -1).length - 1, query.body());
		}
	}

	@Test
	void query_dongleRequest() throws Exception {
		Result result = report(book(), DONGLE_QUERY, null);
		assertEquals(207, result.status);
		String body = result.body();
		assertTrue(body.contains("<href>" + ROOT_URL + BOOK_PATH + "+49301</href>"), body);
		assertTrue(body.contains("<getetag>\"" + SINGLE.contentHash() + "\"</getetag>"), body);
		// The TEL sub-selection is not evaluated: the full card is returned, as for addressbook-multiget.
		assertTrue(body.contains("<c:address-data>BEGIN:VCARD"), body);
		assertTrue(body.contains("TEL;TYPE=WORK:+493011001"), body);
		assertTrue(body.contains("+4930888*"), body);
	}

	@Test
	void query_withCondition_isRefused() throws Exception {
		Result result = report(book(), query("<C:filter><C:prop-filter name=\"TEL\">"
			+ "<C:text-match>+4930</C:text-match></C:prop-filter></C:filter>"), null);
		assertEquals(403, result.status);
		assertEquals("application/xml", result.contentType);
		String body = result.body();
		assertTrue(body.contains("<D:error xmlns:D=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\">"), body);
		assertTrue(body.contains("<c:supported-filter/></D:error>"), body);
		assertFalse(body.contains("BEGIN:VCARD"), body);
	}

	@Test
	void query_withLimit_isRefused() throws Exception {
		Result result = report(book(), query("<C:filter/><C:limit><C:nresults>2</C:nresults></C:limit>"), null);
		assertEquals(403, result.status);
		String body = result.body();
		assertTrue(body.contains("<D:number-of-matches-within-limits/></D:error>"), body);
		assertFalse(body.contains("BEGIN:VCARD"), body);
	}

	@Test
	void query_matchingIfNoneMatch_isNotModified() throws Exception {
		Result result = report(book(), DONGLE_QUERY, "\"book-etag\"");
		assertEquals(304, result.status);
		assertEquals("\"book-etag\"", result.headers.get("ETag"));
		assertEquals("", result.body());

		assertEquals(207, report(book(), DONGLE_QUERY, "\"other-etag\"").status);
	}

	@Test
	void query_onNonAddressBook_isRefused() throws Exception {
		AddressResource card = new AddressResource(SINGLE, ROOT_URL, BOOK_PATH + SINGLE.getName(), "alice");
		Result result = report(card, DONGLE_QUERY, null);
		assertEquals(501, result.status);
		assertTrue(result.body().contains("address book"), result.body());
	}

	@Test
	void otherReport_isNotImplemented() throws Exception {
		Result result = report(book(),
			HEAD + "<D:sync-collection xmlns:D=\"DAV:\"><D:sync-token/></D:sync-collection>", null);
		assertEquals(501, result.status);
	}

	// ===== Helpers =====

	private static CardDavRequestParser.ReportRequest parse(String body) throws Exception {
		return CardDavRequestParser.parseReportBody(
			new ByteArrayInputStream(body.getBytes(StandardCharsets.UTF_8)));
	}

	private static QueryRequest parseQuery(String body) throws Exception {
		return assertInstanceOf(QueryRequest.class, parse(body));
	}

	private static final class Result {
		Integer status;
		String contentType;
		final Map<String, String> headers = new HashMap<>();
		final ByteArrayOutputStream out = new ByteArrayOutputStream();

		String body() {
			return out.toString(StandardCharsets.UTF_8);
		}
	}

	private static Result report(Resource resource, String body, String ifNoneMatch) throws Exception {
		InputStream in = new ByteArrayInputStream(body.getBytes(StandardCharsets.UTF_8));
		ServletInputStream servletIn = new ServletInputStream() {
			@Override
			public int read() throws IOException {
				return in.read();
			}

			@Override
			public boolean isFinished() {
				return false;
			}

			@Override
			public boolean isReady() {
				return true;
			}

			@Override
			public void setReadListener(ReadListener readListener) {
				throw new UnsupportedOperationException();
			}
		};

		HttpServletRequest req = (HttpServletRequest) Proxy.newProxyInstance(TestCardDavReport.class.getClassLoader(),
			new Class<?>[] { HttpServletRequest.class }, (proxy, m, args) -> {
				switch (m.getName()) {
					case "getMethod": return "REPORT";
					case "getPathInfo": return resource.getResourcePath();
					case "getInputStream": return servletIn;
					case "getHeader": return "If-None-Match".equals(args[0]) ? ifNoneMatch : null;
					case "getAttribute": return null;
					case "getParameterMap": return Map.of();
					case "getHeaderNames": return Collections.emptyEnumeration();
					case "getReader": return new BufferedReader(new StringReader(""));
					default: throw new UnsupportedOperationException("Unexpected request access: " + m.getName());
				}
			});

		Result result = new Result();
		ServletOutputStream servletOut = new ServletOutputStream() {
			@Override
			public void write(int b) throws IOException {
				result.out.write(b);
			}

			@Override
			public void write(byte[] b, int off, int len) throws IOException {
				result.out.write(b, off, len);
			}

			@Override
			public boolean isReady() {
				return true;
			}

			@Override
			public void setWriteListener(WriteListener writeListener) {
				throw new UnsupportedOperationException();
			}
		};
		PrintWriter writer = new PrintWriter(servletOut, true, StandardCharsets.UTF_8);

		HttpServletResponse resp = (HttpServletResponse) Proxy.newProxyInstance(TestCardDavReport.class.getClassLoader(),
			new Class<?>[] { HttpServletResponse.class }, (proxy, m, args) -> {
				switch (m.getName()) {
					case "setStatus": result.status = (Integer) args[0]; return null;
					case "setHeader": result.headers.put((String) args[0], (String) args[1]); return null;
					case "setContentType": result.contentType = (String) args[0]; return null;
					case "setCharacterEncoding": return null;
					case "getOutputStream": return servletOut;
					case "getWriter": return writer;
					case "sendError": throw new AssertionError("sendError() on non-GET request.");
					default: throw new UnsupportedOperationException("Unexpected response access: " + m.getName());
				}
			});

		CardDavServlet.report(resource, req, resp);
		writer.flush();
		return result;
	}
}
