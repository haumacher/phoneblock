/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.mail;

/**
 * Access to the text part of the mails for tests in other packages.
 */
public class MailTexts {

	/** The text part {@link MailServiceImpl} sends with the given HTML. */
	public static String plainText(String html) {
		return MailServiceImpl.htmlToPlainText(html);
	}
}
