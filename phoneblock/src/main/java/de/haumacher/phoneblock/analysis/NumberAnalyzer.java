/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.analysis;

import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.Reader;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.function.Consumer;
import java.util.regex.Pattern;
import java.util.stream.Collectors;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import com.opencsv.CSVParserBuilder;
import com.opencsv.CSVReader;
import com.opencsv.CSVReaderBuilder;
import com.opencsv.ICSVParser;
import com.opencsv.exceptions.CsvValidationException;

import de.haumacher.phoneblock.analysis.NumberRejection.Reason;
import de.haumacher.phoneblock.analysis.model.NationalDestinationCode;
import de.haumacher.phoneblock.app.api.model.PhoneInfo;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.location.Countries;
import de.haumacher.phoneblock.location.model.Country;
import de.haumacher.phoneblock.shared.PhoneHash;

/**
 * Utility for analyzing phone numbers.
 */
public class NumberAnalyzer {

	/**
	 * The dial prefix for Germany. For historical reasons, German phone numbers are
	 * stored in national format in the database.
	 */
	public static final String GERMAN_DIAL_PREFIX = "+49";

	/**
	 * The dial prefix of the North American Numbering Plan (US, Canada, Caribbean).
	 *
	 * <p>
	 * There, the trunk prefix {@code 1} is optional: area codes never start with {@code 0} or
	 * {@code 1}, so a national number of exactly 10 digits starting with {@code 2} to {@code 9}
	 * is unambiguous (#432).
	 * </p>
	 */
	public static final String NANP_DIAL_PREFIX = "+1";

	/**
	 * Number of digits of a national number in the North American Numbering Plan (without the
	 * trunk prefix {@code 1}).
	 */
	private static final int NANP_DIGITS = 10;

	/**
	 * A complete NANP number in national format without the trunk prefix {@code 1}.
	 */
	private static final Pattern NANP_NATIONAL = Pattern.compile("[2-9][0-9]{" + (NANP_DIGITS - 1) + "}");

	private static final Logger LOG = LoggerFactory.getLogger(NumberAnalyzer.class);

	private static Node PREFIX_TREE = buildTree();

	/** 
	 * Creates a database ID for the given phone number, or <code>null</code> if the number is invalid. 
	 */
	public static String toId(String phoneText) {
		return toId(phoneText, GERMAN_DIAL_PREFIX);
	}
	
	public static String toId(String phoneText, String dialPrefix) {
		PhoneNumer number = parsePhoneNumber(phoneText, dialPrefix);
		return number == null ? null : getPhoneId(number);
	}

	public static PhoneNumer parsePhoneId(String phoneId) {
		return parsePhoneNumber(phoneId, GERMAN_DIAL_PREFIX);
	}
	
	public static PhoneNumer parsePhoneNumber(String phoneText, String dialPrefix) {
		String phoneNumber = normalizeNumber(phoneText);
		if (phoneNumber.contains("*")) {
			LOG.warn("Ignoring number with wildcard: " + phoneText);
			return null;
		}
		
		return analyze(phoneNumber, dialPrefix);
	}

	/**
	 * A number must only consist of digits optionally prefixed by a '+' sign and
	 * optionally ending in a '*' sign. All other characters must be discarded.
	 */
	private static final Pattern NORMALIZE_PATTERN = Pattern.compile("^[^\\+0-9]|(?<=.)[^0-9](?=.)|[^0-9\\*]$");

	/** 
	 * Removes grouping characters from the given phone number.
	 */
	public static String normalizeNumber(String phoneNumber) {
		return NORMALIZE_PATTERN.matcher(phoneNumber.strip()).replaceAll("");
	}

	/**
	 * Converts a phone ID (phone format used in the database) to a phone number in international format.
	 */
	public static String toInternationalFormat(String phoneId) {
		// Numbers are stored in German national format, internationalize them.
		if (phoneId.startsWith("00")) {
			phoneId = "+" + phoneId.substring(2);
		} else {
			// The number is a national German number (that must start with a single zero).
			phoneId = GERMAN_DIAL_PREFIX + phoneId.substring(1);
		}
		return phoneId;
	}

