#!/usr/bin/env python3
"""Speak the digits 0-9 for the audio captcha (#362) with ElevenLabs.

For every language of tts-captcha-digits.json (the web site's 14 languages)
and both voices (female, male) it writes into

    src/main/java/de/haumacher/phoneblock/captcha/digits/<lang>/<gender>/

    <d>.wav      the digit d, 16 kHz mono G.711 A-law WAV, silence trimmed,
                 level normalized                                (committed)
    voice.json   voice, model and the spoken words               (committed)

280 clips in all. The server composes the captcha recording from these clips
(DigitClips / AudioCaptcha); it never talks to ElevenLabs and needs no key.
The script is not part of the Maven build: run it once, then commit the clips.

voice.json is the cache key: a clip is only spoken again when its word, the
voice or the model changed, so an interrupted run resumes with the missing
clips and a run after editing one word costs one request per voice.

Usage:
    bin/tts-captcha-digits.py --dry-run [--langs "de fr"] [--genders female]
    bin/tts-captcha-digits.py [--langs ...] [--genders ...] [--force]
    bin/tts-captcha-digits.py --placeholder

--dry-run lists the languages, voices, model, the files a run would write and
the characters it would bill, without any paid request (with an API key it
checks the voice IDs over the free voice library endpoint). --placeholder
writes synthetic tones instead of speech (one pitch per digit, no API at all)
for development; their voice.json says "placeholder": true, and a real run
replaces them. Never commit placeholders.

The API key comes from the ELEVENLABS_API_KEY environment variable, else
elevenlabs.apiKey in ~/.gradle/gradle.properties, like
phoneblock-dongle/firmware/scripts/tts-dialog.py. ffmpeg is needed to convert
ElevenLabs' MP3 output.
"""
import argparse
import json
import math
import os
import shutil
import struct
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
MODULE = os.path.dirname(HERE)
CONFIG = os.path.join(HERE, "tts-captcha-digits.json")
OUT = os.path.join(MODULE, "src", "main", "java", "de", "haumacher", "phoneblock", "captcha", "digits")
API = "https://api.elevenlabs.io/v1"

GENDERS = ("female", "male")
RATE = 16000

# Trimming: silence below this level at either end is cut, keeping a short
# margin so the first and last sound stay intact.
TRIM_DBFS = -45
TRIM_KEEP_MS = 30
# Level: every clip to the same active speech level, peaks below PEAK_DBFS.
TARGET_DBFS = -18
PEAK_DBFS = -1
ACTIVE_DBFS = -50


def gradle_property(name):
    path = os.path.expanduser("~/.gradle/gradle.properties")
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                k, sep, v = line.partition("=")
                if sep and k.strip() == name:
                    return v.strip()
    except OSError:
        pass
    return None


def api_key():
    return os.environ.get("ELEVENLABS_API_KEY") or gradle_property("elevenlabs.apiKey")


def request(path, key, body=None):
    req = urllib.request.Request(API + path, headers={"xi-api-key": key})
    if body is not None:
        req.data = json.dumps(body).encode()
        req.add_header("Content-Type", "application/json")
    for attempt in range(4):
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            detail = e.read().decode(errors="replace")[:300]
            if e.code == 429 and attempt < 3:
                time.sleep(2 ** attempt * 5)
                continue
            sys.exit(f"ElevenLabs {path}: HTTP {e.code}: {detail}")
        except urllib.error.URLError as e:
            sys.exit(f"ElevenLabs {path}: {e.reason}")


def config():
    with open(CONFIG, encoding="utf-8") as f:
        cfg = json.load(f)
    for lang, c in cfg["languages"].items():
        if len(c.get("digits", [])) != 10 or not all(isinstance(w, str) and w.strip() for w in c["digits"]):
            sys.exit(f"{CONFIG}: {lang}: need ten digit words")
        for g in GENDERS:
            if not c.get(g, {}).get("voice"):
                sys.exit(f"{CONFIG}: {lang}: no {g} voice")
    return cfg


