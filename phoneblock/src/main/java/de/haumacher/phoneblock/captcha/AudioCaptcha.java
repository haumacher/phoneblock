/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Random;

/**
 * The spoken captcha (#362): a code of six digits, read out from pre-recorded
 * digit clips.
 *
 * <p>
 * The recording is composed on the server: one randomly chosen voice speaks all
 * digits, every digit with its own pitch, speed and loudness, with random pauses
 * between the digits and background noise. The composition is fully determined by a seed, so that listening again
 * plays the identical recording instead of a new variant of the same code.
 * </p>
 */
public final class AudioCaptcha {

	/**
	 * Number of digits of the spoken code.
	 */
	public static final int LENGTH = 6;

	/**
	 * Sample rate of the produced recording (and of the decoded clips).
	 */
	public static final int SAMPLE_RATE = 16000;

	/** Silence (with noise) before the first digit, in ms. */
	static final int LEAD_MIN_MS = 400, LEAD_MAX_MS = 800;

	/** Pause between two digits, in ms. */
	static final int GAP_MIN_MS = 350, GAP_MAX_MS = 1000;

	/** Silence (with noise) after the last digit, in ms. */
	static final int TAIL_MS = 400;

	/**
	 * Pitch factor range of a digit: the clip is played this much faster (and
	 * higher), or slower (and lower).
	 */
	static final double PITCH_MIN = 0.88, PITCH_MAX = 1.12;

	/** Gain range of a digit. */
	static final double GAIN_MIN = 0.6, GAIN_MAX = 1.0;

	/**
	 * Level range of the background noise, RMS relative to full scale in dB. The
	 * clips are normalized to about -18 dBFS speech level.
	 */
	static final double NOISE_MIN_DB = -38, NOISE_MAX_DB = -30;

	/** Highest peak of the result, relative to full scale. */
	static final double PEAK = 0.9;

	/**
	 * Source of the digit clips, see {@link DigitClips}.
	 */
	public interface ClipSource {

		/**
		 * The number of voices.
		 */
		int voices();

		/**
		 * The given digit spoken in the given voice, at {@link AudioCaptcha#SAMPLE_RATE}.
		 */
		short[] clip(int voice, int digit);
	}

	/**
	 * Where a digit was placed in a recording.
	 *
	 * @param digit The digit spoken.
	 * @param voice The voice index, the same for all digits of a recording.
	 * @param pitch The pitch factor applied.
	 * @param start The first sample.
	 * @param length The number of samples.
	 */
	public record Segment(int digit, int voice, double pitch, int start, int length) {
	}

	/**
	 * A composed recording.
	 *
	 * @param samples The samples at {@link AudioCaptcha#SAMPLE_RATE}.
	 * @param segments The placement of the digits, in order.
	 */
	public record Mix(short[] samples, List<Segment> segments) {
	}

	private AudioCaptcha() {
		// Utility class.
	}

	/**
	 * Creates a random code of {@link #LENGTH} digits.
	 */
	public static String createCode(Random rnd) {
		StringBuilder result = new StringBuilder(LENGTH);
		for (int n = 0; n < LENGTH; n++) {
			result.append((char) ('0' + rnd.nextInt(10)));
		}
		return result.toString();
	}

	/**
	 * Normalizes user input for comparison with a spoken code: blanks are dropped
	 * and digits of any script (e.g. Arabic-Indic or full-width digits) are
	 * replaced by ASCII digits.
	 *
	 * @return The normalized input, or {@code null} if it contains anything else
	 *         than digits and blanks.
	 */
	public static String normalizeInput(String input) {
		StringBuilder result = new StringBuilder(input.length());
		for (int n = 0, cnt = input.length(); n < cnt; ) {
			int ch = input.codePointAt(n);
			n += Character.charCount(ch);
			if (Character.isWhitespace(ch) || Character.isSpaceChar(ch)) {
				continue;
			}
			int digit = Character.digit(ch, 10);
			if (digit < 0) {
				return null;
			}
			result.append((char) ('0' + digit));
		}
		return result.toString();
	}

	/**
	 * Composes the WAV recording (16-bit PCM, mono, {@link #SAMPLE_RATE}) of the
	 * given code.
	 *
	 * @param code The digits to speak.
	 * @param clips The digit clips.
	 * @param seed Determines the voice, pitch, pauses and noise.
	 */
	public static byte[] render(String code, ClipSource clips, long seed) {
		return Wav.write(mix(code, clips, new Random(seed)).samples(), SAMPLE_RATE);
	}

