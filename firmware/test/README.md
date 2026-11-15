# Retained verification

- `node test/restored-roles-dashboard.cjs`: current dashboard script against mock API/DOM, without reading private credentials.
- `authorization-machine.cpp`: native C++ role separation, stale insertions, deadlines, wrong-role waiting and fault cancellation.
- `audio-wav.cpp`: native C++ WAV chunk/bounds/format tests using current audio assets.
- `speaker-policy.cpp`: compile-time event-priority assertions.
- `audio-conversion.py`: hashes/formats and conversion checks for retained original/output WAVs.
- `audio-iram.py`: inspect the built dashboard ELF for cache-safe PWM ISR helpers.
- `registry-stack.py`: inspect compiled dashboard stack frames after the dashboard build.

Run Python checks with your PlatformIO Python, for example:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" test/audio-conversion.py
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" test/audio-iram.py
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" test/registry-stack.py
```

Native C++ tests need a host C++14 compiler and `include/` on its include path; run them from the firmware directory so audio paths resolve. These are host checks, not additional PlatformIO firmware entry points. They are never linked into `tps2116`. Build/file-isolation and the documented physical TPS measurements verify different things; a successful firmware build alone does not verify TPS switching.