def spoken_text(lang, word):
    """The text sent to the TTS: the word with a full stop, which gives it a
    falling, final intonation."""
    return word + ("。" if lang.startswith("zh") else ".")


def recorded(d):
    try:
        with open(os.path.join(d, "voice.json"), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def write_voice_json(d, data):
    tmp = os.path.join(d, "voice.json.tmp")
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write("\n")
    os.replace(tmp, os.path.join(d, "voice.json"))


def dbfs(x):
    return 20 * math.log10(max(x, 1e-9) / 32768)


def trim(pcm):
    win = RATE // 100
    thr = 32768 * 10 ** (TRIM_DBFS / 20)
    loud = [i for i in range(0, len(pcm), win) if max(map(abs, pcm[i:i + win])) > thr]
    if not loud:
        return pcm
    keep = TRIM_KEEP_MS * RATE // 1000
    return pcm[max(0, loud[0] - keep):min(len(pcm), loud[-1] + win + keep)]


def normalize(pcm):
    frame = RATE // 50
    thr = 32768 * 10 ** (ACTIVE_DBFS / 20)
    frames = [pcm[i:i + frame] for i in range(0, len(pcm) - frame + 1, frame)]
    act = [f for f in frames if math.sqrt(sum(v * v for v in f) / frame) > thr]
    if not act:
        return pcm
    level = dbfs(math.sqrt(sum(v * v for f in act for v in f) / (frame * len(act))))
    peak = dbfs(max(map(abs, pcm)))
    g = 10 ** (min(TARGET_DBFS - level, PEAK_DBFS - peak) / 20)
    return [max(-32768, min(32767, round(v * g))) for v in pcm]


def write_alaw_wav(pcm, out):
    """Encodes 16-bit samples as a 16 kHz mono A-law WAV (ffmpeg's encoder,
    plain RIFF header without metadata chunks)."""
    raw = struct.pack(f"<{len(pcm)}h", *pcm)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(RATE), "-ac", "1",
                    "-i", "-", "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact",
                    "-c:a", "pcm_alaw", out + ".tmp.wav"], input=raw, check=True)
    os.replace(out + ".tmp.wav", out)