	/**
	 * Composes the recording of the given code: one voice, chosen at random, speaks
	 * all digits; pitch, speed, loudness and the pauses vary per digit.
	 */
	public static Mix mix(String code, ClipSource clips, Random rnd) {
		// Plan the digits.
		List<short[]> parts = new ArrayList<>();
		List<Segment> segments = new ArrayList<>();
		double[] gains = new double[code.length()];
		int voice = rnd.nextInt(clips.voices());
		int pos = ms(range(rnd, LEAD_MIN_MS, LEAD_MAX_MS));
		for (int n = 0; n < code.length(); n++) {
			int digit = code.charAt(n) - '0';
			if (digit < 0 || digit > 9) {
				throw new IllegalArgumentException("Not a digit code: " + code);
			}
			if (n > 0) {
				pos += ms(range(rnd, GAP_MIN_MS, GAP_MAX_MS));
			}
			double pitch = range(rnd, PITCH_MIN, PITCH_MAX);
			gains[n] = range(rnd, GAIN_MIN, GAIN_MAX);
			short[] part = resample(clips.clip(voice, digit), pitch);
			parts.add(part);
			segments.add(new Segment(digit, voice, pitch, pos, part.length));
			pos += part.length;
		}
		int length = pos + ms(TAIL_MS);

		// Background noise.
		double[] mix = noise(rnd, length);

		// The digits.
		for (int n = 0; n < parts.size(); n++) {
			short[] part = parts.get(n);
			int start = segments.get(n).start();
			double gain = gains[n];
			for (int i = 0; i < part.length; i++) {
				mix[start + i] += part[i] * gain;
			}
		}

		// Keep below full scale.
		double peak = 1;
		for (double v : mix) {
			peak = Math.max(peak, Math.abs(v));
		}
		double scale = Math.min(1.0, PEAK * Short.MAX_VALUE / peak);
		short[] samples = new short[length];
		for (int i = 0; i < length; i++) {
			samples[i] = (short) Math.round(mix[i] * scale);
		}
		return new Mix(samples, Collections.unmodifiableList(segments));
	}

	/**
	 * Background noise: a blend of white and low-frequency ("brown") noise whose
	 * level slowly swells and fades.
	 */
	private static double[] noise(Random rnd, int length) {
		double rms = Short.MAX_VALUE * Math.pow(10, range(rnd, NOISE_MIN_DB, NOISE_MAX_DB) / 20);
		double brownShare = range(rnd, 0.3, 0.8);
		double modFreq = range(rnd, 0.2, 0.7);
		double modDepth = range(rnd, 0.2, 0.5);
		double modPhase = range(rnd, 0, 2 * Math.PI);

		double[] result = new double[length];
		double brown = 0;
		for (int i = 0; i < length; i++) {
			double white = rnd.nextGaussian();
			// Leaky integrator with about unit variance: 0.2^2 / (1 - 0.98^2) = 1.01.
			brown = 0.98 * brown + 0.2 * white;
			double value = (1 - brownShare) * white + brownShare * brown;
			double mod = 1 - modDepth * (0.5 + 0.5 * Math.sin(2 * Math.PI * modFreq * i / SAMPLE_RATE + modPhase));
			result[i] = rms * value * mod;
		}
		return result;
	}

	/**
	 * Resamples by linear interpolation.
	 *
	 * @param in The input samples.
	 * @param step Input samples per output sample: above 1 shortens the clip and
	 *        raises its pitch, below 1 lengthens and lowers it.
	 */
	static short[] resample(short[] in, double step) {
		if (step == 1.0 || in.length < 2) {
			return in.clone();
		}
		int length = (int) ((in.length - 1) / step) + 1;
		short[] out = new short[length];
		for (int i = 0; i < length; i++) {
			double x = i * step;
			int k = (int) x;
			double frac = x - k;
			int next = Math.min(k + 1, in.length - 1);
			out[i] = (short) Math.round(in[k] * (1 - frac) + in[next] * frac);
		}
		return out;
	}

	private static int ms(double millis) {
		return (int) (millis * SAMPLE_RATE / 1000);
	}

	private static double range(Random rnd, double min, double max) {
		return min + rnd.nextDouble() * (max - min);
	}

}
