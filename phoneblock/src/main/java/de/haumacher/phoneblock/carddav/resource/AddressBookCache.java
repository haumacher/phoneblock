/*
 * Copyright (c) 2023 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.IdentityHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentMap;
import java.util.function.Function;
import java.util.stream.Collectors;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.analysis.NumberTree;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBBlocklistEntry;
import de.haumacher.phoneblock.db.IDBService;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.shared.Language;
import jakarta.servlet.ServletContextEvent;
import jakarta.servlet.ServletContextListener;

/**
 * Cache for user address books that keep the data in memory between requests.
 *
 * @author <a href="mailto:haui@haumacher.de">Bernhard Haumacher</a>
 */
public class AddressBookCache implements ServletContextListener {

	/** Appended to the name of a personal block whose number is also the name of a common block. */
	private static final String PERSONAL_SUFFIX = "-own";
	
	private static final Logger LOG = LoggerFactory.getLogger(AddressBookCache.class);

	private final Cache<String, AddressBookResource> _userCache = new Cache<>("user");

	private final Cache<ListType, CommonList> _numberCache = new Cache<>("common");

	private static AddressBookCache _instance;

	private IDBService _db;
	
	public AddressBookCache(IDBService db) {
		_db = db;
	}
	
	/**
	 * The system-wide {@link AddressBookCache}.
	 */
	public static AddressBookCache getInstance() {
		return _instance;
	}

	@Override
	public void contextInitialized(ServletContextEvent sce) {
		_instance = this;
	}
	
	@Override
	public void contextDestroyed(ServletContextEvent sce) {
		if (_instance == this) {
			_instance = null;
		}
	}
	
	/**
	 * Drops a cache entry for the given user.
	 */
	public void flushUserCache(String principal) {
		_userCache.flush(principal);
	}

	/**
	 * Drops every entry from both the per-user and the per-{@link ListType} cache.
	 * Called after a new blocklist release is published so all clients see the
	 * fresh content immediately rather than waiting up to the cache TTL.
	 */
	public void flushAllCaches() {
		_userCache.flushAll();
		_numberCache.flushAll();
	}
	
	/**
	 * Looks up the block list resource for the given user.
	 *
	 * @param settings The user settings (from request attribute).
	 */
	public AddressBookResource lookupAddressBook(String rootUrl, String serverRoot, String resourcePath,
			String principal, UserSettings settings) {
		AddressBookResource cachedResult = _userCache.lookup(principal);
		if (cachedResult != null) {
			if (LOG.isDebugEnabled()) {
				LOG.debug("Address book served from cache for: " + principal);
			}
			return cachedResult;
		}

		long now = System.currentTimeMillis();
		LoadResult result = computeBlocks(principal, now, settings);
		LOG.info("Address book computed for: " + principal
			+ " (" + result.path + ", " + result.blocks.size() + " blocks)");
		AddressBookResource addressBook = new AddressBookResource(rootUrl, serverRoot, resourcePath, principal,
				result.blocks, result.etag, result.fragments, result.contact);
		return _userCache.put(principal, addressBook);
	}

	/**
	 * Compute the blocks for the given user without caching the result. Visible for
	 * testing; the production path goes through {@link #lookupAddressBook}.
	 */
	List<NumberBlock> loadNumbers(String principal, long now, UserSettings settings) {
		return computeBlocks(principal, now, settings).blocks;
	}

	/**
	 * The {@link PublicationContact} of the given user's address book, or {@code null}, if
	 * no blocklist has been published yet. Visible for testing.
	 */
	PublicationContact loadContact(String principal, long now, UserSettings settings) {
		return computeBlocks(principal, now, settings).contact;
	}

	/**
	 * Computes the collection ETag for the given user without materializing an
	 * {@link AddressBookResource} (and therefore without allocating the
	 * per-block {@link AddressResource} wrappers). Used to serve Depth: 0
	 * PROPFINDs on the address-book URL — the dominant iOS-polling pattern.
	 *
	 * <p>
	 * The returned ETag is byte-identical to
	 * {@link AddressBookResource#getEtag()} for the same user state, because
	 * both go through {@link CollectionEtag}.
	 * </p>
	 */
	public String lookupCollectionEtag(String principal, UserSettings settings) {
		return computeBlocks(principal, System.currentTimeMillis(), settings).etag;
	}

