/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.OptionalLong;
import java.util.function.LongSupplier;

import de.haumacher.phoneblock.db.DB;
import jakarta.mail.internet.AddressException;

/**
 * Limits the login e-mails sent to one address (#362): at most
 * {@link #MAX_MAILS} within {@link #WINDOW_MS}.
 *
 * <p>
 * Counts every address, with or without account, so that the limit does not
 * reveal who is registered. Different spellings of an address count together
 * (see {@link DB#canonicalEMail(String)}).
 * </p>
 *
 * <p>
 * The counters live in memory only, a restart resets them. Their number is
 * bounded: when {@link #MAX_ADDRESSES} addresses are tracked, expired entries
 * are dropped first, then the least recently used one.
 * </p>
 */
public class LoginMailLimit {

	/**
	 * Mails allowed per address within {@link #WINDOW_MS}.
	 */
	public static final int MAX_MAILS = 3;

	/**
	 * The window the mails are counted in.
	 */
	public static final long WINDOW_MS = 60 * 60 * 1000L;

	/**
	 * Maximum number of addresses tracked.
	 */
	public static final int MAX_ADDRESSES = 10_000;

	private final LongSupplier _clock;

	private final int _maxAddresses;

	/**
	 * Send times per canonical address, oldest first, in access order.
	 */
	private final LinkedHashMap<String, long[]> _sent = new LinkedHashMap<>(16, 0.75f, true);

	/**
	 * Creates a {@link LoginMailLimit} with the system clock.
	 */
	public LoginMailLimit() {
		this(System::currentTimeMillis, MAX_ADDRESSES);
	}

	/**
	 * Creates a {@link LoginMailLimit}.
	 *
	 * @param clock The current time in milliseconds.
	 * @param maxAddresses The maximum number of addresses tracked.
	 */
	public LoginMailLimit(LongSupplier clock, int maxAddresses) {
		_clock = clock;
		_maxAddresses = maxAddresses;
	}

	/**
	 * Records a mail to the given address, if the limit allows it.
	 *
	 * @param email The address as entered.
	 * @return Empty if the mail may be sent (and has been counted), otherwise the
	 *         time in milliseconds from which the next mail is allowed.
	 * @throws AddressException If the address cannot be parsed.
	 */
	public synchronized OptionalLong tryAcquire(String email) throws AddressException {
		String key = DB.canonicalEMail(email);
		long now = _clock.getAsLong();

		long[] times = _sent.get(key);
		int active = times == null ? 0 : countActive(times, now);
		if (active >= MAX_MAILS) {
			// The oldest mail still in the window decides.
			return OptionalLong.of(times[times.length - active] + WINDOW_MS);
		}

		long[] update = new long[active + 1];
		if (active > 0) {
			System.arraycopy(times, times.length - active, update, 0, active);
		}
		update[active] = now;
		if (times == null) {
			makeRoom(now);
		}
		_sent.put(key, update);
		return OptionalLong.empty();
	}

	/**
	 * The number of addresses currently tracked.
	 */
	synchronized int size() {
		return _sent.size();
	}

	private void makeRoom(long now) {
		if (_sent.size() < _maxAddresses) {
			return;
		}
		for (Iterator<long[]> it = _sent.values().iterator(); it.hasNext(); ) {
			if (countActive(it.next(), now) == 0) {
				it.remove();
			}
		}
		Iterator<Map.Entry<String, long[]>> it = _sent.entrySet().iterator();
		while (_sent.size() >= _maxAddresses && it.hasNext()) {
			it.next();
			it.remove();
		}
	}

	private static int countActive(long[] times, long now) {
		int active = 0;
		for (int n = times.length - 1; n >= 0 && times[n] > now - WINDOW_MS; n--) {
			active++;
		}
		return active;
	}

	/**
	 * The minutes until the given time, rounded up, at least one.
	 */
	public static long minutesUntil(long time, long now) {
		return Math.max(1, (time - now + 59_999) / 60_000);
	}

}
