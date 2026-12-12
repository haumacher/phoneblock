/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import java.io.IOException;
import java.io.InputStream;
import java.io.UncheckedIOException;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.shared.Language;

/**
 * The spoken digits 0 to 9 of one language, in every voice.
 *
 * <p>
 * The clips are resources {@code digits/<lang>/<voice>/<d>.wav} next to this
 * class, generated once by {@code bin/tts-captcha-digits.py}.
 * </p>
 */
public final class DigitClips implements AudioCaptcha.ClipSource {

	private static final Logger LOG = LoggerFactory.getLogger(DigitClips.class);

	/**
	 * The voice directories, in the order of {@link #clip(int, int)}'s voice index.
	 */
	public static final String[] VOICES = { "female", "male" };

	private static final Map<String, DigitClips> CACHE = new ConcurrentHashMap<>();

	/** Clips indexed by voice and digit, at {@link AudioCaptcha#SAMPLE_RATE}. */
	private final short[][][] _clips;

	private DigitClips(short[][][] clips) {
		_clips = clips;
	}

	@Override
	public int voices() {
		return _clips.length;
	}

	@Override
	public short[] clip(int voice, int digit) {
		return _clips[voice][digit];
	}

	/**
	 * The clips of the given language, falling back to the default language if
	 * the language has no clips.
	 */
	public static DigitClips forLanguage(Language lang) {
		String tag = hasClips(lang.tag) ? lang.tag : Language.getDefault().tag;
		return CACHE.computeIfAbsent(tag, DigitClips::load);
	}

	private static boolean hasClips(String tag) {
		boolean result = DigitClips.class.getResource(resource(tag, 0, 0)) != null;
		if (!result) {
			LOG.warn("No captcha digit clips for language '{}'.", tag);
		}
		return result;
	}

	/**
	 * Loads all clips of the language with the given tag.
	 *
	 * @throws UncheckedIOException If a clip is missing or unreadable.
	 */
	static DigitClips load(String tag) {
		short[][][] clips = new short[VOICES.length][10][];
		for (int voice = 0; voice < VOICES.length; voice++) {
			for (int digit = 0; digit < 10; digit++) {
				clips[voice][digit] = readClip(resource(tag, voice, digit));
			}
		}
		return new DigitClips(clips);
	}

	private static short[] readClip(String name) {
		try (InputStream in = DigitClips.class.getResourceAsStream(name)) {
			if (in == null) {
				throw new IOException("Missing captcha clip: " + name);
			}
			Wav.Samples samples = Wav.read(in.readAllBytes());
			if (samples.data().length == 0) {
				throw new IOException("Empty captcha clip: " + name);
			}
			return AudioCaptcha.resample(samples.data(), (double) samples.sampleRate() / AudioCaptcha.SAMPLE_RATE);
		} catch (IOException ex) {
			throw new UncheckedIOException("Cannot read captcha clip '" + name + "'.", ex);
		}
	}

	private static String resource(String tag, int voice, int digit) {
		return "digits/" + tag + "/" + VOICES[voice] + "/" + digit + ".wav";
	}

}