	private LoadResult computeBlocks(String principal, long now, UserSettings settings) {
		ListType listType = ListType.valueOf(settings.getDialPrefix(), settings.getMinVotes(),
				settings.getMaxLength(), settings.isWildcards(), settings.isNationalOnly());
		Language language = Language.fromTag(settings.getLang());

		try (SqlSession session = _db.db().openSession()) {
			Users users = session.getMapper(Users.class);
			BlockList blocklist = session.getMapper(BlockList.class);
			SpamReports reports = session.getMapper(SpamReports.class);

			long userId = users.getUserId(principal);
			List<String> personalizations = blocklist.getPersonalizations(userId);
			Set<String> exclusions = blocklist.getExcluded(userId);
			List<String> wildcards = blocklist.getWildcards(userId, true);

			if (personalizations.isEmpty() && exclusions.isEmpty() && wildcards.isEmpty()) {
				CommonList common = getCommonList(users, reports, listType, now);
				int settingsHash = listType.hashCode();
				String etag = CollectionEtag.compose(common.blocksHash(),
					CollectionEtag.hashPersonalSingletons(List.of()), settingsHash);
				return LoadResult.create(common.blocks(), settingsHash, etag, "common-only", common::fragments,
					common.contact(language));
			}

			CommonList common = getCommonList(users, reports, listType, now);
			PublicationContact contact = common.contact(language);
			int settingsHash = listType.hashCode() ^ personalSettingsHash(personalizations, exclusions, wildcards);

			if (hasEffectiveExclusion(exclusions, common)) {
				// Rare path (~0.3% of users): a personal exclusion intersects the
				// common list and would change wildcard structure. Run the full
				// per-user pipeline.
				List<NumberBlock> blocks = loadNumbersFull(reports, personalizations, exclusions, wildcards, listType, now);
				String etag = CollectionEtag.forFullPipeline(blocks, settingsHash);
				return LoadResult.create(blocks, settingsHash, etag, "full pipeline", block -> null, contact);
			}

			// Common buckets + personal singletons (deduplicated against common).
			List<NumberBlock> blocks = new ArrayList<>(common.blocks());
			Set<String> personalSingletons = new LinkedHashSet<>();
			for (String phoneId : personalizations) {
				String phone = NumberAnalyzer.toInternationalFormat(phoneId);
				if (common.covers(phone) || !personalSingletons.add(phone)) {
					continue;
				}
				blocks.add(personalBlock(common, phone));
			}
			// Personal wildcards (#377): emitted as their own '<prefix>*' blocks. A passive
			// list cannot carve a more-specific personal exclusion out of a wildcard, so the
			// fine-grained longest-match override stays a device-side capability.
			for (String wildcardId : wildcards) {
				String wildcard = NumberAnalyzer.toInternationalFormat(wildcardId) + "*";
				if (personalSingletons.add(wildcard)) {
					blocks.add(personalBlock(common, wildcard));
				}
			}
			String etag = CollectionEtag.compose(common.blocksHash(),
				CollectionEtag.hashPersonalSingletons(List.copyOf(personalSingletons)), settingsHash);
			return LoadResult.create(blocks, settingsHash, etag, "common+personal", common::fragments, contact);
		}
	}

	/**
	 * The block of a single personal number or wildcard.
	 *
	 * <p>Named like the number itself, unless this is also the prefix naming a block of the common
	 * list: the names identify the contacts of the address book and must be unique.</p>
	 */
	private static NumberBlock personalBlock(CommonList common, String number) {
		String name = common.hasBlock(number) ? number + PERSONAL_SUFFIX : number;
		return new NumberBlock(name, List.of(number));
	}

	private static final class LoadResult {
		final List<NumberBlock> blocks;
		final int settingsHash;
		final String etag;
		final String path;
		final Function<NumberBlock, BlockFragments> fragments;
		final PublicationContact contact;