	/**
	 * Shortest phone-ID prefix accepted as a wildcard block (#377).
	 *
	 * <p>
	 * Breadth is self-limiting through the report weight, so we only guard against a
	 * prefix so short it blocks almost everything on the user's own devices. At length 3
	 * a user can block a non-German country code ({@code +1} &rarr; {@code 001}) or a German
	 * city ({@code +49 30} &rarr; {@code 030}), while a bare {@code 0} (all national) or
	 * {@code 00} (all international) is still rejected.
	 * </p>
	 *
	 * <p>
	 * <b>Known limitation (#377):</b> wildcards are stored and matched in this German-centric
	 * phone-ID form. German numbers shed their country code ({@code +49 30} &rarr; {@code 030}),
	 * everyone else keeps {@code 00<cc>} ({@code +1} &rarr; {@code 001}). A clean prefix exists
	 * for foreign country codes, but <em>not</em> for "all of Germany": {@code +49} &rarr;
	 * {@code 0} matches every phone-ID (German {@code 0…} and international {@code 00…} alike).
	 * Blocking a whole country symmetrically requires storing/matching wildcards in international
	 * ({@code +CC}) form; until then this floor caps the damage at city level for Germany.
	 * </p>
	 */
	public static final int MIN_WILDCARD_PREFIX_LENGTH = 3;

	/**
	 * Converts a phone number prefix (international {@code +}, {@code 00}-international or
	 * national form) to the database phone-ID prefix used as a wildcard-block key (#377).
	 *
	 * <p>
	 * Unlike {@link #toId}, this does not run country analysis, so it also works for a
	 * partial number (a prefix). It is the inverse of {@link #toInternationalFormat}.
	 * </p>
	 *
	 * <p>
	 * The prefix is read like a number entered by a user from the country of the given dial
	 * prefix: the international prefixes of that country are accepted in addition to {@code +}
	 * and {@code 00}, a national prefix starts with the trunk prefix of that country, and in the
	 * North American Numbering Plan the trunk prefix {@code 1} may be left out (#432).
	 * </p>
	 *
	 * @return the digits-only phone-ID prefix, or {@code null} if the input is not a
	 *         usable prefix (empty, contains a wildcard char, or shorter than
	 *         {@link #MIN_WILDCARD_PREFIX_LENGTH}).
	 */
	public static String toWildcardId(String prefixText, String dialPrefix) {
		String normalized = normalizeNumber(prefixText);
		if (normalized.isEmpty() || normalized.contains("*")) {
			return null;
		}

		Country userCountry = userCountry(dialPrefix);
		List<String> trunkPrefixes = userCountry == null ? null : userCountry.getTrunkPrefixes();
		List<String> internationalPrefixes = userCountry == null ? null : userCountry.getInternationalPrefixes();

		String international;
		String internationalPrefix;
		if (normalized.startsWith("+")) {
			international = normalized;
		} else if ((internationalPrefix = PhoneHash.matchInternationalPrefix(normalized, internationalPrefixes)) != null) {
			international = "+" + normalized.substring(internationalPrefix.length());
		} else if (normalized.startsWith("00")) {
			return null;
		} else if (NANP_DIAL_PREFIX.equals(dialPrefix) && isNanpAreaCodeStart(normalized.charAt(0))) {
			// National number without the optional trunk prefix 1 (#432).
			international = dialPrefix + normalized;
		} else {
			// National number in the user's country.
			international = null;
			List<String> sortedPrefixes = new ArrayList<>(trunkPrefixesOrDefault(trunkPrefixes));
			sortedPrefixes.sort((a, b) -> Integer.compare(b.length(), a.length()));
			for (String trunkPrefix : sortedPrefixes) {
				if (normalized.startsWith(trunkPrefix)) {
					international = dialPrefix + normalized.substring(trunkPrefix.length());
					break;
				}
			}
			if (international == null) {
				return null;
			}
		}

		String phoneId;
		if (international.startsWith(GERMAN_DIAL_PREFIX)) {
			phoneId = "0" + international.substring(GERMAN_DIAL_PREFIX.length());
		} else {
			phoneId = "00" + international.substring(1);
		}

		return phoneId.length() < MIN_WILDCARD_PREFIX_LENGTH ? null : phoneId;
	}

	public static PhoneNumer analyzePhoneID(String phone) {
		return analyze(phone, GERMAN_DIAL_PREFIX);
	}
	
	public static PhoneInfo phoneInfoFromId(String phoneId) {
		PhoneNumer number = analyzePhoneID(phoneId);
		if (number == null) {
			// Safety: Prevent NPE, if phoneId is invalid.
			return PhoneInfo.create().setPhone(phoneId);
		}
		return phoneInfoFromNumber(number);
	}

