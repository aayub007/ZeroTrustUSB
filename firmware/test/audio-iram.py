"""Audit linked PWM ISR helpers/literals after a PlatformIO build.

Pass an older ELF path to reproduce the flash-helper regression. This is a
static check of this driver's code and direct SDK call targets, not a physical
playback test or a proof of every SDK error-path's cache safety.
"""
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]

def audit(elf):
    tool=shutil.which("xtensa-esp32s3-elf-objdump")
    if not tool:
        base=Path.home()/".platformio/packages/toolchain-xtensa-esp32s3/bin"
        tool=str(next((p for p in (base/"xtensa-esp32s3-elf-objdump.exe",base/"xtensa-esp32s3-elf-objdump") if p.exists()),base/"xtensa-esp32s3-elf-objdump.exe"))
    def dump(*args):
        return subprocess.run([tool,*args,str(elf)],check=True,capture_output=True,text=True).stdout
    binary=elf.read_bytes()
    assert binary[:6]==b"\x7fELF\x01\x01","Expected little-endian ELF32"
    offset=struct.unpack_from("<I",binary,32)[0]
    size,count,namesIndex=struct.unpack_from("<HHH",binary,46)
    raw=[struct.unpack_from("<10I",binary,offset+i*size) for i in range(count)]
    names=binary[raw[namesIndex][4]:raw[namesIndex][4]+raw[namesIndex][5]]
    sections=[(names[r[0]:].split(b"\0",1)[0].decode(),r) for r in raw]
    def section(address):
        return next(((name,r) for name,r in sections if r[2]&2 and r[3]<=address<r[3]+r[5]),None)
    def cached(address):
        return 0x3c000000<=address<0x3e000000 or 0x42000000<=address<0x44000000
    symbols={}
    for line in dump("-t").splitlines():
        f=line.split()
        if len(f)>=5 and f[-3].startswith(".") and re.fullmatch(r"[0-9a-f]+",f[0]):
            symbols[f[-1]]=(int(f[0],16),f[-3],int(f[-2],16))
    assert "timer_group_isr" in symbols,"PWM timer ISR missing; build firmware first"
    targets=("timer_group_isr","ledc_set_left_duty_fast","ledc_set_right_duty_fast","rb_get_count","rb_get_free","rb_read_byte")
    checked=0
    for name in targets:
        if name not in symbols: continue # Optimizer may inline a helper.
        address,place,length=symbols[name]
        assert "iram" in place,f"{name} is in {place} at 0x{address:x}; ISR cannot call flash during LittleFS/NVS operations"
        assembly=dump("-d",f"--start-address={address}",f"--stop-address={address+length}")
        for target in re.findall(r"\b(?:call0|call4|call8|call12|j)\s+([0-9a-f]+)\s",assembly):
            assert not cached(int(target,16)),f"{name} branches to cached flash 0x{target}"
        for literal in re.findall(r"\bl32r\s+a\d+,\s*([0-9a-f]+)",assembly):
            at=int(literal,16); entry=section(at)
            assert entry and ("iram" in entry[0] or "dram" in entry[0]),f"{name} reads cached/unmapped literal at 0x{at:x}"
            _,r=entry
            value=struct.unpack_from("<I",binary,r[4]+at-r[3])[0]
            assert not cached(value),f"{name} literal references cached code/data 0x{value:x}"
        checked+=1
    for name in ("g_pwm_audio_handle","g_ledc_left_duty_val","g_ledc_left_conf0_val","g_ledc_left_conf1_val","g_ledc_right_duty_val","g_ledc_right_conf0_val","g_ledc_right_conf1_val"):
        assert name in symbols and "dram" in symbols[name][1],f"{name} must be in internal DRAM"
    print(f"PASS: {checked} linked PWM ISR/helper functions, direct calls and literals are cache-safe; shared pointers are in DRAM")

if __name__=="__main__":
    try:
        audit(Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/".pio/build/esp32-s3-devkitc-1/firmware.elf")
    except AssertionError as error:
        print("FAIL:",error); raise SystemExit(1)