		LoadResult(List<NumberBlock> blocks, int settingsHash, String etag, String path,
				Function<NumberBlock, BlockFragments> fragments, PublicationContact contact) {
			this.blocks = blocks;
			this.settingsHash = settingsHash;
			this.etag = etag;
			this.path = path;
			this.fragments = fragments;
			this.contact = contact;
		}

		/**
		 * Creates a {@link LoadResult} whose ETag includes the given contact.
		 *
		 * @param blocksEtag
		 *        The collection ETag of the blocks alone.
		 * @param contact
		 *        The {@link PublicationContact}, or {@code null}.
		 */
		static LoadResult create(List<NumberBlock> blocks, int settingsHash, String blocksEtag, String path,
				Function<NumberBlock, BlockFragments> fragments, PublicationContact contact) {
			String etag = CollectionEtag.withContact(blocksEtag, contact == null ? null : contact.contentHash());
			return new LoadResult(blocks, settingsHash, etag, path, fragments, contact);
		}
	}

	/**
	 * Looks up the unmodified common block list for the given list type. Public API,
	 * intended for callers that need the shared list without per-user modification.
	 */
	public List<NumberBlock> lookupBlockList(ListType listType, long now) {
		try (SqlSession session = _db.db().openSession()) {
			Users users = session.getMapper(Users.class);
			SpamReports reports = session.getMapper(SpamReports.class);
			return getCommonList(users, reports, listType, now).blocks();
		}
	}

	private CommonList getCommonList(Users users, SpamReports reports, ListType listType, long now) {
		CommonList cached = _numberCache.lookup(listType);
		if (cached != null) {
			return cached;
		}
		List<NumberBlock> blocks = loadNumbersFull(reports, Collections.emptyList(), Collections.emptySet(),
				Collections.emptyList(), listType, now);

		// Read together with the published blocks: both change only with a publication
		// sweep, after which all caches are flushed.
		Long published = DB.getBlocklistPublished(users);
		return _numberCache.put(listType, new CommonList(blocks, published));
	}

	/**
	 * Returns true if any exclusion would actually subtract a number from what the
	 * user sees in the common list — either as a concrete entry or as a number
	 * covered by a wildcard. Exclusions on numbers that are not in the common list
	 * are no-ops and the user can still be served from the common cache.
	 */
	static boolean hasEffectiveExclusion(Set<String> exclusions, CommonList common) {
		for (String phoneId : exclusions) {
			String phone = NumberAnalyzer.toInternationalFormat(phoneId);
			if (common.covers(phone)) {
				return true;
			}
		}
		return false;
	}

	/**
	 * Hash mixing personalizations and exclusions into the collection ETag so that
	 * two users with the same common list but different personal lists see distinct
	 * ETags.
	 */
	private static int personalSettingsHash(List<String> personalizations, Set<String> exclusions, List<String> wildcards) {
		List<String> sortedP = new ArrayList<>(personalizations);
		Collections.sort(sortedP);
		List<String> sortedE = new ArrayList<>(exclusions);
		Collections.sort(sortedE);
		List<String> sortedW = new ArrayList<>(wildcards);
		Collections.sort(sortedW);
		int hash = 1;
		for (String s : sortedP) {
			hash = 31 * hash + s.hashCode();
		}
		hash = 31 * hash + 0x55555555;
		for (String s : sortedE) {
			hash = 31 * hash + s.hashCode();
		}
		hash = 31 * hash + 0x33333333;
		for (String s : sortedW) {
			hash = 31 * hash + s.hashCode();
		}
		return hash;
	}

