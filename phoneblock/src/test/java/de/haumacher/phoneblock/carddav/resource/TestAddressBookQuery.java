/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.time.ZonedDateTime;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import javax.xml.namespace.QName;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.carddav.resource.AddressBookCache.CommonList;
import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.carddav.schema.DavSchema;
import de.haumacher.phoneblock.shared.Language;

/**
 * The {@code addressbook-query} REPORT (#866) must answer with exactly the
 * content an {@code addressbook-multiget} with the URLs of all cards produces.
 */
class TestAddressBookQuery {

	private static final String ROOT_URL = "https://phoneblock.net/phoneblock/contacts";
	private static final String SERVER_ROOT = "/phoneblock/contacts";

	/** Property list of the Fritz!Box multiget and of the dongle query. */
	private static final List<QName> CARD_PROPS = List.of(
		DavSchema.DAV_GETETAG,
		CardDavSchema.CARDDAV_ADDRESS_DATA);

	private static final NumberBlock BUCKET =
		new NumberBlock("+49301", Arrays.asList("+493011000", "+493011001", "+493011002"));
	private static final NumberBlock SINGLE =
		new NumberBlock("+493029999", List.of("+493029999"));
	private static final NumberBlock WILDCARD =
		new NumberBlock("+4930888*", List.of("+4930888*"));

	private static final long PUBLISHED = ZonedDateTime.parse("2026-12-11T22:00:00+01:00[Europe/Berlin]")
		.toInstant().toEpochMilli();

	private static String query(AddressBookResource book, String user, List<QName> props) throws Exception {
		ByteArrayOutputStream buffer = new ByteArrayOutputStream();
		MultiStatusWriter out = MultiStatusWriter.open(buffer);
		book.renderQuery(new RenderContext(user), out, props);
		out.close();
		return buffer.toString(StandardCharsets.UTF_8);
	}

	private static String multiGetAll(AddressBookResource book, String user, List<QName> props) throws Exception {
		List<String> hrefs = new ArrayList<>();
		for (Resource child : book.list()) {
			hrefs.add(child.url(book));
		}

		ByteArrayOutputStream buffer = new ByteArrayOutputStream();
		MultiStatusWriter out = MultiStatusWriter.open(buffer);
		book.renderMultiGet(new RenderContext(user), out, hrefs, props);
		out.close();
		return buffer.toString(StandardCharsets.UTF_8);
	}

	private static AddressBookResource book(String user, List<NumberBlock> blocks, CommonList common,
			PublicationContact contact) {
		return new AddressBookResource(ROOT_URL, SERVER_ROOT, "/addresses/" + user + "/", user,
			blocks, "etag-" + user, common == null ? block -> null : common::fragments, contact);
	}

	private static void assertQueryMatchesMultiGet(AddressBookResource book, String user) throws Exception {
		String query = query(book, user, CARD_PROPS);
		assertEquals(multiGetAll(book, user, CARD_PROPS), query);

		int responses = query.split("<response>", -1).length - 1;
		assertEquals(book.list().size(), responses, query);
	}

	@Test
	void commonList_matchesMultiGet() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, SINGLE));
		AddressBookResource book = book("alice", common.blocks(), common, null);

		String query = query(book, "alice", CARD_PROPS);
		assertEquals(multiGetAll(book, "alice", CARD_PROPS), query);
		assertTrue(query.contains("TEL;TYPE=WORK:+493011002"), query);
		assertTrue(query.contains("<href>" + ROOT_URL + "/addresses/alice/+493029999</href>"), query);

		// Served from the shared fragments filled by the first rendering.
		assertNotNull(common.fragments(BUCKET).getMultiGet(CARD_PROPS));
		assertEquals(query, query(book, "alice", CARD_PROPS));

		// The same shared fragments for another user, with this user's hrefs.
		String bob = query(book("bob", common.blocks(), common, null), "bob", CARD_PROPS);
		assertEquals(query.replace("/addresses/alice/", "/addresses/bob/"), bob);
	}

	@Test
	void personalEntries_matchMultiGet() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, SINGLE));
		NumberBlock personal = new NumberBlock("+493055555", List.of("+493055555"));
		List<NumberBlock> blocks = new ArrayList<>(common.blocks());
		blocks.add(personal);

		AddressBookResource book = book("carol", blocks, common, null);
		assertQueryMatchesMultiGet(book, "carol");
		assertTrue(query(book, "carol", CARD_PROPS).contains("TEL;TYPE=WORK:+493055555"));

		// Same output as a per-request rendering without shared fragments.
		assertEquals(query(book("carol", blocks, null, null), "carol", CARD_PROPS),
			query(book, "carol", CARD_PROPS));
	}

	@Test
	void ranges_matchMultiGet() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, WILDCARD));
		AddressBookResource book = book("dave", common.blocks(), common, null);
		assertQueryMatchesMultiGet(book, "dave");
		assertTrue(query(book, "dave", CARD_PROPS).contains("+4930888*"));
	}

	@Test
	void publicationContact_isIncluded() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET));
		PublicationContact contact = PublicationContact.create(PUBLISHED, Language.fromTag("de"));
		AddressBookResource book = book("erin", common.blocks(), common, contact);
		assertQueryMatchesMultiGet(book, "erin");
		assertTrue(query(book, "erin", CARD_PROPS).contains("UID:" + PublicationContact.ID), contact.getName());
	}

	@Test
	void emptyAddressBook_hasNoResponses() throws Exception {
		AddressBookResource book = book("frank", List.of(), null, null);
		String query = query(book, "frank", CARD_PROPS);
		assertTrue(query.endsWith("<multistatus xmlns=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\""
			+ " xmlns:s=\"http://calendarserver.org/ns/\"></multistatus>"), query);
	}

	@Test
	void noProperties_listsEtagsOnly() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, SINGLE));
		AddressBookResource book = book("gina", common.blocks(), common, null);
		String query = query(book, "gina", List.of());
		assertEquals(multiGetAll(book, "gina", List.of()), query);
		assertTrue(query.contains("<getetag>\"" + BUCKET.contentHash() + "\"</getetag>"), query);
		assertFalse(query.contains("address-data"), query);
	}
}
