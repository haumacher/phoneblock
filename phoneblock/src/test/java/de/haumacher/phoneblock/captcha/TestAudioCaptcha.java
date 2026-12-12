/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import static org.junit.jupiter.api.Assertions.*;

import java.io.IOException;
import java.util.Arrays;
import java.util.List;
import java.util.Random;

import org.junit.jupiter.api.Test;

import de.haumacher.phoneblock.captcha.AudioCaptcha.Mix;
import de.haumacher.phoneblock.captcha.AudioCaptcha.Segment;

/**
 * Composition of the spoken captcha (#362), checked with synthetic clips: every
 * digit is a tone of its own frequency, so the digits can be recognized in the
 * mix.
 */
public class TestAudioCaptcha {

	private static final int RATE = AudioCaptcha.SAMPLE_RATE;

	/**
	 * Tone clips: digit d in voice v is a 0.4 s sine of {@link #frequency(int, int)}.
	 */
	static final AudioCaptcha.ClipSource TONES = new AudioCaptcha.ClipSource() {
		private final short[][][] _clips = new short[2][10][];
		{
			for (int voice = 0; voice < 2; voice++) {
				for (int digit = 0; digit < 10; digit++) {
					short[] clip = new short[(int) (0.4 * RATE)];
					double f = frequency(voice, digit);
					for (int i = 0; i < clip.length; i++) {
						clip[i] = (short) Math.round(8000 * Math.sin(2 * Math.PI * f * i / RATE));
					}
					_clips[voice][digit] = clip;
				}
			}
		}

		@Override
		public int voices() {
			return 2;
		}

		@Override
		public short[] clip(int voice, int digit) {
			return _clips[voice][digit];
		}
	};

	/** Digits 20 % apart, more than the pitch variation of +-12 %. */
	static double frequency(int voice, int digit) {
		return (voice == 0 ? 400 : 330) * Math.pow(1.2, digit);
	}

	@Test
	void digitsInOrder() {
		for (long seed = 0; seed < 20; seed++) {
			Random rnd = new Random(seed);
			String code = AudioCaptcha.createCode(rnd);
			Mix mix = AudioCaptcha.mix(code, TONES, rnd);

			List<Segment> segments = mix.segments();
			assertEquals(code.length(), segments.size());
			int end = 0;
			for (int n = 0; n < segments.size(); n++) {
				Segment segment = segments.get(n);
				assertEquals(code.charAt(n) - '0', segment.digit(), "Seed " + seed);
				int gap = segment.start() - end;
				int minGap = ms(n == 0 ? AudioCaptcha.LEAD_MIN_MS : AudioCaptcha.GAP_MIN_MS);
				int maxGap = ms(n == 0 ? AudioCaptcha.LEAD_MAX_MS : AudioCaptcha.GAP_MAX_MS);
				assertTrue(gap >= minGap && gap <= maxGap, "Gap " + gap + " before digit " + n + ", seed " + seed);
				assertTrue(segment.pitch() >= AudioCaptcha.PITCH_MIN && segment.pitch() <= AudioCaptcha.PITCH_MAX);
				end = segment.start() + segment.length();

				assertEquals(segment.digit(), recognize(mix.samples(), segment),
					"Digit " + n + " of " + code + " not recognized, seed " + seed);
			}
			assertEquals(end + ms(AudioCaptcha.TAIL_MS), mix.samples().length);
		}
	}

	@Test
	void fixedSeedFixedCode() {
		// With a fixed random source the code and its composition are reproducible.
		Random rnd = new Random(4711);
		String code = AudioCaptcha.createCode(rnd);
		Mix mix = AudioCaptcha.mix(code, TONES, rnd);

		Random again = new Random(4711);
		assertEquals(code, AudioCaptcha.createCode(again));
		Mix mix2 = AudioCaptcha.mix(code, TONES, again);
		assertArrayEquals(mix.samples(), mix2.samples());

		StringBuilder heard = new StringBuilder();
		for (Segment segment : mix.segments()) {
			heard.append(recognize(mix.samples(), segment));
		}
		assertEquals(code, heard.toString());
	}

	@Test
	void sameSeedSameRecording() throws IOException {
		byte[] wav1 = AudioCaptcha.render("407193", TONES, 123L);
		byte[] wav2 = AudioCaptcha.render("407193", TONES, 123L);
		assertArrayEquals(wav1, wav2, "Listening again must play the identical recording.");

		byte[] other = AudioCaptcha.render("407193", TONES, 124L);
		assertFalse(Arrays.equals(wav1, other));

		Wav.Samples samples = Wav.read(wav1);
		assertEquals(RATE, samples.sampleRate());
	}

