#!/usr/bin/env python3
"""Serial console for the thermostat from macOS/Linux, safe and scriptable.

Mirrors scripts/monitor.ps1: RTS is held deasserted before the port opens.
On the C6's native USB-Serial-JTAG, DTR/RTS drive RESET and GPIO9/boot, and a
monitor that asserts RTS drops the RUNNING firmware into the ROM bootloader,
where the MOD-IO2's relays stay latched closed. Output still flows with both
lines low (the firmware detects the host from USB SOF, not DTR).

Needs pyserial on the host (pip install pyserial); nothing else.

  scripts/console.py                         follow output until Ctrl-C
  scripts/console.py status sensors          send commands, print ~5 s of replies
  scripts/console.py -s 20 --match 'FAIL|PASS'   bounded capture, filtered
  scripts/console.py "net set wifi_ssid My Network"   quote commands with spaces
"""
import argparse
import re
import sys
import time

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    sys.exit("pyserial is required: pip install pyserial")

ESPRESSIF_VID = 0x303A


def find_port():
    for p in list_ports.comports():
        if p.vid == ESPRESSIF_VID:
            return p.device
    sys.exit("No Espressif USB serial device found. Pass --port explicitly.")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("commands", nargs="*", help="console commands to send, in order")
    ap.add_argument("-p", "--port", help="serial port (default: auto-detect VID 303A)")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    ap.add_argument("-s", "--seconds", type=float, default=None,
                    help="capture time (default: 5 with commands, else until Ctrl-C)")
    ap.add_argument("-m", "--match", help="only print lines matching this regex")
    args = ap.parse_args()

    seconds = args.seconds if args.seconds is not None else (5 if args.commands else 0)
    pattern = re.compile(args.match) if args.match else None

    ser = serial.Serial()
    ser.port = args.port or find_port()
    ser.baudrate = args.baud
    ser.timeout = 0.5
    ser.rts = False  # set BEFORE open: never assert the reset line
    ser.dtr = False
    ser.open()
    print(f"Connected to {ser.port} at {args.baud} (RTS deasserted).", file=sys.stderr)

    for cmd in args.commands:
        ser.write((cmd + "\n").encode())
        time.sleep(0.3)  # let one reply finish before the next command

    start = time.monotonic()
    buf = b""
    try:
        while seconds <= 0 or time.monotonic() - start < seconds:
            buf += ser.read(512)
            *lines, buf = buf.split(b"\n")
            for raw in lines:
                line = raw.decode(errors="replace").rstrip()
                if pattern and not pattern.search(line):
                    continue
                print(line, flush=True)
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()


if __name__ == "__main__":
    main()
