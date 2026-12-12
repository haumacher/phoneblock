/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import static org.junit.jupiter.api.Assertions.*;

import java.util.OptionalLong;
import java.util.concurrent.atomic.AtomicLong;

import org.junit.jupiter.api.Test;

import jakarta.mail.internet.AddressException;

/**
 * At most three login e-mails per address and hour (#362). Synthetic addresses only.
 */
public class TestLoginMailLimit {

	private static final long START = 1_800_000_000_000L;
	private static final long MINUTE = 60_000L;

	private final AtomicLong _now = new AtomicLong(START);

	private LoginMailLimit limit(int maxAddresses) {
		return new LoginMailLimit(_now::get, maxAddresses);
	}

	@Test
	void fourthMailRefused() throws AddressException {
		LoginMailLimit limit = limit(100);
		assertTrue(limit.tryAcquire("someone@example.org").isEmpty());
		_now.addAndGet(10 * MINUTE);
		assertTrue(limit.tryAcquire("someone@example.org").isEmpty());
		_now.addAndGet(10 * MINUTE);
		assertTrue(limit.tryAcquire("someone@example.org").isEmpty());
		_now.addAndGet(10 * MINUTE);

		OptionalLong retry = limit.tryAcquire("someone@example.org");
		assertTrue(retry.isPresent(), "Fourth mail within an hour must not be sent.");
		assertEquals(START + LoginMailLimit.WINDOW_MS, retry.getAsLong());
		assertEquals(30, LoginMailLimit.minutesUntil(retry.getAsLong(), _now.get()));

		// Another address is not affected.
		assertTrue(limit.tryAcquire("other@example.org").isEmpty());
	}

	@Test
	void otherSpellingsCount() throws AddressException {
		LoginMailLimit limit = limit(100);
		assertTrue(limit.tryAcquire("Someone@Example.org").isEmpty());
		assertTrue(limit.tryAcquire("  someone@EXAMPLE.ORG ").isEmpty());
		assertTrue(limit.tryAcquire("Some One <someone@example.org>").isEmpty());
		assertTrue(limit.tryAcquire("SOMEONE@example.org").isPresent());
	}

	@Test
	void refusalDoesNotExtendTheWait() throws AddressException {
		LoginMailLimit limit = limit(100);
		for (int n = 0; n < 3; n++) {
			limit.tryAcquire("someone@example.org");
		}
		for (int n = 0; n < 10; n++) {
			_now.addAndGet(MINUTE);
			assertEquals(START + LoginMailLimit.WINDOW_MS, limit.tryAcquire("someone@example.org").getAsLong());
		}
	}

	@Test
	void slidingWindow() throws AddressException {
		LoginMailLimit limit = limit(100);
		limit.tryAcquire("someone@example.org");
		_now.addAndGet(20 * MINUTE);
		limit.tryAcquire("someone@example.org");
		limit.tryAcquire("someone@example.org");
		assertTrue(limit.tryAcquire("someone@example.org").isPresent());

		// The first mail leaves the window: one more is allowed, then the next two decide.
		_now.set(START + LoginMailLimit.WINDOW_MS);
		assertTrue(limit.tryAcquire("someone@example.org").isEmpty());
		OptionalLong retry = limit.tryAcquire("someone@example.org");
		assertEquals(START + 20 * MINUTE + LoginMailLimit.WINDOW_MS, retry.getAsLong());
	}

	@Test
	void bounded() throws AddressException {
		LoginMailLimit limit = limit(10);
		for (int n = 0; n < 3; n++) {
			limit.tryAcquire("target@example.org");
		}
		for (int n = 0; n < 50; n++) {
			limit.tryAcquire("user" + n + "@example.org");
			assertTrue(limit.size() <= 10);
		}

		// Expired entries make room first.
		_now.addAndGet(LoginMailLimit.WINDOW_MS);
		limit.tryAcquire("fresh@example.org");
		assertEquals(1, limit.size());
	}

	@Test
	void invalidAddress() {
		assertThrows(AddressException.class, () -> limit(10).tryAcquire("no address <"));
	}

	@Test
	void minutesRoundedUp() {
		assertEquals(1, LoginMailLimit.minutesUntil(START + 1, START));
		assertEquals(1, LoginMailLimit.minutesUntil(START, START));
		assertEquals(2, LoginMailLimit.minutesUntil(START + MINUTE + 1, START));
		assertEquals(60, LoginMailLimit.minutesUntil(START + LoginMailLimit.WINDOW_MS, START));
	}

}