	public static PhoneInfo phoneInfoFromNumber(PhoneNumer number) {
		PhoneInfo result = PhoneInfo.create()
			.setPhone(number.getPlus())
			.setLabel(number.getShortcut());
		if (number.hasCity()) {
			result.setLocation(number.getCity());
		}
		return result;
	}

	/**
	 * Analyzes the given (normalized) phone number.
	 * @param dialPrefix The users local dial prefix.
	 */
	public static PhoneNumer analyze(String phone, String dialPrefix) {
		return analyze(phone, dialPrefix, rejection -> {});
	}

	/**
	 * Explains why the given search text is not accepted as phone number.
	 *
	 * @param query The search text as entered by the user.
	 * @param dialPrefix The users local dial prefix.
	 * @return The reason for the rejection, or <code>null</code> if the text is a valid number.
	 */
	public static NumberRejection diagnose(String query, String dialPrefix) {
		String rawPhoneNumber = normalizeNumber(query);
		if (rawPhoneNumber.isEmpty() || rawPhoneNumber.contains("*")) {
			return new NumberRejection(Reason.NO_NUMBER);
		}

		NumberRejection[] result = {null};
		analyze(rawPhoneNumber, dialPrefix, rejection -> result[0] = rejection);
		return result[0];
	}

	/**
	 * Analyzes the given (normalized) phone number and reports the reason, if it is not valid.
	 */
	private static PhoneNumer analyze(String phone, String dialPrefix, Consumer<NumberRejection> onReject) {
		// Look up country by dial prefix to get the trunk and international prefixes for parsing.
		// Multiple countries can share the same dial prefix (e.g. USA/Canada with +1), they
		// share the prefixes, too.
		Country userCountry = userCountry(dialPrefix);
		List<String> userTrunkPrefixes = userCountry == null ? null : userCountry.getTrunkPrefixes();
		List<String> userInternationalPrefixes = userCountry == null ? null : userCountry.getInternationalPrefixes();

		String plus;
		if (NANP_DIAL_PREFIX.equals(dialPrefix) && !phone.isEmpty() && isNanpAreaCodeStart(phone.charAt(0))) {
			// National number without the optional trunk prefix 1 (#432).
			if (NANP_NATIONAL.matcher(phone).matches()) {
				plus = dialPrefix + phone;
			} else {
				onReject.accept(new NumberRejection(phone.length() < NANP_DIGITS ? Reason.TOO_SHORT : Reason.NO_NUMBER));
				return null;
			}
		} else {
			plus = PhoneHash.toInternationalForm(phone, dialPrefix, userTrunkPrefixes, userInternationalPrefixes);
			if (plus == null) {
				// Not a valid number.
				onReject.accept(internationalFormRejection(phone, dialPrefix, userTrunkPrefixes, userInternationalPrefixes));
				return null;
			}
			if (NANP_DIAL_PREFIX.equals(dialPrefix) && !isInternational(phone, userInternationalPrefixes)
					&& plus.length() < NANP_DIAL_PREFIX.length() + NANP_DIGITS) {
				// National number with trunk prefix 1, but less than 10 digits following.
				onReject.accept(new NumberRejection(Reason.TOO_SHORT));
				return null;
			}
		}

		PrefixInfo info = findInfo(plus);
		String countryCode = info.getCountryCode();
		if (countryCode == null) {
			onReject.accept(new NumberRejection(Reason.UNKNOWN_COUNTRY_CODE).setPlus(plus));
			return null;
		}

		// Numbers seen in real live seem to exceed the maximum digit size in the numbering plan. 
		// E.g. +49-9131-9235017072 from Erlangen(9131)/Germany(49) is a number observed by many users, 
		// even if the numbering plan for Germany states that numbers with the prefix 9131 have 
		// a maximum length of 11 digits (9131-9235017-072). Does this mean that the suffix (072) that 
		// exceeds the digits in the numbering plan is a direct dialing suffix for the 
		// connection 9131-9235017?
		// 
//		int maxDigits = info.getMaxDigits();
//		if (maxDigits >= 0) {
//			if (plus.length() > maxDigits + countryCode.length()) {
//				return null;
//			}
//		}
		
		int minDigits = info.getMinDigits();
		if (minDigits >= 0) {
			if (plus.length() < minDigits + countryCode.length()) {
				onReject.accept(new NumberRejection(Reason.TOO_SHORT_FOR_PREFIX)
					.setPlus(plus)
					.setCountryCode(countryCode)
					.setPrefix(info.getCityCode())
					.setMinDigits(minDigits)
					.setDigits(plus.length() - countryCode.length()));
				return null;
			}
		}

		// Validate that the local part doesn't start with any trunk prefix
		// IMPORTANT: Use trunk prefixes from the NUMBER'S country, not the user's country
		// For example: German user searching for Italian number +390123456789 should use Italian trunk prefixes
		// The international form should never contain trunk prefixes - they should have been removed during normalization
		// For example: Germany uses "0" as trunk prefix, so +49 0... is invalid (should be +49 ...)
		// But for Italy (trunk prefix is empty), +39 0... is valid because 0 is part of the area code
		List<String> numberTrunkPrefixes = null;
		List<Country> countriesForNumber = Countries.BY_DIAL_PREFIX.get(countryCode);
		if (countriesForNumber != null && !countriesForNumber.isEmpty()) {
			numberTrunkPrefixes = countriesForNumber.get(0).getTrunkPrefixes();
		}

		if (numberTrunkPrefixes != null && !numberTrunkPrefixes.isEmpty()) {
			String localPart = plus.substring(countryCode.length());
			for (String trunkPrefix : numberTrunkPrefixes) {
				if (!trunkPrefix.isEmpty() && localPart.startsWith(trunkPrefix)) {
					// The local part must not start with a trunk prefix
					onReject.accept(new NumberRejection(Reason.TRUNK_PREFIX_AFTER_COUNTRY_CODE)
						.setPlus(plus)
						.setCountryCode(countryCode)
						.setTrunkPrefix(trunkPrefix));
					return null;
				}
			}
		}
		
		PhoneNumer result = PhoneNumer.create();
		result.setPlus(plus);
		String zeroZero = "00" + plus.substring(1);
		result.setZeroZero(zeroZero);

		// Compute dial format using the user's country-specific international prefix
		String internationalPrefix = (userInternationalPrefixes != null && !userInternationalPrefixes.isEmpty())
			? userInternationalPrefixes.get(0)
			: "00";  // fallback to "00" if no data available
		String dial = internationalPrefix + plus.substring(1);
		result.setDial(dial);
		
		result.setCountryCode(countryCode);
		List<Country> countries = info.getCountries();
		result.setCityCode(info.getCityCode());
		result.setCity(info.getCity());
		result.setUsage(info.getUsage());
		
		if (countries.isEmpty()) {
			// There is no shortcut.
			result.setCountry("Unknown");
			result.setShortcut(plus);
			result.setId(zeroZero);
		} else {
			result.setCountry(countries.stream().map(c -> c.getOfficialNameEn()).collect(Collectors.joining(", ")));

			// Build national format by prepending the trunk prefix
			// Use trunk prefixes from the NUMBER'S country (not the user's country)
			// For most countries (e.g., Germany), trunk prefix is "0"
			// For Italy, trunk prefix is empty, so the local part already contains any leading zeros
			String localPart = plus.substring(countryCode.length());
			String national;
			if (numberTrunkPrefixes != null && !numberTrunkPrefixes.isEmpty() && !numberTrunkPrefixes.get(0).isEmpty()) {
				// Country has a non-empty trunk prefix, prepend it
				national = numberTrunkPrefixes.get(0) + localPart;
			} else {
				// Country has no trunk prefix (or empty trunk prefix), use local part as-is
				national = localPart;
			}

			result.setShortcut("(" + countries.stream().map(c -> c.getISO31661Alpha2()).collect(Collectors.joining(", ")) + ") " + national);
			if (GERMAN_DIAL_PREFIX.equals(countryCode)) {
				result.setId(national);
			} else {
				result.setId(zeroZero);
			}
		}
		
		return result;
	}

