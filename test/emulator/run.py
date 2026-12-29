#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TniveLab
# SPDX-License-Identifier: MIT
"""Runs the component on an emulated board (QEMU), against a stand-in for the server on this computer.

    python run.py esp32        or esp32c3. The emulator of the ESP32-S3 stops by itself ("Bad ram pointer")

Needs an ESP-IDF terminal with the emulator: python $IDF_PATH/tools/idf_tools.py install qemu-xtensa qemu-riscv32
"""
import json
import os
import shutil
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

HERE = Path(__file__).resolve().parent
BUILD = HERE / "build"
FLASH = BUILD / "board_flash.bin"
EFUSE = BUILD / "board_efuse.bin"
CHIP = sys.argv[1]
VERSIONS = {"1.0.0": "GOOD", "1.1.0": "GOOD", "1.2.0": "CRASHES", "1.3.0": "LOST", "1.4.0": "UNFIT", "1.5.0": "GOOD"}

images = {}          # version: the .bin file
asked = []           # what the board said at each check
offer = None         # the version that the server has for the board
refuse = None        # an HTTP status: the server answers with nothing but that
halfway = None       # an Event: the server stops in the middle of the file, and tells it here
forward = 0          # so many times the server answers with another address. With a page of text, as most servers do
quiet = None         # "first" or "middle": from that byte on the server sends nothing, and keeps the connection open


def digest(version):
    return images[version][-32:].hex()   # ESP-IDF appends the SHA-256 of the image


