/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.captcha;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/**
 * Reading and writing mono WAV files.
 *
 * <p>
 * Reads 16-bit PCM and G.711 A-law (the format of the committed digit clips),
 * writes 16-bit PCM, which every browser plays.
 * </p>
 */
public final class Wav {

	private static final int FORMAT_PCM = 1;
	private static final int FORMAT_ALAW = 6;
	private static final int FORMAT_EXTENSIBLE = 0xFFFE;

	/**
	 * Decoded mono samples with their sample rate.
	 */
	public record Samples(short[] data, int sampleRate) {
	}

	private Wav() {
		// Utility class.
	}

	/**
	 * Decodes a mono WAV file in 16-bit PCM or A-law.
	 *
	 * @throws IOException If the data is no WAV file or has another format.
	 */
	public static Samples read(byte[] wav) throws IOException {
		ByteBuffer in = ByteBuffer.wrap(wav).order(ByteOrder.LITTLE_ENDIAN);
		if (wav.length < 12 || in.getInt(0) != 0x46464952 /* RIFF */ || in.getInt(8) != 0x45564157 /* WAVE */) {
			throw new IOException("Not a WAV file.");
		}

		int format = -1;
		int channels = 0;
		int rate = 0;
		int bits = 0;
		int pos = 12;
		while (pos + 8 <= wav.length) {
			int id = in.getInt(pos);
			int size = in.getInt(pos + 4);
			int body = pos + 8;
			if (size < 0 || body + size > wav.length) {
				// Some encoders write a wrong size for a trailing data chunk.
				size = wav.length - body;
			}
			if (id == 0x20746d66 /* "fmt " */) {
				if (size < 16) {
					throw new IOException("Malformed fmt chunk.");
				}
				format = in.getShort(body) & 0xFFFF;
				channels = in.getShort(body + 2);
				rate = in.getInt(body + 4);
				bits = in.getShort(body + 14);
				if (format == FORMAT_EXTENSIBLE && size >= 26) {
					format = in.getShort(body + 24) & 0xFFFF;
				}
			} else if (id == 0x61746164 /* "data" */) {
				if (format < 0) {
					throw new IOException("Data before format.");
				}
				if (channels != 1) {
					throw new IOException("Not mono: " + channels + " channels.");
				}
				if (format == FORMAT_PCM && bits == 16) {
					short[] data = new short[size / 2];
					for (int n = 0; n < data.length; n++) {
						data[n] = in.getShort(body + 2 * n);
					}
					return new Samples(data, rate);
				} else if (format == FORMAT_ALAW && bits == 8) {
					short[] data = new short[size];
					for (int n = 0; n < size; n++) {
						data[n] = alawToLinear(wav[body + n]);
					}
					return new Samples(data, rate);
				} else {
					throw new IOException("Unsupported format " + format + " with " + bits + " bits.");
				}
			}
			// Chunks are padded to even size.
			pos = body + size + (size & 1);
		}
		throw new IOException("No data chunk.");
	}

	/**
	 * Encodes mono 16-bit samples as PCM WAV file.
	 */
	public static byte[] write(short[] samples, int sampleRate) {
		int dataSize = samples.length * 2;
		ByteBuffer out = ByteBuffer.allocate(44 + dataSize).order(ByteOrder.LITTLE_ENDIAN);
		out.putInt(0x46464952);
		out.putInt(36 + dataSize);
		out.putInt(0x45564157);
		out.putInt(0x20746d66);
		out.putInt(16);
		out.putShort((short) FORMAT_PCM);
		out.putShort((short) 1);
		out.putInt(sampleRate);
		out.putInt(sampleRate * 2);
		out.putShort((short) 2);
		out.putShort((short) 16);
		out.putInt(0x61746164);
		out.putInt(dataSize);
		for (short sample : samples) {
			out.putShort(sample);
		}
		return out.array();
	}

	/**
	 * Decodes a G.711 A-law byte to a 16-bit linear sample.
	 */
	static short alawToLinear(byte code) {
		int a = (code ^ 0x55) & 0xFF;
		int exponent = (a >> 4) & 0x07;
		int mantissa = a & 0x0F;
		int magnitude;
		if (exponent == 0) {
			magnitude = (mantissa << 4) + 8;
		} else {
			magnitude = ((mantissa << 4) + 0x108) << (exponent - 1);
		}
		return (short) ((a & 0x80) != 0 ? magnitude : -magnitude);
	}
}
