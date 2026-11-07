# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Archive originals; generate mono PCM16/16000 WAVs using Python's standard library.
64-tap Blackman-windowed sinc resampling, 7.2 kHz antialias cutoff. No ffmpeg needed.
"""
import array
import hashlib
import json
import math
from pathlib import Path
import shutil
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
SOURCES = {"fah.wav": "fahhhhhhhhhhhhhh.wav", "nope.wav": "nope-meme-sound-effect.wav",
           "approved.wav": "approved-user-1548ba6caa33.wav"}

def convert(source, target):
    with wave.open(str(source), "rb") as w:
        channels, width, rate, frames = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        if w.getcomptype() != "NONE" or width != 2 or channels not in (1, 2):
            raise ValueError(f"Unsupported original: {source.name}")
        pcm = array.array("h", w.readframes(frames))
    if sys.byteorder != "little": pcm.byteswap()
    mono = [sum(pcm[i:i+channels]) / channels for i in range(0, len(pcm), channels)]
    phases, output = {}, array.array("h")
    count, cutoff = round(frames * 16000 / rate), min(rate, 16000) * .45 / rate
    for i in range(count):
        base, phase = divmod(i * rate, 16000)
        if phase not in phases:
            frac, coeff = phase / 16000, []
            for tap in range(-31, 33):
                distance = tap - frac
                window = (0.42 + .5 * math.cos(math.pi * distance / 32) +
                          .08 * math.cos(2 * math.pi * distance / 32)) if abs(distance) < 32 else 0
                x = 2 * cutoff * distance
                coeff.append(2 * cutoff * (math.sin(math.pi*x)/(math.pi*x) if x else 1) * window)
            phases[phase] = [v/sum(coeff) for v in coeff]
        sample = sum(c * mono[min(frames-1, max(0, base+tap))]
                     for tap, c in zip(range(-31, 33), phases[phase]))
        output.append(max(-32768, min(32767, round(sample))))
    if sys.byteorder != "little": output.byteswap()
    temporary = target.with_suffix(".tmp")
    with wave.open(str(temporary), "wb") as w:
        w.setparams((1, 2, 16000, 0, "NONE", "not compressed")); w.writeframes(output.tobytes())
    temporary.replace(target)
    return {"source": source.name, "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
            "original_channels": channels, "original_rate": rate, "original_frames": frames,
            "output_frames": count, "output_bytes": target.stat().st_size,
            "output_sha256": hashlib.sha256(target.read_bytes()).hexdigest()}

def main():
    archive, data = ROOT / "audio-originals", ROOT / "data/audio"
    archive.mkdir(exist_ok=True); data.mkdir(parents=True, exist_ok=True)
    report = {}
    for target, name in SOURCES.items():
        original, saved = data / name, archive / name
        if original.exists():
            if saved.exists() and saved.read_bytes() != original.read_bytes():
                raise RuntimeError(f"Archive differs; refusing to overwrite {saved}")
            if not saved.exists(): shutil.copy2(original, saved)
            if saved.read_bytes() != original.read_bytes(): raise RuntimeError("Archive verification failed")
        if not saved.exists(): raise FileNotFoundError(f"Missing original: {original} or {saved}")
        report[target] = convert(saved, data / target)
        print(target, report[target]["output_bytes"], "bytes,", report[target]["output_frames"]/16000, "seconds")
    (archive / "conversion.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    # Verified original copies are kept outside the uploaded filesystem.
    for name in SOURCES.values():
        original = data / name
        if original.exists(): original.unlink()
    print("Original WAVs preserved in audio-originals/. Converted with Python windowed-sinc to mono PCM16/16000.")

if __name__ == "__main__": main()
