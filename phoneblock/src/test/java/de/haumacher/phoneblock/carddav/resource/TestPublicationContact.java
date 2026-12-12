/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertNotEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNotSame;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.BufferedReader;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.StringReader;
import java.lang.reflect.Proxy;
import java.sql.Statement;
import java.time.ZonedDateTime;
import java.util.ArrayList;
import java.util.List;

import javax.xml.namespace.QName;
import javax.xml.parsers.DocumentBuilderFactory;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.w3c.dom.Document;
import org.w3c.dom.Element;
import org.w3c.dom.NodeList;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.carddav.schema.DavSchema;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.scheduler.BlocklistVersionService;
import de.haumacher.phoneblock.scheduler.SchedulerService;
import de.haumacher.phoneblock.shared.Language;
import ezvcard.VCard;
import ezvcard.VCardVersion;
import ezvcard.io.text.VCardReader;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Test case for the {@link PublicationContact} in the CardDAV address book (#839).
 */
public class TestPublicationContact {

	private static final String ROOT_URL = "https://x";

	private static final String SERVER_ROOT = "/x";

	/** 2026-12-11 22:00 in Berlin (CET, UTC+1). */
	private static final long WINTER_22H = ZonedDateTime.parse("2026-12-11T22:00:00+01:00[Europe/Berlin]")
		.toInstant().toEpochMilli();

	/** 2026-07-01 22:00 in Berlin (CEST, UTC+2). */
	private static final long SUMMER_22H = ZonedDateTime.parse("2026-07-01T22:00:00+02:00[Europe/Berlin]")
		.toInstant().toEpochMilli();

	private static final List<QName> MULTIGET_PROPS = List.of(
		DavSchema.DAV_GETETAG,
		CardDavSchema.CARDDAV_ADDRESS_DATA);

	private SchedulerService _scheduler;
	private DB _db;
	private AddressBookCache _cache;

	private long _now = 0;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);

		_db = new DB(TestDB.createTestDataSource(), _scheduler);

		_db.processVotes(NumberAnalyzer.analyze("+39011111111", "+49"), "+39", 20, _now);
		_db.processVotes(NumberAnalyzer.analyze("+39022222222", "+49"), "+39", 2, _now);
		_db.processVotes(NumberAnalyzer.analyze("+49333333333", "+49"), "+39", 20, _now);
		_db.processVotes(NumberAnalyzer.analyze("+49444444444", "+49"), "+39", 2, _now);

		_cache = new AddressBookCache(() -> _db);
	}

	@AfterEach
	public void tearDown() throws Exception {
		_cache = null;

		_db.shutdown();
		_db = null;

		_scheduler.contextDestroyed(null);
		_scheduler = null;
	}

	// ===== Rendering =====

	@Test
	public void testGermanName() {
		Language de = Language.fromTag("de");
		assertEquals("PhoneBlock: Stand 11.12.2026 22:00", PublicationContact.create(WINTER_22H, de).getName());
		assertEquals("PhoneBlock: Stand 01.07.2026 22:00", PublicationContact.create(SUMMER_22H, de).getName());
	}

	@Test
	public void testEnglishName() {
		assertEquals("PhoneBlock: As of 2026-12-11 22:00",
			PublicationContact.create(WINTER_22H, Language.fromTag("en-US")).getName());
	}

	/**
	 * In every language, the name starts with the fixed prefix (and so sorts before the
	 * "SPAM: ..." entries), shows the time and renders a valid vCard.
	 */
	@Test
	public void testAllLanguages() throws Exception {
		for (Language language : Language.all()) {
			PublicationContact contact = PublicationContact.create(WINTER_22H, language);
			String name = contact.getName();
			assertTrue(name.startsWith(PublicationContact.NAME_PREFIX), name);
			assertTrue(name.compareTo("SPAM: ") < 0, name);
			assertTrue(name.contains("22:00"), name);
			assertFalse(name.contains("{0}"), name);

			VCard card = parseSingle(contact.vCardContent());
			assertEquals(name, card.getFormattedName().getValue());
		}
	}

	/**
	 * The vCard has the same framing as the vCard of a number block, a UID, a name and only the
	 * dummy number 000.
	 */
	@Test
	public void testVCard() throws Exception {
		PublicationContact contact = PublicationContact.create(WINTER_22H, Language.fromTag("de"));
		String vCard = contact.vCardContent();

		String[] lines = vCard.split("\n");
		String[] blockLines = new NumberBlock("+491521", List.of("+491521010")).vCardContent().split("\n");
		assertEquals(blockLines[0], lines[0]);
		assertEquals(blockLines[1], lines[1]);
		assertEquals(blockLines[blockLines.length - 1], lines[lines.length - 1]);
		// The Fritz!Box drops a contact without a number: exactly the dummy number 000.
		assertEquals(1, java.util.Arrays.stream(lines).filter(line -> line.startsWith("TEL")).count(), vCard);
		assertTrue(java.util.Arrays.asList(lines).contains("TEL;TYPE=WORK:000"), vCard);

		VCard card = parseSingle(vCard);
		assertEquals(VCardVersion.V3_0, card.getVersion());
		assertEquals(PublicationContact.ID, card.getUid().getValue());
		assertEquals("PhoneBlock: Stand 11.12.2026 22:00", card.getFormattedName().getValue());
		assertEquals("PhoneBlock: Stand 11.12.2026 22:00", card.getStructuredName().getFamily());
		assertEquals(1, card.getTelephoneNumbers().size());
		assertEquals(PublicationContact.DUMMY_NUMBER, card.getTelephoneNumbers().get(0).getText());
	}

	@Test
	public void testEscape() {
		assertEquals("a\\, b\\; c\\\\d\\ne", PublicationContact.escape("a, b; c\\d\r\ne"));
	}

	// ===== Address book =====

	/**
	 * Before the first publication sweep after the update, the property is missing: there is
	 * no contact, and the ETag is the one of the blocks alone.
	 */
	@Test
	public void testNoContactBeforeFirstPublication() throws Exception {
		_db.publishBlocklist(_now);
		try (SqlSession session = _db.openSession();
				Statement statement = session.getConnection().createStatement()) {
			statement.executeUpdate("delete from PROPERTIES where NAME='" + DB.BLOCKLIST_PUBLISHED + "'");
			session.commit(true);
		}
		assertNull(_db.getBlocklistPublished());

		UserSettings settings = createUser("u1");
		assertNull(_cache.loadContact("u1", _now, settings));

		AddressBookResource book = lookup("u1", settings);
		assertEquals(0, contacts(book).size());
		assertNull(book.lookupAddress(PublicationContact.ID));
		assertNull(book.get(href("u1")));

		List<NumberBlock> blocks = _cache.loadNumbers("u1", _now, settings);
		assertEquals(blocks.size(), book.list().size());
		ListType listType = ListType.valueOf(settings.getDialPrefix(), settings.getMinVotes(),
			settings.getMaxLength(), settings.isWildcards(), settings.isNationalOnly());
		assertEquals(CollectionEtag.compose(CollectionEtag.hashBlocks(blocks),
			CollectionEtag.hashPersonalSingletons(List.of()), listType.hashCode()), book.getEtag());
	}

	@Test
	public void testPublicationStoresTime() {
		assertNull(_db.getBlocklistPublished());
		_db.publishBlocklist(WINTER_22H);
		assertEquals(WINTER_22H, _db.getBlocklistPublished());

		// Also stored when the sweep publishes nothing new.
		long version = _db.getBlocklistVersion();
		assertEquals(version, _db.publishBlocklist(WINTER_22H + 60_000));
		assertEquals(WINTER_22H + 60_000, _db.getBlocklistPublished());
	}

	/** Common list only. */
	@Test
	public void testContactCommonOnly() throws Exception {
		_db.publishBlocklist(_now);
		UserSettings settings = createUser("u1");

		checkContactOnce("u1", settings, List.of("+39011111111", "+39022222222", "+49333333333", "+49444444444"));
	}

	/** Common list with personal entries: a personal number and a personal wildcard. */
	@Test
	public void testContactCommonPlusPersonal() throws Exception {
		_db.publishBlocklist(_now);
		UserSettings settings = createUser("u1");
		_db.addRating("u1", NumberAnalyzer.analyze("+39055555555", "+49"), "+39",
			Rating.E_ADVERTISING, null, "fr", _now);
		assertNotNull(_db.addWildcard("u1", "+39077", true, _now));

		checkContactOnce("u1", settings,
			List.of("+39011111111", "+39022222222", "+39055555555", "+39077*", "+49333333333", "+49444444444"));
	}

	/** Full per-user computation: a personal exclusion hits the common list. */
	@Test
	public void testContactFullPipeline() throws Exception {
		_db.publishBlocklist(_now);
		UserSettings settings = createUser("u1");
		_db.addRating("u1", NumberAnalyzer.analyze("+39011111111", "+49"), "+39", Rating.A_LEGITIMATE, null, "fr", _now);
		_db.addRating("u1", NumberAnalyzer.analyze("+39055555555", "+49"), "+39", Rating.E_ADVERTISING, null, "fr", _now);

		checkContactOnce("u1", settings, List.of("+39022222222", "+39055555555", "+49333333333", "+49444444444"));
	}

	/**
	 * The contact does not take a slot of the configured list size.
	 */
	@Test
	public void testListSizeUnchanged() throws Exception {
		_db.publishBlocklist(_now);
		UserSettings settings = createUser("u1");
		settings.setMaxLength(2);
		_db.updateSettings(settings);

		List<NumberBlock> blocks = _cache.loadNumbers("u1", _now, settings);
		List<String> numbers = phoneNumbers(blocks);
		assertEquals(2, numbers.size(), numbers.toString());

		checkContactOnce("u1", settings, numbers);
	}

	/**
	 * The contact and the collection ETag stay the same between two publications and change
	 * with the next publication, also when it publishes no new version.
	 */
	@Test
	public void testEtagChangesWithPublication() {
		_db.publishBlocklist(WINTER_22H);
		UserSettings settings = createUser("u1");

		AddressBookResource first = lookup("u1", settings);
		PublicationContactResource firstContact = contact(first);
		String firstEtag = first.getEtag();
		assertEquals(firstEtag, _cache.lookupCollectionEtag("u1", settings));

		// Recomputed from scratch, no publication in between.
		_cache.flushAllCaches();
		AddressBookResource again = lookup("u1", settings);
		assertNotSame(first, again);
		assertEquals(firstEtag, again.getEtag());
		assertEquals(firstContact.getEtag(), contact(again).getEtag());
		assertEquals(firstContact.getContact().vCardContent(), contact(again).getContact().vCardContent());

		// Next publication without any change in the published numbers.
		long version = _db.getBlocklistVersion();
		assertEquals(version, _db.publishBlocklist(WINTER_22H + 24L * 60 * 60 * 1000));
		_cache.flushAllCaches();

		AddressBookResource next = lookup("u1", settings);
		assertEquals(phoneNumbers(blocks(first)), phoneNumbers(blocks(next)));
		assertEquals("PhoneBlock: Stand 12.12.2026 22:00", contact(next).getContact().getName());
		assertNotEquals(firstContact.getEtag(), contact(next).getEtag());
		assertNotEquals(firstEtag, next.getEtag());
		assertEquals(next.getEtag(), _cache.lookupCollectionEtag("u1", settings));
	}

	/**
	 * Every run of the publication service flushes the address-book caches, also when it
	 * publishes no new version.
	 */
	@Test
	public void testServiceFlushesCachesWithoutNewVersion() {
		long now = System.currentTimeMillis();
		_db.processVotes(NumberAnalyzer.analyze("+39088888888", "+49"), "+39", 20, now);
		_db.publishBlocklist(now);
		UserSettings settings = createUser("u1");

		_cache.contextInitialized(null);
		BlocklistVersionService service = new BlocklistVersionService(_scheduler, new DBService(_scheduler) {
			@Override
			public DB db() {
				return _db;
			}
		});
		try {
			AddressBookResource before = lookup("u1", settings);
			assertTrue(before == lookup("u1", settings), "Served from cache.");

			long version = _db.getBlocklistVersion();
			service.assignVersions();
			assertEquals(version, _db.getBlocklistVersion(), "No new version.");

			AddressBookResource after = lookup("u1", settings);
			assertNotSame(before, after, "Cache was flushed.");
			assertTrue(_db.getBlocklistPublished() >= now);
		} finally {
			_cache.contextDestroyed(null);
		}
	}

	/**
	 * A PUT of the contact adds nothing to the blocklist, a DELETE removes nothing.
	 */
	@Test
	public void testPutAndDeleteIgnored() throws Exception {
		_db.publishBlocklist(_now);
		UserSettings settings = createUser("u1");
		List<String> numbersBefore = phoneNumbers(_cache.loadNumbers("u1", _now, settings));

		AddressBookResource book = lookup("u1", settings);
		Resource resource = book.lookupAddress(PublicationContact.ID);
		assertInstanceOf(PublicationContactResource.class, resource);

		// An edited copy of the contact that carries a number.
		String vCard = "BEGIN:VCARD\nVERSION:3.0\nUID:" + PublicationContact.ID + "\n"
			+ "FN:PhoneBlock: Stand 11.12.2026 22:00\nTEL;TYPE=WORK:+39066666666\nEND:VCARD";
		int[] status = new int[1];
		resource.put(request(vCard), response(status));
		assertEquals(HttpServletResponse.SC_NO_CONTENT, status[0]);

		status[0] = 0;
		resource.delete(response(status));
		assertEquals(HttpServletResponse.SC_OK, status[0]);

		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("u1");
			assertTrue(session.getMapper(BlockList.class).getPersonalizations(userId).isEmpty());
		}
		_cache.flushAllCaches();
		assertEquals(numbersBefore, phoneNumbers(_cache.loadNumbers("u1", _now, settings)));
		assertNotNull(lookup("u1", settings).lookupAddress(PublicationContact.ID));
	}

	// ===== Helpers =====

	private void checkContactOnce(String user, UserSettings settings, List<String> expectedNumbers) throws Exception {
		List<NumberBlock> blocks = _cache.loadNumbers(user, _now, settings);
		assertEquals(expectedNumbers, phoneNumbers(blocks));

		PublicationContact expected = _cache.loadContact(user, _now, settings);
		assertNotNull(expected);
		assertEquals("PhoneBlock: Stand 01.01.1970 01:00", expected.getName());

		AddressBookResource book = lookup(user, settings);

		// PROPFIND Depth: 1 lists the contact exactly once, in addition to all blocks.
		List<PublicationContactResource> contacts = contacts(book);
		assertEquals(1, contacts.size());
		assertEquals(blocks.size() + 1, book.list().size());
		assertEquals(expectedNumbers, phoneNumbers(blocks(book)));
		PublicationContactResource contact = contacts.get(0);
		assertEquals(expected.vCardContent(), contact.getContact().vCardContent());
		assertEquals(ROOT_URL + "/addresses/" + user + "/" + PublicationContact.ID, contact.url(book));

		// Lookup by ID and URL.
		assertTrue(contact == book.lookupAddress(PublicationContact.ID));
		assertTrue(contact == book.get(href(user)));

		// The collection ETag includes the contact, and is the same on the lightweight path.
		assertNotEquals(blocksOnlyEtag(blocks, settings, book), book.getEtag());
		assertEquals(book.getEtag(), _cache.lookupCollectionEtag(user, settings));

		// Multiget of all cards returns the contact exactly once.
		List<String> hrefs = new ArrayList<>();
		for (Resource child : book.list()) {
			hrefs.add(child.url(book));
		}
		Document doc = multiGet(book, user, hrefs);
		NodeList data = doc.getElementsByTagNameNS(CardDavSchema.CARDDAV_NS, "address-data");
		assertEquals(hrefs.size(), data.getLength());
		int found = 0;
		for (int i = 0; i < data.getLength(); i++) {
			String card = data.item(i).getTextContent();
			if (card.contains("UID:" + PublicationContact.ID + "\n")) {
				found++;
				assertEquals(expected.vCardContent(), card);
				Element prop = (Element) data.item(i).getParentNode();
				String etag = prop.getElementsByTagNameNS(DavSchema.DAV_NS, "getetag").item(0).getTextContent();
				assertEquals("\"" + expected.contentHash() + "\"", etag);
			} else {
				assertTrue(card.contains("TEL;"), card);
			}
		}
		assertEquals(1, found);
	}

	/**
	 * The ETag the address book would have without the contact — only used to show that the
	 * contact is part of the ETag.
	 */
	private static String blocksOnlyEtag(List<NumberBlock> blocks, UserSettings settings, AddressBookResource book) {
		ListType listType = ListType.valueOf(settings.getDialPrefix(), settings.getMinVotes(),
			settings.getMaxLength(), settings.isWildcards(), settings.isNationalOnly());
		return CollectionEtag.compose(CollectionEtag.hashBlocks(blocks),
			CollectionEtag.hashPersonalSingletons(List.of()), listType.hashCode());
	}

	private Document multiGet(AddressBookResource book, String user, List<String> hrefs) throws Exception {
		ByteArrayOutputStream out = new ByteArrayOutputStream();
		MultiStatusWriter writer = MultiStatusWriter.open(out);
		try {
			book.renderMultiGet(new RenderContext(user), writer, hrefs, MULTIGET_PROPS);
		} finally {
			writer.close();
		}
		DocumentBuilderFactory factory = DocumentBuilderFactory.newInstance();
		factory.setNamespaceAware(true);
		return factory.newDocumentBuilder().parse(new ByteArrayInputStream(out.toByteArray()));
	}

	private UserSettings createUser(String user) {
		_db.createUser(user, user, "de", "+39");
		UserSettings settings = _db.getSettings(user);
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		settings.setLang("de");
		_db.updateSettings(settings);
		return _db.getSettings(user);
	}

	private AddressBookResource lookup(String user, UserSettings settings) {
		return _cache.lookupAddressBook(ROOT_URL, SERVER_ROOT, "/addresses/" + user + "/", user, settings);
	}

	private static String href(String user) {
		return ROOT_URL + "/addresses/" + user + "/" + PublicationContact.ID;
	}

	private static List<PublicationContactResource> contacts(AddressBookResource book) {
		List<PublicationContactResource> result = new ArrayList<>();
		for (Resource child : book.list()) {
			if (child instanceof PublicationContactResource contact) {
				result.add(contact);
			}
		}
		return result;
	}

	private static PublicationContactResource contact(AddressBookResource book) {
		List<PublicationContactResource> contacts = contacts(book);
		assertEquals(1, contacts.size());
		return contacts.get(0);
	}

	private static List<NumberBlock> blocks(AddressBookResource book) {
		List<NumberBlock> result = new ArrayList<>();
		for (Resource child : book.list()) {
			if (child instanceof AddressResource address) {
				result.add(new NumberBlock(address.getId(), parseNumbers(address)));
			}
		}
		return result;
	}

	private static List<String> parseNumbers(AddressResource address) {
		try {
			List<String> numbers = new ArrayList<>();
			VCard card = parseSingle(vCardOf(address));
			card.getTelephoneNumbers().forEach(t -> numbers.add(t.getText()));
			return numbers;
		} catch (Exception ex) {
			throw new AssertionError(ex);
		}
	}

	private static String vCardOf(AddressResource address) throws Exception {
		StringBuilder buf = new StringBuilder();
		address.get(null, (HttpServletResponse) Proxy.newProxyInstance(TestPublicationContact.class.getClassLoader(),
			new Class<?>[] { HttpServletResponse.class }, (proxy, m, args) -> {
				if ("getWriter".equals(m.getName())) {
					return new java.io.PrintWriter(new java.io.Writer() {
						@Override
						public void write(char[] cbuf, int off, int len) {
							buf.append(cbuf, off, len);
						}

						@Override
						public void flush() {
							// Nothing to flush.
						}

						@Override
						public void close() {
							// Nothing to close.
						}
					}, true);
				}
				return null;
			}));
		return buf.toString();
	}

	private static List<String> phoneNumbers(List<NumberBlock> blocks) {
		return blocks.stream().flatMap(b -> b.getNumbers().stream()).sorted().toList();
	}

	private static VCard parseSingle(String vCard) throws Exception {
		try (VCardReader reader = new VCardReader(new StringReader(vCard), VCardVersion.V3_0)) {
			VCard card = reader.readNext();
			assertNotNull(card, vCard);
			assertTrue(reader.getWarnings().isEmpty(), reader.getWarnings() + ": " + vCard);
			assertNull(reader.readNext());
			return card;
		}
	}

	private static HttpServletRequest request(String body) {
		return (HttpServletRequest) Proxy.newProxyInstance(TestPublicationContact.class.getClassLoader(),
			new Class<?>[] { HttpServletRequest.class }, (proxy, m, args) -> {
				switch (m.getName()) {
					case "getReader": return new BufferedReader(new StringReader(body));
					default: throw new UnsupportedOperationException("Unexpected request access: " + m.getName());
				}
			});
	}

	private static HttpServletResponse response(int[] status) {
		return (HttpServletResponse) Proxy.newProxyInstance(TestPublicationContact.class.getClassLoader(),
			new Class<?>[] { HttpServletResponse.class }, (proxy, m, args) -> {
				switch (m.getName()) {
					case "setStatus": status[0] = (Integer) args[0]; return null;
					case "sendError": throw new AssertionError("sendError() on non-GET request.");
					default: return null;
				}
			});
	}
}