	/**
	 * Distinguishes the cases in which {@link PhoneHash#toInternationalForm(String, String, List, List)}
	 * rejects a number.
	 */
	private static NumberRejection internationalFormRejection(String phone, String dialPrefix, List<String> trunkPrefixes, List<String> internationalPrefixes) {
		if (isInternational(phone, internationalPrefixes)) {
			return new NumberRejection(Reason.TOO_SHORT);
		}
		if (phone.startsWith("00")) {
			// E.g. "000...": A country code never starts with 0.
			return new NumberRejection(Reason.NO_NUMBER);
		}

		List<String> prefixes = trunkPrefixesOrDefault(trunkPrefixes);
		if (prefixes.stream().anyMatch(p -> p.isEmpty() || phone.startsWith(p))) {
			return new NumberRejection(Reason.TOO_SHORT);
		}
		return new NumberRejection(Reason.MISSING_TRUNK_PREFIX)
			.setCountryCode(dialPrefix)
			.setTrunkPrefix(prefixes.get(0));
	}

	/**
	 * Whether the given (normalized) number is written in international format, i.e. starts with
	 * {@code +}, {@code 00}, or one of the given international prefixes of the user's country.
	 */
	private static boolean isInternational(String phone, List<String> internationalPrefixes) {
		return phone.startsWith("+") || PhoneHash.matchInternationalPrefix(phone, internationalPrefixes) != null;
	}

