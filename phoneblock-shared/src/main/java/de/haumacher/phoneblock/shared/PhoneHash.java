package de.haumacher.phoneblock.shared;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.List;

/**
 * Algorithm creating SHA1 hashes of phone numbers compatible with the SPAM check API.
 */
public class PhoneHash {

	public static String toInternationalForm(String phone) {
		return toInternationalForm(phone, "+49");
	}
	
	public static String toInternationalForm(String phone, String dialPrefix) {
		return toInternationalForm(phone, dialPrefix, null);
	}

	/**
	 * Converts a phone number to international format, taking into account country-specific trunk prefixes.
	 *
	 * <p>
	 * Only {@code +} and {@code 00} are accepted as international prefixes. Use
	 * {@link #toInternationalForm(String, String, List, List)} to also accept the international
	 * prefixes of the user's country (e.g. {@code 011} in the US).
	 * </p>
	 *
	 * @param phone The phone number to convert
	 * @param dialPrefix The international dial prefix for the user's country (e.g., "+49")
	 * @param trunkPrefixes List of trunk prefixes for the user's country (e.g., ["0"] for Germany, ["06"] for Hungary, ["8"] for Russia).
	 *                      If null or empty, assumes trunk prefix "0" for backward compatibility.
	 * @return The phone number in international format (starting with "+"), or null if invalid
	 */
	public static String toInternationalForm(String phone, String dialPrefix, List<String> trunkPrefixes) {
		return toInternationalForm(phone, dialPrefix, trunkPrefixes, null);
	}

	/**
	 * Converts a phone number to international format, taking into account the country-specific
	 * trunk and international prefixes of the user's country.
	 *
	 * <p>
	 * A number starting with {@code +}, {@code 00}, or one of the given international prefixes is
	 * an international number. The international prefixes are checked before the trunk prefixes,
	 * since an international prefix may start with the trunk prefix (Russia: international prefix
	 * {@code 810}, trunk prefix {@code 8}). Of several matching international prefixes the longest
	 * wins (Australia: {@code 0011} before {@code 00}). An international prefix is only taken, if
	 * the remaining digits do not start with {@code 0}, since no country code starts with
	 * {@code 0}.
	 * </p>
	 *
	 * @param phone The (normalized) phone number to convert.
	 * @param dialPrefix The international dial prefix for the user's country (e.g., "+49").
	 * @param trunkPrefixes The trunk prefixes of the user's country, see
	 *        {@link #toInternationalForm(String, String, List)}.
	 * @param internationalPrefixes The international prefixes of the user's country (e.g.,
	 *        ["011"] for the US, ["810"] for Russia), accepted in addition to {@code 00}. If
	 *        {@code null} or empty, only {@code 00} is accepted.
	 * @return The phone number in international format (starting with "+"), or null if invalid.
	 */
	public static String toInternationalForm(String phone, String dialPrefix, List<String> trunkPrefixes, List<String> internationalPrefixes) {
		assert dialPrefix != null : "Dial prefix is null.";
		String plus = null;

		String internationalPrefix;
		if (phone.startsWith("+")) {
			plus = phone;
		} else if ((internationalPrefix = matchInternationalPrefix(phone, internationalPrefixes)) != null) {
			plus = "+" + phone.substring(internationalPrefix.length());
		} else if (phone.startsWith("00")) {
			// Not a phone number, a country code never starts with 0 (e.g. "000...").
			return null;
		} else if (trunkPrefixes != null && !trunkPrefixes.isEmpty()) {
			// Try to match trunk prefix
			// Sort by length descending to match longest prefix first (greedy matching)
			List<String> sortedPrefixes = new ArrayList<>(trunkPrefixes);
			sortedPrefixes.sort((a, b) -> Integer.compare(b.length(), a.length()));

			for (String trunkPrefix : sortedPrefixes) {
				if (trunkPrefix.isEmpty()) {
					// Country has no trunk prefix, "0" is part of the area code
					plus = dialPrefix + phone;
					break;
				} else if (phone.startsWith(trunkPrefix)) {
					plus = dialPrefix + phone.substring(trunkPrefix.length());
					break;
				}
			}

			if (plus == null) {
				// Doesn't start with any valid trunk prefix
				return null;
			}
		} else {
			// Backward compatibility: assume trunk prefix is "0"
			if (phone.startsWith("0")) {
				plus = dialPrefix + phone.substring(1);
			} else {
				// No valid number.
				return null;
			}
		}

		if (plus == null || plus.length() <= 8) {
			// Most likely no valid phone number.
			return null;
		}

		return plus;
	}

	/**
	 * Finds the international prefix the given number starts with.
	 *
	 * <p>
	 * Candidates are {@code 00} and the given international prefixes of the user's country, the
	 * longest matching one wins. A prefix only matches, if the digits following it do not start
	 * with {@code 0}, since no country code starts with {@code 0}.
	 * </p>
	 *
	 * @param phone The (normalized) phone number.
	 * @param internationalPrefixes The international prefixes of the user's country, may be
	 *        {@code null}.
	 * @return The matching international prefix, or {@code null} if the number does not start
	 *         with an international prefix.
	 */
	public static String matchInternationalPrefix(String phone, List<String> internationalPrefixes) {
		String result = null;
		if (internationalPrefixes != null) {
			for (String prefix : internationalPrefixes) {
				if (isInternationalPrefix(phone, prefix) && (result == null || prefix.length() > result.length())) {
					result = prefix;
				}
			}
		}
		if (isInternationalPrefix(phone, "00") && (result == null || result.length() < 2)) {
			result = "00";
		}
		return result;
	}

	private static boolean isInternationalPrefix(String phone, String prefix) {
		return !prefix.isEmpty() && phone.startsWith(prefix) && !phone.startsWith("0", prefix.length());
	}

	public static byte[] getPhoneHash(MessageDigest digest, String internationalForm) {
		return digest.digest(internationalForm.getBytes(StandardCharsets.UTF_8));
	}

	public static MessageDigest createPhoneDigest() {
		try {
			return MessageDigest.getInstance("SHA1");
		} catch (NoSuchAlgorithmException ex) {
			throw new IllegalStateException("Cannot hash phone number.", ex);
		}
	}

	public static char hex(int digit) {
		return "0123456789ABCDEF".charAt(digit);
	}

	public static String encodeHash(byte[] hash) {
		StringBuilder result = new StringBuilder();
		for (int n = 0; n < hash.length; n++) {
			char msb = hex((hash[n] >> 4) & 0x0F);
			char lsb = hex(hash[n] & 0x0F);
			result.append(msb);
			result.append(lsb);
		}
	
		String encodedForm = result.toString();
		return encodedForm;
	}

}
