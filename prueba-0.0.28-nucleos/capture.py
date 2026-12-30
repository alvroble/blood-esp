#!/usr/bin/env python3
"""Restarts a board and saves what the benchmark prints: capture.py PORT OUT.log [BOOTS]

Needs pyserial. Exits with 1 unless every boot ends in BENCH OK.
"""
import sys
import time

import serial

TIMEOUT = 120


def boot(name):
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = name, 115200, 0.2
    port.dtr = port.rts = False
    port.open()
    port.rts = True  # EN low
    time.sleep(0.2)
    port.reset_input_buffer()
    port.rts = False
    text, end = b"", time.time() + TIMEOUT
    while time.time() < end:
        try:
            text += port.read(4096)
        except serial.SerialException:  # USB-Serial-JTAG may leave for a moment as the chip restarts
            port.close()
            time.sleep(0.3)
            try:
                port.open()
            except serial.SerialException:
                continue
        if b"BENCH OK" in text or b"BENCH FAILED" in text or b"Guru Meditation" in text:
            time.sleep(0.3)
            text += port.read(4096)
            break
    port.close()
    return text.decode(errors="replace").replace("\r", "")


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    good = True
    with open(sys.argv[2], "w") as out:
        for i in range(int(sys.argv[3]) if len(sys.argv) == 4 else 3):
            text = boot(sys.argv[1])
            out.write(text)
            ok = "BENCH OK,0" in text and "BENCH,1," in text
            good &= ok
            print(f"boot {i + 1}: {'ok' if ok else 'FAILED'}")
    sys.exit(0 if good else 1)


main()