class Server(BaseHTTPRequestHandler):
    def do_GET(self):
        said = {name: value[0] for name, value in parse_qs(urlsplit(self.path).query).items()}
        hops = int(said.get("hops", 0))
        if hops < forward:
            page = b"<html>" + b"This page has moved. " * 40 + b"</html>"
            self.send_response(302)
            self.send_header("Location", f"http://{self.headers['Host']}{self.path.split('&hops=')[0]}&hops={hops + 1}")
            self.send_header("Content-Length", str(len(page)))
            self.wfile.write(b"".join(self._headers_buffer) + b"\r\n" + page)   # in one piece, headers and page
            self._headers_buffer = []
            return
        said["sha"] = self.headers.get("x-ESP32-sketch-sha256", "")
        asked.append(said)
        if refuse:
            self.send_error(refuse)
            return
        reason = ("no_release" if offer is None else "current" if said["sha"] == digest(offer)
                  else "stuck" if said.get("bad") == digest(offer) else None)
        if reason:
            self.send_response(304)
            self.send_header("x-update-status", reason)
            self.end_headers()
            return
        data = images[offer]
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if quiet:
            self.wfile.write(data[:len(data) // 2] if quiet == "middle" else b"")
            self.wfile.flush()
            time.sleep(200)
            return
        if halfway:
            self.wfile.write(data[:len(data) // 2])
            self.wfile.flush()
            time.sleep(3)   # until the board has written it
            halfway.set()
            time.sleep(30)
            return
        self.wfile.write(data)

    def log_message(self, *args):
        pass


class Board:
    """Its flash is a file. So it is still there when the power comes back."""

    def __init__(self, version):
        flash = bytearray(b"\xff" * (4 << 20))
        for offset, name in json.loads((BUILD / "flasher_args.json").read_text())["flash_files"].items():
            data = images[version] if name == "emulator.bin" else (BUILD / name).read_bytes()
            flash[int(offset, 16):int(offset, 16) + len(data)] = data
        FLASH.write_bytes(flash)
        machine, fuses = emulated_chip()
        self.command = [
            "qemu-system-riscv32" if CHIP == "esp32c3" else "qemu-system-xtensa", *machine,
            "-drive", f"file={FLASH},if=mtd,format=raw",
            "-global", f"driver=timer.{CHIP}.timg,property=wdt_disable,value=true",
            "-nic", "user,model=open_eth", "-nographic", "-serial", "mon:stdio", "-no-reboot",
        ]
        if fuses:
            EFUSE.write_bytes(fuses)
            self.command += ["-drive", f"file={EFUSE},if=none,format=raw,id=efuse",
                             "-global", f"driver=nvram.{CHIP}.efuse,property=drive,value=efuse"]
        self.lines, self.seen, self.power, self.process, self.thread = [], 0, False, None, None

    def on(self):
        self.power = True
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def off(self):
        self.power = False
        while self.thread.is_alive():
            if self.process:
                self.process.kill()
            self.thread.join(0.2)
        self.seen = len(self.lines)

    def _run(self):
        """A restart ends the emulator (-no-reboot), and a new one takes over. Without that its timers and its network
        card would go on through the restart, which those of a real chip do not."""
        while self.power:
            self.process = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                            stderr=subprocess.STDOUT)
            for raw in self.process.stdout:
                line = raw.decode("utf-8", "replace").rstrip()
                print("   |", line, flush=True)
                self.lines.append(line)
            self.process.wait()
            time.sleep(0.2)

    def wait(self, text, seconds):
        """Waits until the board prints this. Looks only at lines that came after the last one it waited for."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            while self.seen < len(self.lines):
                self.seen += 1
                if text in self.lines[self.seen - 1]:
                    return
            time.sleep(0.1)
        raise SystemExit(f"FAILED: the board did not print '{text}' within {seconds} s")


def emulated_chip():
    """What ESP-IDF uses for its own command, idf.py qemu: the machine, and the fuses with the chip revision."""
    sys.path.insert(0, os.path.join(os.environ["IDF_PATH"], "tools"))
    try:
        from idf_py_actions.qemu_ext import QEMU_TARGETS
    except ImportError:   # before 5.3
        return ["-M", CHIP, "-m", "4M"], None
    return QEMU_TARGETS[CHIP].qemu_args.split(), QEMU_TARGETS[CHIP].default_efuse


def idf(*arguments):
    done = subprocess.run(["idf.py", *arguments], cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if done.returncode:
        raise SystemExit(done.stdout[-6000:])


def expect(what, right):
    print(("ok      " if right else "FAILED  ") + what, flush=True)
    if not right:
        raise SystemExit(f"FAILED: {what}. The board said: {asked[-1] if asked else 'nothing'}")


def step(title):
    print(f"\n== {title}", flush=True)


def fails(board, version, how):
    """Offers a version with a fault to a board that runs 1.1.0, and expects 1.1.0 to be back in the end."""
    global offer
    offer = version
    board.off()
    board.on()
    board.wait("BOOT 1.1.0", 60)
    board.wait(f"BOOT {version}", 180)
    if how:
        board.wait(how, 150)
    board.wait("BOOT 1.1.0", 60)
    board.wait("no update for this board: stuck", 60)
    expect(f"{version} is gone, 1.1.0 is back", asked[-1]["ver"] == "1.1.0" and asked[-1]["sha"] == digest("1.1.0"))
    expect("the board names the version that failed", asked[-1].get("bad") == digest(version))


def main():
    global forward, halfway, offer, quiet, refuse
    shutil.rmtree(BUILD, ignore_errors=True)
    (HERE / "sdkconfig").unlink(missing_ok=True)
    for version, kind in VERSIONS.items():
        idf(f"-DIDF_TARGET={CHIP}", f"-DTEST_VERSION={version}", f"-DTEST_KIND={kind}", "build")
        images[version] = (BUILD / "emulator.bin").read_bytes()
        print("built", version, kind, len(images[version]), "bytes", flush=True)
    server = ThreadingHTTPServer(("0.0.0.0", 8070), Server)
    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()
    board = Board("1.0.0")

    step("A server that does not know the key, and one with a fault")
    refuse = 404
    board.on()
    board.wait("BOOT 1.0.0", 60)
    board.wait("the server does not know this device key", 60)
    refuse = 500
    board.off()
    board.on()
    board.wait("HTTP status 500", 60)
    step("An address that forwards without end")
    refuse, forward = None, 99
    board.off()
    board.on()
    board.wait("check failed: ESP_ERR_HTTP_MAX_REDIRECT", 60)
    forward = 0

    step("The first check, with nothing new on the server")
    refuse = None
    board.off()
    board.on()
    board.wait("checked in, nothing new", 60)
    expect("nothing is installed", not any("BEFORE INSTALLATION" in line for line in board.lines))
    said = asked[-1]
    expect("the board says which version and which file it runs", said["ver"] == "1.0.0" and said["sha"] == digest("1.0.0"))
    expect("and how it is doing", int(said["heap"]) >= int(said["low"]) > 0 and int(said["reset"]) > 0 and "rssi" not in said)

    step("The server goes quiet: before the first byte, then in the middle of the file")
    offer, quiet = "1.1.0", "first"
    board.off()
    board.on()
    for where in ("first", "middle"):
        quiet = where
        board.wait("BEFORE INSTALLATION", 90)
        board.wait("INSTALLATION FAILED", 120)
        board.wait("the new version could not be installed: ESP_ERR_TIMEOUT", 5)
    expect("the board runs on, and it asked again by itself", asked[-1]["ver"] == "1.0.0" and int(asked[-1]["up"]) > 60)
    quiet = None

    step("The power goes in the middle of a download")
    offer, halfway = "1.1.0", threading.Event()
    board.off()
    board.on()
    board.wait("installing a new version", 60)
    expect("half of the file is there", halfway.wait(120))
    halfway = None
    board.off()
    board.on()
    board.wait("BOOT 1.0.0", 60)

    step("An update")
    board.wait("BEFORE INSTALLATION", 60)
    board.wait("BOOT 1.1.0", 180)
    board.wait("this version reached the server, keeping it", 60)
    expect("the server hears of the new version", asked[-1]["ver"] == "1.1.0" and asked[-1]["sha"] == digest("1.1.0"))

    step("A version that crashes")
    fails(board, "1.2.0", "abort() was called")
    step("A version that does not reach the server")
    fails(board, "1.3.0", "did not pass its trial")
    step("A version that never passes its own test")
    fails(board, "1.4.0", "did not pass its trial")

    step("After all that, a good version still goes in, also from an address that forwards twice")
    offer, forward = "1.5.0", 2
    board.off()
    board.on()
    board.wait("BOOT 1.5.0", 180)
    board.wait("this version reached the server, keeping it", 60)
    board.off()
    board.on()
    board.wait("BOOT 1.5.0", 60)
    board.wait("checked in, nothing new", 60)
    expect("and stays", asked[-1]["sha"] == digest("1.5.0"))
    board.off()
    print(f"\nAll passed on {CHIP}")


main()