def mp3_to_clip(mp3, out):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", "-", "-ar", str(RATE), "-ac", "1",
                          "-f", "s16le", "-"], input=mp3, check=True, stdout=subprocess.PIPE).stdout
    pcm = list(struct.unpack(f"<{len(raw) // 2}h", raw[:len(raw) // 2 * 2]))
    pcm = normalize(trim(pcm))
    if len(pcm) < RATE // 10:
        sys.exit(f"{out}: suspiciously short clip ({len(pcm)} samples)")
    write_alaw_wav(pcm, out)


def placeholder_clip(digit, gender, out):
    """A synthetic tone, distinct per digit (and an octave apart per gender):
    0.4 s with a short fade, no speech."""
    f = 300 * 1.2 ** digit * (1 if gender == "female" else 0.5)
    n = int(0.4 * RATE)
    fade = RATE // 50
    pcm = [round(8000 * math.sin(2 * math.pi * f * i / RATE) * min(1, i / fade, (n - i) / fade))
           for i in range(n)]
    write_alaw_wav(pcm, out)


def check_voices(cfg, langs, genders, key):
    """Resolves every voice ID over the free endpoints; returns the problems."""
    own = {v["voice_id"]: v["name"] for v in json.loads(request("/voices", key))["voices"]}
    problems = []
    for lang in langs:
        for g in genders:
            vid = cfg["languages"][lang][g]["voice"]
            if vid in own:
                continue
            shared = json.loads(request("/shared-voices?" + urllib.parse.urlencode(
                {"search": vid, "page_size": 10}), key))
            if not any(v.get("voice_id") == vid for v in shared.get("voices", [])):
                problems.append(f"{lang}/{g}: voice {vid} not found in the library")
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--langs", help="space-separated language tags (default: all of the config)")
    ap.add_argument("--genders", help="female and/or male (default: both)")
    ap.add_argument("--force", action="store_true", help="speak every clip again")
    ap.add_argument("--dry-run", action="store_true", help="list what would be generated, no paid request")
    ap.add_argument("--placeholder", action="store_true", help="write synthetic tones, no API")
    a = ap.parse_args()

    cfg = config()
    model = cfg["model"]
    all_langs = list(cfg["languages"])
    langs = a.langs.split() if a.langs else all_langs
    unknown = set(langs) - set(all_langs)
    if unknown:
        sys.exit(f"unknown language(s): {' '.join(sorted(unknown))}")
    genders = a.genders.split() if a.genders else list(GENDERS)
    if set(genders) - set(GENDERS):
        sys.exit("--genders: female and/or male")

    if not a.dry_run and not shutil.which("ffmpeg"):
        sys.exit("ffmpeg needed (e.g. sudo apt install ffmpeg)")

    if a.placeholder:
        for lang in langs:
            for g in genders:
                d = os.path.join(OUT, lang, g)
                os.makedirs(d, exist_ok=True)
                for digit in range(10):
                    placeholder_clip(digit, g, os.path.join(d, f"{digit}.wav"))
                write_voice_json(d, {"placeholder": True})
        print(f"wrote {10 * len(langs) * len(genders)} placeholder clips to {os.path.relpath(OUT, MODULE)}"
              " — never commit them")
        return

    key = api_key()
    if not key and not a.dry_run:
        sys.exit("no API key: set ELEVENLABS_API_KEY or elevenlabs.apiKey in ~/.gradle/gradle.properties")

    if a.dry_run:
        print(f"model: {model}")
        if key:
            problems = check_voices(cfg, langs, genders, key)
            print("voices: all found in the ElevenLabs library" if not problems else "\n".join(problems))
        else:
            print("voices: not checked (no API key)")

    made = kept = chars = 0
    for lang in langs:
        c = cfg["languages"][lang]
        for g in genders:
            voice = c[g]
            d = os.path.join(OUT, lang, g)
            rel = os.path.relpath(d, MODULE)
            was = recorded(d)
            same_voice = not was.get("placeholder") and (was.get("voice_id"), was.get("model")) == (voice["voice"], model)
            words = was.get("words", []) if same_voice else []
            todo = []
            for digit, word in enumerate(c["digits"]):
                text = spoken_text(lang, word)
                done = (not a.force and digit < len(words) and words[digit] == text
                        and os.path.exists(os.path.join(d, f"{digit}.wav")))
                if done:
                    kept += 1
                else:
                    todo.append((digit, text))
            if a.dry_run:
                print(f"{lang:8} {g:6} {voice['name']} ({voice['voice']}), language_code={c['elevenlabs']}")
                for digit, text in todo:
                    print(f"    {rel}/{digit}.wav  {text}  ({len(text)} chars)")
            made += len(todo)
            chars += sum(len(t) for _, t in todo)
            if a.dry_run or not todo:
                continue

            os.makedirs(d, exist_ok=True)
            recorded_words = list(words) + [None] * (10 - len(words))
            for digit, text in todo:
                print(f"{lang}/{g}: {digit}: {text}", flush=True)
                audio = request(f"/text-to-speech/{voice['voice']}?output_format=mp3_44100_128", key,
                                {"text": text, "model_id": model, "language_code": c["elevenlabs"]})
                if len(audio) < 1600:
                    sys.exit(f"{lang}/{g}/{digit}: suspiciously short audio ({len(audio)} bytes)")
                mp3_to_clip(audio, os.path.join(d, f"{digit}.wav"))
                recorded_words[digit] = text
                # After every clip: an interrupted run resumes with the rest.
                write_voice_json(d, {"name": voice["name"], "voice_id": voice["voice"], "model": model,
                                     "language_code": c["elevenlabs"], "words": recorded_words})

    verb = "would generate" if a.dry_run else "generated"
    print(f"{verb} {made} clips ({chars} characters, about {chars} credits with {model}), unchanged {kept}")


if __name__ == "__main__":
    main()
