# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Check actual archives/output and rejection of above-Nyquist content."""
import array
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import tempfile
import wave
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("prepare_audio",root/"scripts/prepare_audio.py")
converter=importlib.util.module_from_spec(spec); spec.loader.exec_module(converter)
report=json.loads((root/"audio-originals/conversion.json").read_text())
for name, entry in report.items():
    original=root/"audio-originals"/entry["source"]
    output=root/"data/audio"/name
    assert hashlib.sha256(original.read_bytes()).hexdigest()==entry["source_sha256"]
    assert hashlib.sha256(output.read_bytes()).hexdigest()==entry["output_sha256"]
    with wave.open(str(output),"rb") as w:
        assert (w.getnchannels(),w.getframerate(),w.getsampwidth(),w.getcomptype())==(1,16000,2,"NONE")
        assert abs(w.getnframes()/16000-entry["original_frames"]/entry["original_rate"])<=1/16000
with tempfile.TemporaryDirectory() as directory:
    base=Path(directory); levels=[]
    for frequency in (1000,12000):
        source,target=base/"input.wav",base/"output.wav"
        data=array.array("h",(round(12000*math.sin(2*math.pi*frequency*i/44100)) for i in range(44100)))
        with wave.open(str(source),"wb") as w:
            w.setparams((1,2,44100,0,"NONE","not compressed")); w.writeframes(data.tobytes())
        converter.convert(source,target)
        with wave.open(str(target),"rb") as w: samples=array.array("h",w.readframes(w.getnframes()))
        levels.append(math.sqrt(sum(x*x for x in samples[100:-100])/len(samples[100:-100])))
    rejection=20*math.log10(levels[1]/levels[0]); assert rejection < -45, rejection
print(f"PASS: archived hashes, mono PCM16/16000 outputs, duration; 12 kHz alias rejection {rejection:.1f} dB")
