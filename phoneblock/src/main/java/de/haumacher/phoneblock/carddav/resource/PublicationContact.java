/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.time.Instant;
import java.time.ZoneId;
import java.time.ZonedDateTime;
import java.time.format.DateTimeFormatter;
import java.util.HexFormat;

import de.haumacher.phoneblock.shared.Language;
import de.haumacher.phoneblock.util.I18N;

/**
 * The pseudo contact in the CardDAV address book that shows when the blocklist was
 * published, e.g. {@code PhoneBlock: Stand 11.12.2026 22:00} (#839).
 *
 * <p>
 * The contact carries only the dummy number {@link #DUMMY_NUMBER}, because the Fritz!Box
 * drops contacts without a number; no call ever matches it. It shows the time of the last publication (not of the download), so that it, and
 * with it the collection ETag, changes only once per publication.
 * </p>
 *
 * <p>
 * The name always starts with {@link #NAME_PREFIX}, independent of the user's language,
 * so that it sorts before the {@code SPAM: ...} entries of the number blocks.
 * </p>
 */
public final class PublicationContact {

	/**
	 * The resource ID (and vCard UID) of the contact. Number blocks are named after a phone
	 * number in international format (starting with {@code +}), so this cannot collide.
	 */
	public static final String ID = "phoneblock-published";

	/**
	 * The language-independent start of the contact name.
	 */
	public static final String NAME_PREFIX = "PhoneBlock: ";

	/**
	 * The resource bundle key of the localized text following {@link #NAME_PREFIX}. The
	 * placeholder <code>{0}</code> is replaced with the formatted publication time.
	 */
	static final String MESSAGE_KEY = "carddav.contact.published";

	/**
	 * The time zone the publication time is shown in. The blocklist is published at 22:00
	 * German time.
	 */
	static final ZoneId ZONE = ZoneId.of("Europe/Berlin");

	private static final DateTimeFormatter GERMAN_FORMAT = DateTimeFormatter.ofPattern("dd.MM.yyyy HH:mm");

	private static final DateTimeFormatter ISO_FORMAT = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm");

	private final long _published;
	private final String _name;
	private final String _vCard;
	private final String _contentHash;

	private PublicationContact(long published, String name) {
		_published = published;
		_name = name;
		_vCard = buildVCard(name);
		_contentHash = hash(_vCard);
	}

	/**
	 * Creates the contact for the given publication time in the given language.
	 *
	 * @param published
	 *        The time of the last blocklist publication in milliseconds since the epoch.
	 * @param language
	 *        The language of the address book owner.
	 */
	public static PublicationContact create(long published, Language language) {
		return new PublicationContact(published, formatName(published, language));
	}

	/**
	 * The display name of the contact.
	 */
	static String formatName(long published, Language language) {
		ZonedDateTime time = Instant.ofEpochMilli(published).atZone(ZONE);
		boolean german = "de".equals(language.locale.getLanguage());
		String date = (german ? GERMAN_FORMAT : ISO_FORMAT).format(time);

		// Plain replacement instead of MessageFormat: A translation containing an apostrophe
		// would otherwise swallow the placeholder.
		String text = I18N.getMessage(language, MESSAGE_KEY).replace("{0}", date);
		return NAME_PREFIX + text;
	}

	/**
	 * The publication time in milliseconds since the epoch.
	 */
	public long getPublished() {
		return _published;
	}

	/**
	 * The display name, e.g. {@code PhoneBlock: Stand 11.12.2026 22:00}.
	 */
	public String getName() {
		return _name;
	}

	/**
	 * The vCard 3.0 entry of the contact: {@code UID}, {@code FN}, {@code N} and the dummy
	 * number {@link #DUMMY_NUMBER}.
	 */
	public String vCardContent() {
		return _vCard;
	}

	/**
	 * Truncated SHA-1 (12 hex chars) over the vCard, used as ETag of the contact and as
	 * component of the collection ETag.
	 */
	public String contentHash() {
		return _contentHash;
	}

	/**
	 * The number of the contact. The Fritz!Box does not take over a contact without a number;
	 * {@code 000} is no dialable number, so no caller can ever match it.
	 */
	public static final String DUMMY_NUMBER = "000";

	private static String buildVCard(String name) {
		String text = escape(name);
		StringBuilder buf = new StringBuilder();
		buf.append("BEGIN:VCARD\n");
		buf.append("VERSION:3.0\n");
		buf.append("UID:").append(ID).append('\n');
		buf.append("FN:").append(text).append('\n');
		buf.append("N:").append(text).append(";;;;\n");
		buf.append("TEL;TYPE=WORK:").append(DUMMY_NUMBER).append('\n');
		buf.append("END:VCARD");
		return buf.toString();
	}

	/**
	 * Escapes a vCard 3.0 text value (RFC 2426, section 4). The German name contains none of
	 * these characters; this only guards translations.
	 */
	static String escape(String value) {
		StringBuilder buf = new StringBuilder(value.length());
		for (int i = 0, n = value.length(); i < n; i++) {
			char ch = value.charAt(i);
			switch (ch) {
				case '\\': buf.append("\\\\"); break;
				case ',': buf.append("\\,"); break;
				case ';': buf.append("\\;"); break;
				case '\n': buf.append("\\n"); break;
				case '\r': break;
				default: buf.append(ch);
			}
		}
		return buf.toString();
	}

	private static String hash(String content) {
		try {
			MessageDigest md = MessageDigest.getInstance("SHA-1");
			byte[] digest = md.digest(content.getBytes(StandardCharsets.UTF_8));
			return HexFormat.of().formatHex(digest, 0, 6);
		} catch (NoSuchAlgorithmException ex) {
			throw new IllegalStateException("SHA-1 not available", ex);
		}
	}
}
