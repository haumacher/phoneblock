/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import javax.xml.namespace.QName;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.carddav.resource.AddressBookCache.CommonList;
import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.carddav.schema.DavSchema;

/**
 * Probe for #866: the shared pre-rendered fragments ({@code BlockFragments}) are
 * filled by one client's property list and read by another's. A Fritz!Box
 * multiget and a dongle query asking for other properties must each get what
 * an uncached rendering produces, in either order.
 */
class TestAddressBookQueryProbe {

	private static final String ROOT_URL = "https://phoneblock.net/phoneblock/contacts";
	private static final String SERVER_ROOT = "/phoneblock/contacts";

	private static final List<QName> FRITZBOX = List.of(DavSchema.DAV_GETETAG, CardDavSchema.CARDDAV_ADDRESS_DATA);
	private static final List<QName> DATA_ONLY = List.of(CardDavSchema.CARDDAV_ADDRESS_DATA);
	private static final List<QName> ETAG_ONLY = List.of(DavSchema.DAV_GETETAG);

	private static final NumberBlock BUCKET =
		new NumberBlock("+49301", Arrays.asList("+493011000", "+493011001", "+493011002"));
	private static final NumberBlock WILDCARD =
		new NumberBlock("+4930888*", List.of("+4930888*"));

	private static AddressBookResource book(String user, CommonList common) {
		List<NumberBlock> blocks = List.of(BUCKET, WILDCARD);
		return new AddressBookResource(ROOT_URL, SERVER_ROOT, "/addresses/" + user + "/", user,
			blocks, "etag-" + user, common == null ? block -> null : common::fragments, null);
	}

	private static String query(AddressBookResource book, String user, List<QName> props) throws Exception {
		ByteArrayOutputStream buffer = new ByteArrayOutputStream();
		MultiStatusWriter out = MultiStatusWriter.open(buffer);
		book.renderQuery(new RenderContext(user), out, props);
		out.close();
		return buffer.toString(StandardCharsets.UTF_8);
	}

	private static String multiGet(AddressBookResource book, String user, List<QName> props) throws Exception {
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

	@Test
	void fritzBoxFirstThenDongle() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, WILDCARD));
		AddressBookResource uncached = book("alice", null);

		String fritz = multiGet(book("alice", common), "alice", FRITZBOX);
		assertEquals(multiGet(uncached, "alice", FRITZBOX), fritz);

		String data = query(book("bob", common), "bob", DATA_ONLY);
		assertEquals(query(book("bob", null), "bob", DATA_ONLY), data);
		// getetag is always sent (as for multiget), address-data only on request.
		assertTrue(data.contains("BEGIN:VCARD"), data);

		String etags = query(book("bob", common), "bob", ETAG_ONLY);
		assertEquals(query(book("bob", null), "bob", ETAG_ONLY), etags);
		assertFalse(etags.contains("address-data"), etags);
	}

	@Test
	void dongleFirstThenFritzBox() throws Exception {
		CommonList common = new CommonList(List.of(BUCKET, WILDCARD));

		String data = query(book("bob", common), "bob", DATA_ONLY);
		assertEquals(query(book("bob", null), "bob", DATA_ONLY), data);

		String fritz = multiGet(book("alice", common), "alice", FRITZBOX);
		assertEquals(multiGet(book("alice", null), "alice", FRITZBOX), fritz);
		assertTrue(fritz.contains("getetag"), fritz);
		assertTrue(fritz.contains("+4930888*"), fritz);
	}
}
