"""Check real Xtensa stack-frame sizes after the PlatformIO firmware build.

Registry loading once nested multi-KB automatic buffers and temporary registries
on the 8192-byte loopTask stack. Guard the compiled frames, not source spelling.
"""
from pathlib import Path
import re
import shutil
import subprocess

root=Path(__file__).resolve().parents[1]
tool=shutil.which("xtensa-esp32s3-elf-objdump")
if not tool:
    base=Path.home()/".platformio/packages/toolchain-xtensa-esp32s3/bin"
    tool=str(next((p for p in (base/"xtensa-esp32s3-elf-objdump.exe",base/"xtensa-esp32s3-elf-objdump") if p.exists()),base/"xtensa-esp32s3-elf-objdump.exe"))
obj=root/".pio/build/esp32-s3-devkitc-1/src/main.cpp.o"
output=subprocess.run([tool,"-d","-C",str(obj)],check=True,capture_output=True,text=True).stdout
frames={}
for symbol,size in re.findall(r"^[0-9a-fA-F]+ <([^\n]+)>:\s*\n[^\n]*\bentry\s+a1,\s*(0x[0-9a-fA-F]+|\d+)",output,re.M):
    frames[symbol.split("(",1)[0]]=int(size,0)
for name in ("saveRegistry","readRoleRegistry","loadRegistry","manageCard","setup"):
    assert name in frames,f"Missing compiled function: {name}; build the firmware first"
    assert frames[name]<=512,f"{name} uses {frames[name]} stack bytes, exceeds 512-byte frame budget"
    print(f"PASS: {name} compiled stack frame {frames[name]} bytes (budget 512)")
print("Hardware reboot/stack-headroom testing is still required; this checks application frames only.")
