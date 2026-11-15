"""Explicit COM14 GPIO-only bench test; writes logs, leaves limiter OFF.

Requires switch USB-C/data physically disconnected and the documented small
load/power wiring. This does not verify USB traffic, isolation or protection.
Use the PlatformIO Python (pyserial installed). No execution without --execute.
"""
import argparse
import json
from pathlib import Path
import re
import time
import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--execute", action="store_true")
    parser.add_argument("--port", default="COM14")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--log", default=".pio/manual-route-serial.log")
    parser.add_argument("--result", default=".pio/manual-route-results.json")
    args = parser.parse_args()
    if not args.execute:
        parser.error("Use --execute only with the documented GPIO-only wiring")
    lines, checks = [], []
    start = time.monotonic()
    pending = b""
    stream = serial.Serial(port=None, baudrate=args.baud, timeout=0.02, write_timeout=1)
    stream.dtr = False
    stream.rts = False
    stream.port = args.port
    log_path = Path(args.log)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("w", encoding="utf-8") as logfile:
        def record(line):
            logfile.write(f"{time.monotonic()-start:8.3f}s {line}\n")
            logfile.flush()
            lines.append(line)

        def pump(seconds, predicate=None, since=0):
            nonlocal pending
            deadline = time.monotonic() + seconds
            while time.monotonic() < deadline:
                pending += stream.read(stream.in_waiting or 1)
                while b"\n" in pending:
                    raw, pending = pending.split(b"\n", 1)
                    record(raw.decode("utf-8", errors="replace").rstrip("\r"))
                if predicate and predicate(lines[since:]):
                    return True
            return predicate(lines[since:]) if predicate else True

        def command(text, seconds=0.35, predicate=None):
            before = len(lines)
            record("HOST TX: " + text)
            stream.write((text + "\n").encode("ascii"))
            stream.flush()
            if not pump(seconds, predicate, before):
                raise RuntimeError("Expected response not received for " + text)
            if predicate:
                pump(0.14)
            return lines[before:]

        def check(ok, label, evidence=None):
            checks.append({"test": label, "passed": bool(ok), "evidence": evidence or []})
            print(("PASS " if ok else "FAIL ") + label, flush=True)
            if not ok:
                raise RuntimeError(label)

        def has(text):
            return lambda rows: any(text in line for line in rows)

        def route(text, requested, oe, select=None, power="ON"):
            rows = command(text, 2, has("[route] Requested="))
            expected = f"Requested={requested} | OE41={oe}"
            if select is not None:
                expected += f" S40={select}"
            evidence = [line for line in rows if "[route] Requested=" in line]
            check(any(expected in line and f"limiter power requested={power}" in line for line in evidence), text + " readbacks", evidence)
            return rows

        result = {"port": args.port, "baud": args.baud, "checks": checks, "log": str(log_path)}
        try:
            stream.open()
            # Normal boot: GPIO0 is released, pulse EN through the existing RTS circuit.
            stream.rts = True
            time.sleep(0.12)
            stream.rts = False
            pump(3.0)
            command("voltage_stop")
            command("off", 2, has("[output sequence]"))
            rows = command("policy_test", 2, has("[policy_test]"))
            check(any("[policy_test] PASS 15/15" in line for line in rows), "isolated policy tests", rows)
            rows = route("route_host", "OFF", "HIGH", power="OFF")
            check(any("REJECTED" in line for line in rows), "route rejected while power OFF", rows)

            def power_on_and_qualify():
                command("voltage_start")
                before = len(lines)
                command("on", 2, has("[output] ON requested manually"))
                check(pump(12, has("[qualification] READY"), before), "fresh ten-sample qualification", lines[before:])
                pump(0.25)
                command("voltage_stop")
                route("route_status", "OFF", "HIGH")

            power_on_and_qualify()
            route("route_host", "HOST/PORT1", "LOW", "LOW")
            pump(0.8)
            route("route_status", "HOST/PORT1", "LOW", "LOW")
            route("route_off", "OFF", "HIGH", "LOW")
            route("route_pc", "PC/PORT2", "LOW", "HIGH")
            pump(0.8)
            route("route_status", "PC/PORT2", "LOW", "HIGH")
            route("route_off", "OFF", "HIGH", "HIGH")
            rows = command("off", 2, has("[output sequence]"))
            check(any("OE41_before_EN_LOW=HIGH" in line and "EN6_after=LOW" in line for line in rows), "OFF ordering/readbacks", rows)
            route("route_pc", "OFF", "HIGH", power="OFF")

            # Repeat power-on to verify no route restoration, then OFF from an active route.
            power_on_and_qualify()
            route("route_host", "HOST/PORT1", "LOW", "LOW")
            sent_at = time.monotonic()
            rows = command("off", 2, has("[output sequence]"))
            result["off_response_with_capture_drain_ms"] = round((time.monotonic()-sent_at)*1000, 2)
            check(any("OE41_before_EN_LOW=HIGH" in line and "OE41_after=HIGH EN6_after=LOW" in line for line in rows), "OFF from active HOST", rows)
            route("route_status", "OFF", "HIGH", power="OFF")
            command("usb_status", 2.0)
            result["complete"] = True
        except Exception as error:
            result["complete"] = False
            result["error"] = str(error)
            print("TEST STOPPED: " + str(error), flush=True)
        finally:
            if stream.is_open:
                try:
                    command("off", 0.6)
                    command("voltage_stop", 0.2)
                finally:
                    stream.close()
            values = [float(match.group(1)) for line in lines if (match := re.search(r"VIN-=([0-9.]+) V CNVR", line))]
            result["raw_voltage_min_max"] = [min(values), max(values)] if values else None
            powered = [float(match.group(1)) for line in lines
                       if "phase=POWER OFF" not in line and "phase=" in line
                       and (match := re.search(r"VIN-=([0-9.]+) V CNVR", line))]
            result["powered_sample_min_max"] = [min(powered), max(powered)] if powered else None
            result["usb_evidence"] = [line for line in lines if any(word in line for word in ["ENUMERATION SUCCESS", "VID=", "MSC-ready=", "Raw REVISION=", "OSCOK observed", "[USB log overflow]", "[USB logs]"])]
            Path(args.result).write_text(json.dumps(result, indent=2), encoding="utf-8")
            print(json.dumps({key: value for key, value in result.items() if key != "checks"}, indent=2), flush=True)
        return 0 if result.get("complete") else 1


if __name__ == "__main__":
    raise SystemExit(main())