	private List<NumberBlock> loadNumbersFull(SpamReports reports, List<String> personalizations, Set<String> exclusions,
			List<String> wildcards, ListType listType, long now) {
		boolean nationalOnly = listType.isNationalOnly();
		String dialPrefix = listType.getDialPrefix();

		// Use the published blocklist state so the address-book content (and
		// its ETag) only changes once per release, not on every individual
		// vote (#342). Votes are the bucket floors and Heat the log4 class of
		// the *region* the list is built for — where the spam reports come
		// from, not where the number originates (#340): a GB number flooding
		// German users tops German lists. Both frozen at publication, so a
		// TTL-expired cache regenerates byte-identical content between two
		// releases.
		List<DBBlocklistEntry> result = reports.getPublishedReports(dialPrefix);
		NumberTree numberTree = new NumberTree();
		for (DBBlocklistEntry report : result) {
			String phoneId = report.getPhone();
			String phone = NumberAnalyzer.toInternationalFormat(phoneId);

			// Only filter by dial prefix if it's valid and national-only mode is enabled
			if (nationalOnly && !phone.startsWith(dialPrefix)) {
				continue;
			}

			numberTree.insert(phone, report.getVotes(), report.getHeat());
		}

		// Enter white-listed numbers with with negative weight to prevent adding those numbers to wildcard blocks. 
		Set<String> whitelist = reports.getWhiteList();
		for (String phone : whitelist) {
			phone = NumberAnalyzer.toInternationalFormat(phone);
			
			numberTree.insert(phone, -1_000_000, 0);
		}
		for (String phoneId : exclusions) {
			String phone = NumberAnalyzer.toInternationalFormat(phoneId);

			numberTree.insert(phone, -1_000_000, 0);
		}
		
		// Make sure to override whitelist entries with personal blacklist entries.
		for (String phoneId : personalizations) {
			String phone = NumberAnalyzer.toInternationalFormat(phoneId);

			numberTree.insert(phone, 10_000_000, 0);
		}
		
		if (listType.useWildcards()) {
			numberTree.markWildcards();
		}

		// Personal wildcards (#377) are inserted after markWildcards so they apply even when
		// automatic wildcard folding is off and never tip a common ancestor into a wildcard.
		for (String wildcardId : wildcards) {
			numberTree.insertWildcard(NumberAnalyzer.toInternationalFormat(wildcardId), 10_000_000, 0);
		}

		return numberTree.createNumberBlocksByPrefix(listType.getMinVotes(), listType.getMaxLength());
	}

	/**
	 * Common (per-{@link ListType}) block list with side-indexes used to test whether
	 * a given phone number would already be covered by the common list — either by
	 * a concrete bucket member or by a wildcard.
	 */
	static final class CommonList {
		private final List<NumberBlock> _blocks;
		private final Set<String> _names;
		private final Set<String> _concrete;
		private final List<String> _wildcardPrefixes;
		private final String _blocksHash;
		private final Map<NumberBlock, BlockFragments> _fragments;
		private final Long _published;
		private final ConcurrentMap<Language, PublicationContact> _contacts = new ConcurrentHashMap<>();

		CommonList(List<NumberBlock> blocks) {
			this(blocks, null);
		}

		/**
		 * Creates a {@link CommonList}.
		 *
		 * @param published
		 *        The time of the last blocklist publication, or {@code null}, if there was
		 *        none yet.
		 */
		CommonList(List<NumberBlock> blocks, Long published) {
			_blocks = blocks;
			_published = published;
			Map<NumberBlock, BlockFragments> fragments = new IdentityHashMap<>();
			for (NumberBlock b : blocks) {
				fragments.put(b, new BlockFragments());
			}
			_fragments = fragments;
			Set<String> names = new HashSet<>();
			Set<String> concrete = new HashSet<>();
			List<String> wildcards = new ArrayList<>();
			for (NumberBlock b : blocks) {
				names.add(b.getName());
				for (String n : b.getNumbers()) {
					if (n.endsWith("*")) {
						wildcards.add(n.substring(0, n.length() - 1));
					} else {
						concrete.add(n);
					}
				}
			}
			Collections.sort(wildcards);
			_names = names;
			_concrete = concrete;
			_wildcardPrefixes = wildcards;
			_blocksHash = CollectionEtag.hashBlocks(blocks);
		}

		List<NumberBlock> blocks() {
			return _blocks;
		}

		/**
		 * The {@link PublicationContact} in the given language, or {@code null}, if no
		 * blocklist has been published yet. Shared by all users of this list with the same
		 * language.
		 */
		PublicationContact contact(Language language) {
			if (_published == null) {
				return null;
			}
			return _contacts.computeIfAbsent(language, l -> PublicationContact.create(_published.longValue(), l));
		}

