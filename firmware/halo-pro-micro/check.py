#!/usr/bin/env python3
"""Checks a flashed Pro Micro over USB (Linux, standard library only).

Usage: python3 check.py [/dev/ttyACM0] [--show LEDS]

Asks for the status line and tests both protocol versions. --show also sends a rainbow to a strip of LEDS LEDs for
10 s; that needs the strip powered from its own supply.
"""
import colorsys
import glob
import os
import select
import sys
import termios
import time
import tty


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07 if crc & 0x80 else crc << 1) & 0xFF
    return crc


def v2(*payload):
    body = bytes([len(payload) + 1, 2, *payload])
    return b"\xa5\x5a" + body + crc16(body).to_bytes(2, "big")


def v1(brightness, leds, colors):
    payload = [1, brightness, leds, len(colors)] + [c for rgb in colors for c in rgb]
    body = bytes([len(payload), *payload])
    return b"\xa5\x5a" + body + bytes([crc8(body)])


def status(fd):
    os.write(fd, v2(3))
    text, end = b"", time.time() + 2
    while time.time() < end and not text.endswith(b"\n"):
        if select.select([fd], [], [], 0.1)[0]:
            text += os.read(fd, 256)
    words = text.decode(errors="replace").split()
    if words[:2] != ["halo", "firmware"]:
        sys.exit(f"FAIL: no status reply (got {text!r}). Is the new firmware flashed?")
    print("  ", " ".join(words))
    return {k: int(v) for k, v in zip(words[1::2], words[2::2])}


def main():
    args = sys.argv[1:]
    show = 0
    if "--show" in args:
        at = args.index("--show")
        show = int(args[at + 1])
        del args[at:at + 2]
    ports = args or sorted(glob.glob("/dev/ttyACM*"))
    if len(ports) != 1:
        sys.exit(f"FAIL: expected one Pro Micro, found {ports or 'none'}. Pass the port as an argument.")
    fd = os.open(ports[0], os.O_RDWR | os.O_NOCTTY)
    tty.setraw(fd)
    attrs = termios.tcgetattr(fd)
    attrs[4] = attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    time.sleep(0.3)
    termios.tcflush(fd, termios.TCIFLUSH)

    print(f"Pro Micro on {ports[0]}")
    before = status(fd)
    leds = show or before["leds"]
    os.write(fd, v1(0, leds, [(255, 0, 0)] * 16))
    time.sleep(0.1)
    os.write(fd, v2(1, 0, leds, 1, 1, 4, 40, 255, 0, 0))
    time.sleep(0.1)
    broken = bytearray(v2(1, 255, leds, 1, 1, 4, 40, 255, 255, 255))
    broken[-1] ^= 1
    os.write(fd, broken)
    time.sleep(0.3)
    after = status(fd)
    if after["frames"] - before["frames"] != 2:
        sys.exit("FAIL: expected both test frames to arrive")
    if after["errors"] - before["errors"] != 1:
        sys.exit("FAIL: the broken frame was not rejected")
    print(f"OK: firmware {after['firmware']}, both protocol versions work, broken frames are rejected")

    count = min(leds, 60)
    end = time.time() + (10 if show else 0)
    while time.time() < end:
        rgb = [int(255 * c) for i in range(count) for c in colorsys.hsv_to_rgb((i / count + time.time() / 5) % 1, 1, 1)]
        os.write(fd, v2(1, 60, leds, count, 1, 4, 40, *rgb))
        time.sleep(0.066)
    os.close(fd)


if __name__ == "__main__":
    main()
