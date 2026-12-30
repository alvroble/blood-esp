#!/usr/bin/env python3
"""Prueba blood-net por wifi en una ESP32-S3: probar_wifi.py PUERTO REGISTRO

Pide aquí el nombre y la contraseña de la red y se los manda a la placa por el USB. No los
guarda ni los enseña: en el registro salen tapados, igual que la dirección MAC.
Necesita pyserial.
"""
import getpass
import os
import re
import socket
import subprocess
import sys
import time

import serial

MAC = re.compile(r"\b[0-9a-fA-F]{2}(?::[0-9a-fA-F]{2}){5}\b")
DEAD = re.compile(r"Guru Meditation|Backtrace|abort\(\)|panic|Stack canary|stack overflow", re.I)


class Board:
    def __init__(self, name):
        self.name, self.text, self.hide = name, "", []
        self.port = serial.Serial()
        self.port.port, self.port.baudrate, self.port.timeout = name, 115200, 0.1
        self.port.write_timeout = 5
        self.port.dtr = self.port.rts = False
        self.port.open()

    def restart(self):
        self.port.rts = True
        time.sleep(0.2)
        self.port.reset_input_buffer()
        self.port.rts = False

    def pump(self):
        try:
            self.text += self.port.read(4096).decode(errors="replace").replace("\r", "")
        except serial.SerialException:  # the USB may leave for a moment as the chip restarts
            self.port.close()
            time.sleep(0.3)
            try:
                self.port.open()
            except serial.SerialException:
                pass

    def wait(self, pattern, seconds, start):
        """The first match after `start`, or None."""
        end = time.time() + seconds
        while time.time() < end:
            self.pump()
            found = re.search(pattern, self.text[start:])
            if found:
                return found
        return None

    def send(self, line):
        """Types a line and returns where its answer starts. In pieces, for the board's small buffer."""
        start, data = len(self.text), line.encode() + b"\r"
        for i in range(0, len(data), 16):
            self.port.write(data[i:i + 16])
            time.sleep(0.03)
        return start

    def ask(self, line, pattern, seconds):
        return self.wait(pattern, seconds, self.send(line))

    def clean(self):
        text = self.text
        for secret in sorted(filter(None, self.hide), key=len, reverse=True):
            text = text.replace(secret, "<tapado>")
        text = re.sub(r"(?:pass_)?len=\d+", "len=<tapado>", text)
        return MAC.sub("<mac>", text)


def udp_echo(ip, rounds=20):
    good, times = 0, []
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(2)
        for i in range(rounds):
            data = os.urandom(32 + i * 40)
            began = time.time()
            s.sendto(data, (ip, 7000))
            try:
                if s.recvfrom(2048)[0] == data:
                    good += 1
                    times.append((time.time() - began) * 1000)
            except socket.timeout:
                pass
    middle = sorted(times)[len(times) // 2] if times else 0
    return good >= rounds - 1, f"{good} de {rounds} iguales, {middle:.1f} ms"


def tcp_echo(ip, size=2000):
    data, back = os.urandom(size), b""
    with socket.create_connection((ip, 7001), 5) as s:
        s.settimeout(5)
        for i in range(0, size, 500):  # the board echoes through a 2 KB buffer
            s.sendall(data[i:i + 500])
            want = min(i + 500, size)
            while len(back) < want:
                part = s.recv(2048)
                if not part:
                    return False, f"cortada tras {len(back)} de {size} bytes"
                back += part
    time.sleep(1)  # let the board listen again
    return back == data, f"{len(back)} de {size} bytes" + ("" if back == data else ", DISTINTOS")


def ping(ip):
    out = subprocess.run(["ping", "-c", "10", "-i", "0.3", ip], capture_output=True, text=True, timeout=40).stdout
    got = re.search(r"(\d+)(?: packets)? received", out)
    mean = re.search(r"= [\d.]+/([\d.]+)/", out)
    count = int(got.group(1)) if got else 0
    return count >= 9, f"{count} de 10" + (f", {mean.group(1)} ms" if mean else "")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    ssid = input("Nombre de la red wifi (2,4 GHz): ").strip()
    if not ssid or " " in ssid or not ssid.isascii() or len(ssid) > 32:
        sys.exit("El ejemplo solo admite nombres sin espacios ni acentos, de hasta 32 letras.")
    password = getpass.getpass("Contraseña (no se ve al escribir): ")
    if password != password.strip() or not password.isascii() or len(password) > 64:
        sys.exit("El ejemplo no admite acentos en la contraseña, ni espacios al principio o al final.")

    results = []

    def note(name, ok, detail=""):
        line = f"{'OK   ' if ok else 'FALLA'} {name}" + (f": {detail}" if detail else "")
        results.append(line)
        print(line, flush=True)
        return ok

    def attempt(name, work, *args):
        try:
            return note(name, *work(*args))
        except Exception as e:
            return note(name, False, f"{type(e).__name__}: {e}")

    board = Board(sys.argv[1])
    board.hide = [ssid, password]
    try:
        board.restart()
        if note("arranque", bool(board.wait(r"BLOOD_NET_ESP32S3_WIFI_READY.*\n", 20, 0))):
            time.sleep(1)
            start = board.send(f"wifi {ssid} {password}".strip())
            linked = note("conexión a la red", bool(board.wait(r"WIFI_LINK up", 40, start)))
            lease = board.wait(r"WIFI_DHCP ip=([\d.]+)/(\d+) .*\n", 30, start) if linked else None
            if linked:
                note("dirección por DHCP", bool(lease), "" if lease else "sin respuesta")
            if lease:
                ip = lease.group(1)
                found = board.ask("dns example.com", r"WIFI_DNS (ip=[\d.]+ ttl=\d+|no A records|failed)\n", 20)
                note("DNS", bool(found) and found.group(1).startswith("ip="), found.group(1) if found else "sin respuesta")
                start = board.send("http example.com")
                done = board.wait(r"HTTP_DONE bytes=(\d+)|HTTP timeout|HTTP error.*|HTTP connection refused/reset", 40, start)
                status = re.search(r"HTTP/1\.[01] \d+[^\n]*", board.text[start:])
                note("página de internet", bool(done and done.group(1) and status),
                     f"{status.group(0) if status else 'sin respuesta'}, {done.group(0) if done else 'sin final'}")
                attempt("ping desde el Mac", ping, ip)
                attempt("eco UDP desde el Mac", udp_echo, ip)
                for i in range(3):
                    attempt(f"eco TCP {i + 1} desde el Mac", tcp_echo, ip)
                state = board.ask("status", r"STATUS mac=\S+ (link=.*)\n", 10)
                note("estado final", bool(state) and "link=up" in state.group(1), state.group(1) if state else "sin respuesta")
            else:
                why = re.findall(r"disconnected \(reason=(\d+)\)", board.text)
                if why:
                    print("Motivos de desconexión del wifi:", " ".join(why[-5:]))
    finally:
        # Restart the board, so it forgets the network
        try:
            board.pump()
            board.restart()
            board.port.close()
        except (serial.SerialException, OSError):
            pass
        note("sin errores graves en la placa", not DEAD.search(board.text))
        good = len(results) == 12 and all(r.startswith("OK") for r in results)
        last = "WIFI OK" if good else "WIFI FALLA"
        print(last)
        with open(sys.argv[2], "w") as out:
            out.write("\n".join(results) + f"\n{last}\n\n--- placa ---\n" + board.clean())
        print("Registro sin tu red ni tu contraseña:", sys.argv[2])
    sys.exit(0 if good else 1)


main()
