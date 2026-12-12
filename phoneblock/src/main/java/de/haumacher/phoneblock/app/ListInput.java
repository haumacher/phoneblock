/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.regex.Pattern;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberRejection;

/**
 * Classifies the text entered into the "add" field of the personal black- or whitelist page (#848).
 *
 * <p>
 * The text holds one or more entries separated by line breaks, {@code ,} or {@code ;}. Blank
 * entries are ignored. An entry with a trailing {@code *} is a wildcard-prefix block (only where
 * wildcards are allowed), every other entry must be a complete phone number. A {@code *} anywhere
 * else is rejected. Every entry that is not accepted is reported with the reason.
 * </p>
 *
 * <p>
 * This is a pure function: it does not touch the database.
 * </p>
 */
public final class ListInput {

	private static final Pattern SEPARATOR = Pattern.compile("[,;\\r\\n]");

	/**
	 * Why an entry is not accepted.
	 */
	public enum Reason {
		/** Not a valid phone number. */
		INVALID_NUMBER,

		/** Too short for a complete phone number (no wildcard alternative offered). */
		TOO_SHORT,

		/**
		 * Too short for a complete phone number, but valid as prefix: the user probably meant a
		 * wildcard block and forgot the {@code *}.
		 */
		TOO_SHORT_USE_WILDCARD,

		/** A {@code *} that is not the last character. */
		WILDCARD_POSITION,

		/** The part before the trailing {@code *} is no valid wildcard prefix (e.g. too short). */
		WILDCARD_INVALID,

		/** A wildcard on a page that does not manage wildcards (the whitelist). */
		WILDCARD_NOT_ALLOWED,
	}

	/**
	 * A rejected entry.
	 *
	 * @param input The entry as entered (trimmed).
	 * @param reason Why it was rejected.
	 * @param suggestion For {@link Reason#TOO_SHORT_USE_WILDCARD} the entry with a {@code *}
	 *        appended, otherwise {@code null}.
	 */
	public record Rejection(String input, Reason reason, String suggestion) {
	}

	/**
	 * The classified input.
	 *
	 * @param numbers Phone IDs of the accepted phone numbers, in input order, without duplicates.
	 * @param wildcards Phone-ID prefixes of the accepted wildcard blocks, in input order, without
	 *        duplicates.
	 * @param rejected The entries that were not accepted, in input order.
	 */
	public record Result(List<String> numbers, List<String> wildcards, List<Rejection> rejected) {

		/** Whether the input contained no entry at all. */
		public boolean isEmpty() {
			return numbers.isEmpty() && wildcards.isEmpty() && rejected.isEmpty();
		}
	}

	private ListInput() {
		// Static utility.
	}

	/**
	 * Classifies the given input.
	 *
	 * @param text The text entered by the user, may be {@code null}.
	 * @param dialPrefix The user's dial prefix, used for numbers in national format.
	 * @param wildcardsAllowed Whether entries with a trailing {@code *} are accepted as wildcard
	 *        blocks.
	 */
	public static Result parse(String text, String dialPrefix, boolean wildcardsAllowed) {
		if (text == null || text.isBlank()) {
			return new Result(Collections.emptyList(), Collections.emptyList(), Collections.emptyList());
		}

		Set<String> numbers = new LinkedHashSet<>();
		Set<String> wildcards = new LinkedHashSet<>();
		List<Rejection> rejected = new ArrayList<>();

		for (String part : SEPARATOR.split(text)) {
			String entry = part.strip();
			if (entry.isEmpty()) {
				continue;
			}

			int star = entry.indexOf('*');
			if (star >= 0) {
				if (!wildcardsAllowed) {
					rejected.add(new Rejection(entry, Reason.WILDCARD_NOT_ALLOWED, null));
				} else if (star != entry.length() - 1) {
					// Note: The check must use the raw entry, since number normalization drops
					// non-digit characters in the middle of a number, including a misplaced '*'.
					rejected.add(new Rejection(entry, Reason.WILDCARD_POSITION, null));
				} else {
					String prefix = NumberAnalyzer.toWildcardId(entry.substring(0, star), dialPrefix);
					if (prefix == null) {
						rejected.add(new Rejection(entry, Reason.WILDCARD_INVALID, null));
					} else {
						wildcards.add(prefix);
					}
				}
				continue;
			}

			String phoneId = NumberAnalyzer.toId(entry, dialPrefix);
			if (phoneId != null) {
				numbers.add(phoneId);
				continue;
			}

			NumberRejection diagnosis = NumberAnalyzer.diagnose(entry, dialPrefix);
			boolean tooShort = diagnosis != null && (
				diagnosis.getReason() == NumberRejection.Reason.TOO_SHORT ||
				diagnosis.getReason() == NumberRejection.Reason.TOO_SHORT_FOR_PREFIX);
			if (!tooShort) {
				rejected.add(new Rejection(entry, Reason.INVALID_NUMBER, null));
			} else if (wildcardsAllowed && NumberAnalyzer.toWildcardId(entry, dialPrefix) != null) {
				rejected.add(new Rejection(entry, Reason.TOO_SHORT_USE_WILDCARD, entry + "*"));
			} else {
				rejected.add(new Rejection(entry, Reason.TOO_SHORT, null));
			}
		}

		return new Result(List.copyOf(numbers), List.copyOf(wildcards), Collections.unmodifiableList(rejected));
	}

}