	/**
	 * Whether the given digit may start an area code in the North American Numbering Plan.
	 */
	private static boolean isNanpAreaCodeStart(char digit) {
		return digit >= '2' && digit <= '9';
	}

	/**
	 * The given trunk prefixes, or {@code 0}, if none are known.
	 */
	private static List<String> trunkPrefixesOrDefault(List<String> trunkPrefixes) {
		return trunkPrefixes == null || trunkPrefixes.isEmpty() ? List.of("0") : trunkPrefixes;
	}

	/**
	 * The country whose trunk and international prefixes are used to parse numbers entered by a
	 * user with the given dial prefix, or {@code null} if the dial prefix is unknown.
	 */
	private static Country userCountry(String dialPrefix) {
		List<Country> countries = Countries.BY_DIAL_PREFIX.get(dialPrefix);
		return countries == null || countries.isEmpty() ? null : countries.get(0);
	}

	/**
	 * Creates an database ID for the given analyzed {@link PhoneNumer}.
	 */
	public static String getPhoneId(PhoneNumer number) {
		return number.getId();
	}

	private static Node buildTree() {
		Node root = new Node('+');
		root._countries = null;
		for (Country country : Countries.all()) {
			for (String dialPrefix : country.getDialPrefixes()) {
				Node node = root.enter(dialPrefix, 1);
				node._contryCode = dialPrefix;
				if (node._countries.isEmpty()) {
					node._countries = Collections.singletonList(country);
				} else {
					ArrayList<Country> update = new ArrayList<>(node._countries);
					update.add(country);
					node._countries = update.stream().filter(c -> c.isIndependent()).toList();
				}
			}
		}
		
		loadNumberingPlan(root, GERMAN_DIAL_PREFIX, "numbering-plan-49-germany.csv", "", "0");
		loadNumberingPlan(root, "+43", "numbering-plan-43-austria.csv", "", "0");
		loadNumberingPlan(root, "+39", "numbering-plan-39-italy.csv", "0", "");
		
		return root;
	}

	private static void loadNumberingPlan(Node root, String dialPrefix, String resource, String cityCodePrefix, String cityCodeDisplayPrefix) {
		// See https://www.itu.int/oth/T0202.aspx?lang=en&parent=T0202
		// See https://www.bundesnetzagentur.de/SharedDocs/Downloads/DE/Sachgebiete/Telekommunikation/Unternehmen_Institutionen/Nummerierung/Rufnummern/ONRufnr/Vorwahlverzeichnis_ONB.zip.html
		try (InputStream in = NumberAnalyzer.class.getResourceAsStream(resource)) {
			try (Reader r = new InputStreamReader(in, StandardCharsets.UTF_8)) {
				Node countryNode = root.find(dialPrefix, 1, root);
				
				ICSVParser parser = new CSVParserBuilder().withSeparator(';').withStrictQuotes(false).build();
		        try (CSVReader csv = new CSVReaderBuilder(r).withCSVParser(parser).build()) {
		        	// Skip header.
		        	csv.readNext();
		        	while (true) {
		        		String[] line = csv.readNext();
		        		if (line == null || line.length < 3) {
		        			break;
		        		}
		        		
		        		String prefix = cityCodePrefix + line[0].replaceAll("[^0-9]", "");
		        		int maxDigits = line[1].isBlank() ? -1 : Integer.parseInt(line[1]);
		        		int minDigits = line[2].isBlank() ? -1 : Integer.parseInt(line[2]);
		        		String usage = line[3];
		        		String info = line[4];
		        		
		        		NationalDestinationCode code = NationalDestinationCode.create()
		        				.setMaxDigits(maxDigits)
		        				.setMinDigits(minDigits)
		        				.setUsage(usage)
		        				.setInfo(info);
		        		
		        		Node node = countryNode.enter(prefix, 0);
		        		if (node._cityCode != null) {
		        			// Ambiguous city code
		        			
		        			node._city = join(node._city, info);
		        			node._info.setUsage(join(node._info.getUsage(), usage));
		        			node._info.setInfo(join(node._info.getInfo(), info));
		        		} else {
		        			node._cityCode = cityCodeDisplayPrefix + prefix;
		        			
		        			node._contryCode = countryNode.getCountryCode();
		        			node._countries = countryNode.getCountries();
		        			node._city = info;
		        			node._info = code;
		        		}
		        	}
				}				
			}
		} catch (CsvValidationException | IOException ex) {
			LOG.error("Failed to read phone prefix list.", ex);
		}
	}
	
