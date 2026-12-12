/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.dongle.coredump;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Instant;
import java.util.List;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

/**
 * Tests the core dump layout shared by the upload endpoint and the admin API.
 */
public class TestCoredumpStore {

	private static final String DEVICE_A = "aaaaaaaa-0000-4000-8000-000000000001";
	private static final String DEVICE_B = "bbbbbbbb-0000-4000-8000-000000000002";

	@TempDir
	Path _dir;

	private File write(CoredumpStore store, String fw, String user, String time, int size) throws IOException {
		File file = store.newDumpFile(fw, user, Instant.parse(time).toEpochMilli());
		file.getParentFile().mkdirs();
		Files.write(file.toPath(), new byte[size]);
		return file;
	}

	@Test
	public void testWriteThenList() throws IOException {
		CoredumpStore store = new CoredumpStore(_dir.toFile());
		File a = write(store, "2.0.1", DEVICE_A, "2026-11-01T10:15:30Z", 100);
		write(store, "2.0.2", DEVICE_B, "2026-11-20T08:00:00Z", 200);
		write(store, "2.0.2", DEVICE_A, "2026-11-25T23:59:59Z", 300);

		assertEquals(DEVICE_A + "-20261101-101530.coredump", a.getName());
		assertEquals("2.0.1", a.getParentFile().getName());

		List<CoredumpStore.Entry> all = store.list(null, null, 0, 100);
		assertEquals(3, all.size());
		// Newest first, user and time parsed back from the name.
		CoredumpStore.Entry newest = all.get(0);
		assertEquals("2.0.2", newest.fw());
		assertEquals(DEVICE_A, newest.user());
		assertEquals(Instant.parse("2026-11-25T23:59:59Z").toEpochMilli(), newest.created());
		assertEquals(300, newest.size());
		assertEquals("2.0.2/" + DEVICE_A + "-20261125-235959.coredump", newest.id());
		assertEquals("2.0.1", all.get(2).fw());

		assertEquals(2, store.list("2.0.2", null, 0, 100).size());
		assertEquals(2, store.list(null, DEVICE_A, 0, 100).size());
		assertEquals(1, store.list(null, null, Instant.parse("2026-11-21T00:00:00Z").toEpochMilli(), 100).size());
		assertEquals(1, store.list(null, null, 0, 1).size());
		assertEquals(0, store.list("9.9.9", null, 0, 100).size());
	}

	@Test
	public void testIncompleteUploadsNotListed() throws IOException {
		CoredumpStore store = new CoredumpStore(_dir.toFile());
		File a = write(store, "2.0.2", DEVICE_A, "2026-11-01T10:15:30Z", 100);
		Files.write(new File(a.getParentFile(), "x-20261101-101531.coredump.tmp").toPath(), new byte[5]);

		assertEquals(1, store.list(null, null, 0, 100).size());
		assertNull(store.get("2.0.2", "x-20261101-101531.coredump.tmp"));
	}

	@Test
	public void testGet() throws IOException {
		CoredumpStore store = new CoredumpStore(_dir.toFile());
		File a = write(store, "2.0.2", DEVICE_A, "2026-11-01T10:15:30Z", 42);

		CoredumpStore.Entry entry = store.get("2.0.2", a.getName());
		assertNotNull(entry);
		assertEquals(a, entry.file());
		assertEquals(42, entry.size());
		assertNull(store.get("2.0.1", a.getName()));
	}

	@Test
	public void testNoTraversal() throws IOException {
		File base = _dir.resolve("dumps").toFile();
		CoredumpStore store = new CoredumpStore(base);
		write(store, "2.0.2", DEVICE_A, "2026-11-01T10:15:30Z", 1);
		// A dump-shaped file outside the storage directory.
		Files.write(_dir.resolve("secret.coredump"), new byte[1]);

		assertNull(store.get("..", "secret.coredump"));
		assertNull(store.get("2.0.2/..", "secret.coredump"));
		assertNull(store.get("2.0.2", "../../secret.coredump"));
		assertNull(store.get("2.0.2", ".."));
		assertEquals(0, store.list("..", null, 0, 100).size());
	}

	@Test
	public void testUnsafeUploadParametersSanitized() {
		CoredumpStore store = new CoredumpStore(_dir.toFile());
		File file = store.newDumpFile("../../etc", "a/b", 0);
		assertEquals(_dir.toFile(), file.getParentFile().getParentFile());
		assertEquals(".._.._etc", file.getParentFile().getName());
		assertEquals("a_b-19700101-000000.coredump", file.getName());

		File fallback = store.newDumpFile(null, "..", 0);
		assertEquals("unknown", fallback.getParentFile().getName());
		assertEquals("anonymous-19700101-000000.coredump", fallback.getName());
	}
}
