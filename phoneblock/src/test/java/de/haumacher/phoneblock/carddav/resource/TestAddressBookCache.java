package de.haumacher.phoneblock.carddav.resource;

import java.util.Arrays;
import java.util.List;

import org.apache.ibatis.session.SqlSession;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Assertions;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.TestDB;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Test case for {@link AddressBookCache}.
 */
public class TestAddressBookCache {

	private SchedulerService _scheduler;
	private DB _db;
	private AddressBookCache _cache;

	long _now = 0;
	

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		
		_db = new DB(TestDB.createTestDataSource(), _scheduler);

		_db.processVotes(NumberAnalyzer.analyze("+39011111111", "+49"), "+39", 20, _now);
		_db.processVotes(NumberAnalyzer.analyze("+39022222222", "+49"), "+39", 2, _now);
		_db.processVotes(NumberAnalyzer.analyze("+49333333333", "+49"), "+39", 20, _now);
		_db.processVotes(NumberAnalyzer.analyze("+49444444444", "+49"), "+39", 2, _now);

		// CardDAV reads the published BLOCKLIST state (#342) — run a
		// publication sweep so the rows show up. Publication always starts at
		// bucket 2; the per-user minVotes settings filter at render time.
		_db.publishBlocklist(_now);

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

	@Test
	public void testLookupNational() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(true);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		List<NumberBlock> numbers = _cache.loadNumbers("u1", _now, settings);
		Assertions.assertEquals(1, numbers.size());
		Assertions.assertEquals(Arrays.asList("+39011111111", "+39022222222"), numbers.get(0).getNumbers());
	}
	
	@Test
	public void testLookupAll() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		List<NumberBlock> numbers = _cache.loadNumbers("u1", _now, settings);
		Assertions.assertEquals(Arrays.asList("+39011111111", "+39022222222", "+49333333333", "+49444444444"), phoneNumbers(numbers));
	}
	
	@Test
	public void testLookupFiltered() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(10);
		_db.updateSettings(settings);

		List<NumberBlock> numbers = _cache.loadNumbers("u1", _now, settings);
		Assertions.assertEquals(Arrays.asList("+39011111111", "+49333333333"), phoneNumbers(numbers));
	}
	
	/**
	 * A personal number that equals the prefix naming a block of the common list made the whole
	 * address book fail with "Duplicate key". It must show up as a contact of its own.
	 */
	@Test
	public void testPersonalNumberEqualsBlockPrefix() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		// "+493" names the common block of +49333333333, both IDs below stand for "+493".
		try (SqlSession session = _db.openSession()) {
			long userId = session.getMapper(Users.class).getUserId("u1");
			BlockList blocklist = session.getMapper(BlockList.class);
			blocklist.addPersonalization(userId, "03", new byte[] {1}, _now);
			blocklist.addPersonalization(userId, "00493", new byte[] {2}, _now);
			session.commit();
		}

		AddressBookResource book = _cache.lookupAddressBook("https://x", "/x", "/addresses/u1/", "u1", settings);
		List<AddressResource> cards = book.list().stream()
			.filter(AddressResource.class::isInstance).map(AddressResource.class::cast).toList();
		Assertions.assertEquals(cards.size(), cards.stream().map(AddressResource::getId).distinct().count());

		List<NumberBlock> blocks = _cache.loadNumbers("u1", _now, settings);
		Assertions.assertEquals(cards.size(), blocks.size());
		Assertions.assertEquals(List.of("+493", "+39011111111", "+39022222222", "+49333333333", "+49444444444")
			.stream().sorted().toList(), phoneNumbers(blocks).stream().sorted().toList());

		// The common block keeps its ID, and every contact can be fetched under its own.
		NumberBlock common = blocks.stream().filter(b -> b.getName().equals("+493")).findFirst().get();
		Assertions.assertEquals(List.of("+49333333333"), common.getNumbers());
		for (AddressResource card : cards) {
			Assertions.assertSame(card, book.lookupAddress(card.getId()));
		}
		Assertions.assertEquals(book.getEtag(), _cache.lookupCollectionEtag("u1", settings));
	}

	/**
	 * The lightweight {@link AddressBookCache#lookupCollectionEtag} must
	 * produce a byte-identical ETag to the heavy
	 * {@link AddressBookCache#lookupAddressBook} path for the same user —
	 * otherwise iOS would see a flapping ctag between the two paths and
	 * resync constantly.
	 */
	@Test
	public void testLookupCollectionEtag_matchesHeavyPath_commonOnly() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		AddressBookResource heavy = _cache.lookupAddressBook(
			"https://x", "/x", "/addresses/u1/", "u1", settings);
		String light = _cache.lookupCollectionEtag("u1", settings);

		Assertions.assertEquals(heavy.getEtag(), light);
	}

	@Test
	public void testLookupCollectionEtag_matchesHeavyPath_personalized() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		_db.addRating("u1", NumberAnalyzer.analyze("+39055555555", "+49"), "+39",
			Rating.E_ADVERTISING, null, "fr", _now);

		// Force a fresh lookup — settings changes invalidate caches but personal
		// rating writes don't, so flush the user cache to mirror what the live
		// PUT path does.
		_cache.flushUserCache("u1");

		AddressBookResource heavy = _cache.lookupAddressBook(
			"https://x", "/x", "/addresses/u1/", "u1", settings);
		String light = _cache.lookupCollectionEtag("u1", settings);

		Assertions.assertEquals(heavy.getEtag(), light);
	}

	@Test
	public void testLookupCollectionEtag_changesWithPersonalization() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		String before = _cache.lookupCollectionEtag("u1", settings);

		_db.addRating("u1", NumberAnalyzer.analyze("+39055555555", "+49"), "+39",
			Rating.E_ADVERTISING, null, "fr", _now);

		String after = _cache.lookupCollectionEtag("u1", settings);
		Assertions.assertNotEquals(before, after);
	}

	@Test
	public void testLookupPersonalized() {
		_db.createUser("u1", "u1", "fr", "+39");
		UserSettings settings = _db.getSettings("u1");
		settings.setNationalOnly(false);
		settings.setMinVotes(2);
		_db.updateSettings(settings);

		_db.addRating("u1", NumberAnalyzer.analyze("+39011111111", "+49"), "+39", Rating.A_LEGITIMATE, null, "fr", _now);
		_db.addRating("u1", NumberAnalyzer.analyze("+39055555555", "+49"), "+39", Rating.E_ADVERTISING, null, "fr", _now);
		_db.addRating("u1", NumberAnalyzer.analyze("+49666666666", "+49"), "+39", Rating.F_GAMBLE, null, "fr", _now);

		List<NumberBlock> numbers = _cache.loadNumbers("u1", _now, settings);
		Assertions.assertEquals(Arrays.asList("+39022222222", "+39055555555", "+49333333333", "+49444444444", "+49666666666"), phoneNumbers(numbers));
	}

	private List<String> phoneNumbers(List<NumberBlock> numbers) {
		return numbers.stream().flatMap(b -> b.getNumbers().stream()).toList();
	}

}