		/**
		 * The shared pre-rendered response fragments of the given block, or
		 * {@code null}, if the block is not part of this list (e.g. a personal
		 * singleton added for a single user).
		 */
		BlockFragments fragments(NumberBlock block) {
			return _fragments.get(block);
		}

		/**
		 * Precomputed hash of the {@link #blocks()} content, fed into the
		 * collection ETag composition for every user that shares this common
		 * list. Computed once per refresh of this cache entry.
		 */
		String blocksHash() {
			return _blocksHash;
		}

		/**
		 * Whether a block of this list has the given name.
		 */
		boolean hasBlock(String name) {
			return _names.contains(name);
		}

		/**
		 * True if {@code number} (in international format) is already covered by the
		 * common list — concretely or under a wildcard.
		 */
		boolean covers(String number) {
			if (_concrete.contains(number)) {
				return true;
			}
			for (String prefix : _wildcardPrefixes) {
				if (number.startsWith(prefix)) {
					return true;
				}
			}
			return false;
		}
	}

	private static final class Cache<K, V> {
		
		private static final long FLUSH_INTERVAL_NANOS = 1_000_000_000L * 60 * 1;

		private final ConcurrentMap<K, CacheEntry<K, V>> _index = new ConcurrentHashMap<>();
		
		private transient long _lastFlush;

		private String _name;

		/** 
		 * Creates a {@link AddressBookCache.Cache}.
		 */
		public Cache(String name) {
			_name = name;
			_lastFlush = nanoTime();
		}
		
		public V put(K key, V value) {
			long now = nanoTime();
			flushCache(now);
			_index.put(key, CacheEntry.create(now, key, value));
			return value;
		}

		/**
		 * Removes an entry with the given key.
		 */
		public void flush(K key) {
			_index.remove(key);
		}

		/**
		 * Drops every entry from this cache.
		 */
		public void flushAll() {
			_index.clear();
		}
		
		public V lookup(K key) {
			CacheEntry<K, V> entry = _index.get(key);
			if (entry != null) {
				long now = nanoTime();
				if (!entry.isStale(now)) {
					entry.cacheHit(now);
					return entry.get();
				}
			}
			return null;
		}

		/** 
		 * The current time in nanoseconds since system boot.
		 */
		private long nanoTime() {
			return System.nanoTime();
		}

		private void flushCache(long now) {
			if (now - _lastFlush < FLUSH_INTERVAL_NANOS) {
				return;
			}
			_lastFlush = now;
			
			int cacheSize = _index.size();
			
			List<CacheEntry<K, ?>> expiredEntries = _index.values().stream().filter(e -> e.isExpired(now)).collect(Collectors.toList());
			int expiredSize = expiredEntries.size();
			
			LOG.info("Dropping {} expired out of {} entries from {} cache.", expiredSize, cacheSize, _name);
			
			for (CacheEntry<K, ?> expiredEntry : expiredEntries) {
				_index.remove(expiredEntry.getKey(), expiredEntry);
			}
		}

	}

	private static final class CacheEntry<K, V> {

		/**
		 * Time a cache entry survives, even it is not used.
		 */
		private static final long UNUSED_CACHE_NANOS = 1_000_000_000L * 60 * 5;
		
		/**
		 * Maximum time, a cache entry is kept, even if it is regularly used.
		 */
		private static final long MAX_CACHE_NANOS = 1_000_000_000L * 60 * 15;
		
		private final K _key;
		private final V _value;
		
		private final long _created;
		private transient long _lastAccess;

		/** 
		 * Creates a {@link CacheEntry}.
		 */
		public CacheEntry(long now, K key, V value) {
			_key = key;
			_value = value;
			_lastAccess = _created = now;
		}
		
		public K getKey() {
			return _key;
		}

		public static <K,V> CacheEntry<K,V> create(long now, K key, V value) {
			return new CacheEntry<>(now, key, value);
		}

		public void cacheHit(long now) {
			_lastAccess = now;
		}

		public V get() {
			return _value;
		}

		private boolean isExpired(long now) {
			return (now - _lastAccess) > UNUSED_CACHE_NANOS || isStale(now);
		}

		private boolean isStale(long now) {
			return (now - _created) > MAX_CACHE_NANOS;
		}
		
	}
}