	@Test
	void oneVoicePerRecording() {
		boolean[] voices = new boolean[2];
		// Random 64-bit seeds as in production (consecutive small seeds give java.util.Random
		// correlated first values).
		Random seeds = new Random(1);
		for (int n = 0; n < 20; n++) {
			long seed = seeds.nextLong();
			List<Segment> segments = AudioCaptcha.mix("407193", TONES, new Random(seed)).segments();
			int voice = segments.get(0).voice();
			for (Segment segment : segments) {
				assertEquals(voice, segment.voice(), "All digits in one voice, seed " + seed);
			}
			voices[voice] = true;
		}
		assertTrue(voices[0] && voices[1], "Different seeds use both voices.");
	}

	@Test
	void pitchVariesPerDigit() {
		List<Segment> segments = AudioCaptcha.mix("000000", TONES, new Random(99)).segments();
		double minPitch = Double.MAX_VALUE, maxPitch = 0;
		int minLength = Integer.MAX_VALUE, maxLength = 0;
		for (Segment segment : segments) {
			minPitch = Math.min(minPitch, segment.pitch());
			maxPitch = Math.max(maxPitch, segment.pitch());
			minLength = Math.min(minLength, segment.length());
			maxLength = Math.max(maxLength, segment.length());
		}
		assertTrue(maxPitch - minPitch > 0.05, "Pitch varies within a recording.");
		assertTrue(maxLength > minLength, "Speed varies within a recording.");
	}

	@Test
	void backgroundNoise() {
		Mix mix = AudioCaptcha.mix("1", TONES, new Random(5));
		Segment segment = mix.segments().get(0);
		// Before the first digit there is noise, no silence.
		double rms = 0;
		for (int i = 0; i < segment.start(); i++) {
			rms += (double) mix.samples()[i] * mix.samples()[i];
		}
		rms = Math.sqrt(rms / segment.start());
		double db = 20 * Math.log10(rms / Short.MAX_VALUE);
		assertTrue(db > AudioCaptcha.NOISE_MIN_DB - 6 && db < AudioCaptcha.NOISE_MAX_DB + 3, "Noise level " + db);
	}

	@Test
	void notADigit() {
		assertThrows(IllegalArgumentException.class, () -> AudioCaptcha.mix("12a", TONES, new Random(1)));
	}

	@Test
	void normalizeInput() {
		assertEquals("123456", AudioCaptcha.normalizeInput(" 12 34\t56 "));
		assertEquals("", AudioCaptcha.normalizeInput("  "));
		assertNull(AudioCaptcha.normalizeInput("12x456"));
	}

	@Test
	void wavRoundTrip() throws IOException {
		short[] data = { 0, 1, -1, Short.MAX_VALUE, Short.MIN_VALUE, 1234 };
		Wav.Samples read = Wav.read(Wav.write(data, 8000));
		assertArrayEquals(data, read.data());
		assertEquals(8000, read.sampleRate());
	}

	@Test
	void alaw() {
		// G.711: 0xD5 and 0x55 are the smallest positive and negative values.
		assertEquals(8, Wav.alawToLinear((byte) 0xD5));
		assertEquals(-8, Wav.alawToLinear((byte) 0x55));
		assertEquals(32256, Wav.alawToLinear((byte) 0xAA));
		assertEquals(-32256, Wav.alawToLinear((byte) 0x2A));
	}

	@Test
	void notAWav() {
		assertThrows(IOException.class, () -> Wav.read(new byte[] { 1, 2, 3 }));
	}

	/**
	 * The digit whose tone (in the segment's voice and pitch) is strongest in the
	 * middle of the segment.
	 */
	private static int recognize(short[] samples, Segment segment) {
		int from = segment.start() + segment.length() / 10;
		int to = segment.start() + segment.length() * 9 / 10;
		int best = -1;
		double bestPower = 0;
		for (int digit = 0; digit < 10; digit++) {
			double power = goertzel(samples, from, to, frequency(segment.voice(), digit) * segment.pitch());
			if (power > bestPower) {
				bestPower = power;
				best = digit;
			}
		}
		return best;
	}

	private static double goertzel(short[] samples, int from, int to, double f) {
		double coeff = 2 * Math.cos(2 * Math.PI * f / RATE);
		double s1 = 0, s2 = 0;
		for (int i = from; i < to; i++) {
			double s = samples[i] + coeff * s1 - s2;
			s2 = s1;
			s1 = s;
		}
		return s1 * s1 + s2 * s2 - coeff * s1 * s2;
	}

	private static int ms(int millis) {
		return millis * RATE / 1000;
	}

}
