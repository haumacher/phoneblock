/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav;

import static de.haumacher.phoneblock.util.DomUtil.createDocumentBuilder;
import static de.haumacher.phoneblock.util.DomUtil.elements;
import static de.haumacher.phoneblock.util.DomUtil.filter;
import static de.haumacher.phoneblock.util.DomUtil.qname;
import static de.haumacher.phoneblock.util.DomUtil.qnames;
import static de.haumacher.phoneblock.util.DomUtil.toList;

import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

import javax.xml.namespace.QName;
import javax.xml.parsers.DocumentBuilder;

import org.w3c.dom.Document;
import org.w3c.dom.Element;
import org.xml.sax.SAXException;

import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.carddav.schema.DavSchema;

/**
 * Parses CardDAV request bodies (PROPFIND, REPORT addressbook-multiget and
 * addressbook-query) into plain Java values. Pure functions over an {@link InputStream}, no servlet
 * dependency.
 */
public final class CardDavRequestParser {

	private CardDavRequestParser() {
		// no instances
	}

	/**
	 * Parses a {@code <d:propfind>} body into the list of requested property
	 * names.
	 */
	public static List<QName> parsePropfindBody(InputStream body) throws IOException, SAXException {
		DocumentBuilder builder = createDocumentBuilder();
		Document doc = builder.parse(body);
		return qnames(toList(elements(doc, DavSchema.DAV_PROPFIND, DavSchema.DAV_PROP)));
	}

	/**
	 * Parses the body of a {@code REPORT} request and dispatches by its root
	 * element.
	 *
	 * @return A {@link MultiGetRequest} for {@code <c:addressbook-multiget>}, a
	 *         {@link QueryRequest} for {@code <c:addressbook-query>}, or
	 *         {@code null} for any other report.
	 */
	public static ReportRequest parseReportBody(InputStream body) throws IOException, SAXException {
		DocumentBuilder builder = createDocumentBuilder();
		Document doc = builder.parse(body);
		QName report = qname(doc.getDocumentElement());
		if (CardDavSchema.CARDDAV_ADDRESSBOOK_MULTIGET.equals(report)) {
			return parseMultiGet(doc);
		}
		if (CardDavSchema.CARDDAV_ADDRESSBOOK_QUERY.equals(report)) {
			return parseQuery(doc);
		}
		return null;
	}

	private static MultiGetRequest parseMultiGet(Document doc) {
		List<QName> properties = qnames(toList(
			elements(doc, CardDavSchema.CARDDAV_ADDRESSBOOK_MULTIGET, DavSchema.DAV_PROP)));

		List<String> hrefs = new ArrayList<>();
		for (Element href : filter(
				elements(filter(elements(doc), CardDavSchema.CARDDAV_ADDRESSBOOK_MULTIGET)),
				DavSchema.DAV_HREF)) {
			hrefs.add(href.getTextContent());
		}

		return new MultiGetRequest(Collections.unmodifiableList(hrefs),
			Collections.unmodifiableList(properties));
	}

	/**
	 * Parses a {@code <c:addressbook-query>} body (RFC 6352, section 8.6).
	 *
	 * <p>
	 * The requested properties are read exactly as for
	 * {@code addressbook-multiget}: the children of {@code <d:prop>}. A
	 * {@code <d:allprop/>} or {@code <d:propname/>} instead of {@code <d:prop>}
	 * requests no property, so the response lists the cards with their ETags only.
	 * </p>
	 *
	 * <p>
	 * Every child element of {@code <c:filter>} (a {@code prop-filter}) counts as
	 * a filter condition. A missing filter and a filter without children (with
	 * or without {@code test} attribute) match all cards.
	 * </p>
	 */
	private static QueryRequest parseQuery(Document doc) {
		List<QName> properties = qnames(toList(
			elements(doc, CardDavSchema.CARDDAV_ADDRESSBOOK_QUERY, DavSchema.DAV_PROP)));

		List<QName> conditions = qnames(toList(
			elements(doc, CardDavSchema.CARDDAV_ADDRESSBOOK_QUERY, CardDavSchema.CARDDAV_FILTER)));

		boolean limit = filter(elements(filter(elements(doc), CardDavSchema.CARDDAV_ADDRESSBOOK_QUERY)),
			CardDavSchema.CARDDAV_LIMIT).iterator().hasNext();

		return new QueryRequest(Collections.unmodifiableList(properties),
			Collections.unmodifiableList(conditions), limit);
	}

	/**
	 * Parsed body of a {@code REPORT} request.
	 */
	public sealed interface ReportRequest permits MultiGetRequest, QueryRequest {
		/**
		 * The requested property names.
		 */
		List<QName> properties();
	}

	/**
	 * Parsed result of a {@code <c:addressbook-multiget>} body.
	 */
	public record MultiGetRequest(List<String> hrefs, List<QName> properties) implements ReportRequest {
	}

	/**
	 * Parsed result of a {@code <c:addressbook-query>} body.
	 *
	 * @param properties
	 *        The requested property names.
	 * @param conditions
	 *        The names of the filter conditions (children of {@code <c:filter>}),
	 *        empty if the query matches all cards.
	 * @param limit
	 *        Whether the query restricts the number of results ({@code <c:limit>}).
	 */
	public record QueryRequest(List<QName> properties, List<QName> conditions, boolean limit)
			implements ReportRequest {
	}
}
