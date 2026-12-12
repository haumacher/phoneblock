/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.List;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Review probe for the publication contact (#839): users of different languages share the cached
 * common list, but each gets the contact in their own language, and switching the language
 * changes what the Fritz!Box sees.
 */
public class TestPublicationContactProbe {

	private SchedulerService _scheduler;
	private DB _db;
	private AddressBookCache _cache;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_db = new DB(TestDB.createTestDataSource(), _scheduler);
		_db.processVotes(NumberAnalyzer.analyze("+49301111111", "+49"), "+49", 20, 0);
		_db.processVotes(NumberAnalyzer.analyze("+49402222222", "+49"), "+49", 20, 0);
		_cache = new AddressBookCache(() -> _db);
		_db.publishBlocklist(1000);
	}

	@AfterEach
	public void tearDown() throws Exception {
		_db.shutdown();
		_scheduler.contextDestroyed(null);
	}

	@Test
	public void testLanguagesShareListButNotContact() {
		UserSettings de = createUser("user-de", "de");
		UserSettings en = createUser("user-en", "en-US");

		AddressBookResource bookDe = lookup("user-de", de);
		AddressBookResource bookEn = lookup("user-en", en);

		String nameDe = contact(bookDe).getContact().getName();
		String nameEn = contact(bookEn).getContact().getName();
		assertTrue(nameDe.startsWith("PhoneBlock: Stand "), nameDe);
		assertNotEquals(nameDe, nameEn);

		// Same order of lookups reversed: the first lookup must not fix the language of the cache entry.
		_cache.flushAllCaches();
		assertEquals(nameEn, contact(lookup("user-en", en)).getContact().getName());
		assertEquals(nameDe, contact(lookup("user-de", de)).getContact().getName());

		// Both still have the same blocked numbers.
		assertEquals(numberIds(bookDe), numberIds(bookEn));
	}

	/**
	 * A language switch in the web UI only writes {@code USERS.LANG} (DefaultController); the
	 * contact follows with the next nightly publication, which flushes all address book caches.
	 */
	@Test
	public void testLanguageSwitchChangesEtagAfterNextPublication() {
		createUser("user-a", "de");
		String before = lookup("user-a", _db.getSettings("user-a")).getEtag();

		try (SqlSession tx = _db.openSession()) {
			tx.getMapper(Users.class).setLang("user-a", "en-US");
			tx.commit();
		}
		_db.flushAuthCache("user-a");
		_db.publishBlocklist(1000);
		_cache.flushAllCaches();

		AddressBookResource after = lookup("user-a", _db.getSettings("user-a"));
		assertNotEquals(before, after.getEtag());
		assertTrue(!contact(after).getContact().getName().contains("Stand"), contact(after).getContact().getName());
	}

	private UserSettings createUser(String user, String lang) {
		_db.createUser(user, user, lang, "+49");
		UserSettings settings = _db.getSettings(user);
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);
		return _db.getSettings(user);
	}

	private AddressBookResource lookup(String user, UserSettings settings) {
		return _cache.lookupAddressBook("https://x", "/x", "/addresses/" + user + "/", user, settings);
	}

	private static PublicationContactResource contact(AddressBookResource book) {
		List<PublicationContactResource> result = new ArrayList<>();
		for (Resource child : book.list()) {
			if (child instanceof PublicationContactResource contact) {
				result.add(contact);
			}
		}
		assertEquals(1, result.size());
		return result.get(0);
	}

	private static List<String> numberIds(AddressBookResource book) {
		List<String> result = new ArrayList<>();
		for (Resource child : book.list()) {
			if (child instanceof AddressResource address) {
				result.add(address.getId());
			}
		}
		return result;
	}
}