	private static String join(String a, String b) {
		return a == null || a.isBlank() ? b : b == null || b.isBlank() ? a : a.equals(b) ? a : a + ", " + b;
	}

	private static PrefixInfo findInfo(String phone) {
		return PREFIX_TREE.find(phone, 1, PREFIX_TREE);
	}
	
	private interface PrefixInfo {
		/**
		 * The well-known number prefix.
		 */
		public String getCountryCode();

		/**
		 * The label for the {@link #getCountryCode()}.
		 */
		public List<Country> getCountries();
		
		/** 
		 * The local dial prefix.
		 */
		String getCityCode();
		
		/**
		 * The city or region. 
		 */
		String getCity();
		
		int getMinDigits();
		
		int getMaxDigits();
		
		String getUsage();
		
	}
	
	private static class Node implements PrefixInfo {
		
		@SuppressWarnings("unused")
		char _ch;
		
		String _contryCode;
		List<Country> _countries = Collections.emptyList();
		String _cityCode;
		String _city;
		NationalDestinationCode _info;
		Node[] _suffixes;
		
		/** 
		 * Creates a {@link Node}.
		 */
		public Node(char ch) {
			_ch = ch;
		}
		
		@Override
		public String getCountryCode() {
			return _contryCode;
		}
		
		@Override
		public List<Country> getCountries() {
			return _countries;
		}
		
		@Override
		public String getCityCode() {
			return _cityCode;
		}
		
		@Override
		public String getCity() {
			return _city;
		}
		
		@Override
		public int getMaxDigits() {
			return _info == null ? -1 : _info.getMaxDigits();
		}
		
		@Override
		public int getMinDigits() {
			return _info == null ? -1 : _info.getMinDigits();
		}
		
		@Override
		public String getUsage() {
			return _info == null ? null : _info.getUsage();
		}

		private Node enter(String prefix, int pos) {
			if (pos == prefix.length()) {
				return this;
			}
			
			char ch = prefix.charAt(pos);
			int index = ch - '0';
			
			if (_suffixes == null) {
				_suffixes = new Node[10];
			}
			
			Node suffix = _suffixes[index];
			if (suffix == null) {
				suffix = new Node(ch);
				_suffixes[index] = suffix;
			}
			
			return suffix.enter(prefix, pos + 1);
		}
		
		private Node find(String number, int pos, Node last) {
			Node result = _contryCode == null ? last : this;
			while (pos < number.length()) {
				char ch = number.charAt(pos);
				int index = ch - '0';
				if (index < 0 || index > 9) {
					// Skip char.
					pos++;
					continue;
				}
				
				if (_suffixes != null) {
					Node suffix = _suffixes[index];
					if (suffix != null) {
						return suffix.find(number, pos + 1, result);
					}
				}
				
				break;
			}
			return result;
		}
	}

	/**
	 * Creates a hash value of the given phone number.
	 * 
	 * <p>
	 * The hash value is used to provide a fast lookup for SPAM numbers when searching with advanced privacy enabled.
	 * </p>
	 */
	public static byte[] getPhoneHash(PhoneNumer number) {
		return getPhoneHash(PhoneHash.createPhoneDigest(), number);
	}
	
	public static byte[] getPhoneHash(MessageDigest digest, PhoneNumer number) {
		return PhoneHash.getPhoneHash(digest, number.getPlus());
	}

	public static PhoneNumer extractNumber(String query, String dialPrefix) {
		String rawPhoneNumber = normalizeNumber(query);
		if (rawPhoneNumber.isEmpty() || rawPhoneNumber.contains("*")) {
			return null;
		}
		
		PhoneNumer number = analyze(rawPhoneNumber, dialPrefix);
		if (number == null) {
			return null;
		}
		return number;
	}

}
