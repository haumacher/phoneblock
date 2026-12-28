/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.security.SecureRandom;
import java.util.concurrent.atomic.AtomicLong;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.app.api.DeviceLinks;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.scheduler.SchedulerService;

/**
 * Tests the names of dongles: chosen when linking, kept when linked again.
 */
public class TestDongleNames {

	private static final long NOW = 1_800_000_000_000L;
	private static final String BROWSER = "Mozilla/5.0 (X11; Linux x86_64) Firefox/140.0";
	private static final String DONGLE_1 = "PhoneBlock-Dongle/2.0.3 (esp32s3) (11111111-1111-1111-1111-111111111111)";
	private static final String DONGLE_1_NEW = "PhoneBlock-Dongle/2.0.4 (esp32s3) (11111111-1111-1111-1111-111111111111)";
	private static final String DONGLE_2 = "PhoneBlock-Dongle/2.0.3 (22222222-2222-2222-2222-222222222222)";

	private SchedulerService _scheduler;
	private DB _db;
	private long _now = NOW;

	@BeforeEach
	public void setUp() throws Exception {
		_scheduler = new SchedulerService();
		_scheduler.contextInitialized(null);
		_db = new DB(TestDB.createTestDataSource(), _scheduler);
		_db.createUser("u", "u", "de", "+49");
		_db.createUser("v", "v", "de", "+49");
	}

	@AfterEach
	public void tearDown() throws Exception {
		_db.shutdown();
		_scheduler.contextDestroyed(null);
	}

	/** Links a dongle in the browser and returns the name of its token after the first use. */
	private String link(String user, String label, String dongle) {
		AuthToken token = _db.createAPIToken(user, _now += 1000, BROWSER, label);
		return use(token, dongle);
	}

	private String use(AuthToken token, String dongle) {
		return _db.checkAuthToken(token.getToken(), _now += 1000, dongle, false).getAuthorization().getLabel();
	}

	@Test
	public void testNameKeptWhenLinkedAgain() {
		assertEquals("Oma", link("u", "Oma", DONGLE_1));
		assertEquals(DongleNames.DEFAULT, link("u", DongleNames.DEFAULT, DONGLE_2), "another dongle");
		assertEquals(DongleNames.DEFAULT, link("v", DongleNames.DEFAULT, DONGLE_1), "another user");

		assertEquals("Oma", link("u", DongleNames.DEFAULT, DONGLE_1_NEW));
		assertEquals("Garage", link("u", "Garage", DONGLE_1), "a new name wins");
		assertEquals("Garage", link("u", DongleNames.DEFAULT, DONGLE_1), "the latest name is kept");
	}

	/** A name reset by the user is not brought back by a firmware update. */
	@Test
	public void testResetNameStaysReset() {
		link("u", "Oma", DONGLE_1);
		AuthToken token = _db.createAPIToken("u", _now += 1000, BROWSER, "Garage");
		use(token, DONGLE_1);
		try (var session = _db.openSession()) {
			session.getMapper(Users.class).renameAuthToken(token.getUserId(), token.getId(), DongleNames.DEFAULT);
			session.commit();
		}
		assertEquals(DongleNames.DEFAULT, use(token, DONGLE_1_NEW));
	}

	/** The name entered with the code becomes the label of the token, the offered default does not. */
	@Test
	public void testNameEnteredWithCode() throws Exception {
		assertEquals("Oma", linkByCode("Home Assistant", " Oma\n"));
		assertEquals("Home Assistant", linkByCode("Home Assistant", DongleNames.DEFAULT));
		assertEquals("Home Assistant", linkByCode("Home Assistant", ""));
		assertEquals(DongleNames.DEFAULT, linkByCode(null, null));
		assertEquals("x".repeat(DeviceLinks.MAX_LABEL_LENGTH), linkByCode(null, "x".repeat(100)));
	}

	private String linkByCode(String deviceLabel, String name) throws Exception {
		DeviceLinks links = new DeviceLinks(new AtomicLong(NOW)::get, new SecureRandom());
		DeviceLinks.Started started = links.start("PhoneBlockDongle", deviceLabel, "192.0.2.1");
		assertEquals(DeviceLinks.Decision.OK, links.approve(started.userCode(), "u", name));
		return links.poll(started.deviceCode(), DONGLE_1, (user, now, agent, label) -> label).token();
	}
}
