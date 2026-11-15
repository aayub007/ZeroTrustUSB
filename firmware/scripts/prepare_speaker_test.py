"""Preserve originals; package only three mono PCM16/8kHz manual-test clips."""
from pathlib import Path
import audioop
import wave
from prepare_audio import convert

root = Path(__file__).resolve().parents[1]
dest = root / 'Test-Codes/Power-Path-Safe/speaker-data/audio'
dest.mkdir(parents=True, exist_ok=True)
for name in ('approved.wav', 'denied.wav', 'wrong_card_tamper.wav'):
    source = root / 'audio-originals' / name
    target = dest / name
    convert(source, target)  # Existing antialiased stereo -> mono 16 kHz converter.
    with wave.open(str(target), 'rb') as w:
        pcm = w.readframes(w.getnframes())
    pcm, _ = audioop.ratecv(pcm, 2, 1, 16000, 8000, None)
    with wave.open(str(target), 'wb') as w:
        w.setparams((1, 2, 8000, 0, 'NONE', 'not compressed'))
        w.writeframes(pcm)
    print(name, 'mono PCM16LE 8000 Hz', len(pcm)//2, 'samples')
