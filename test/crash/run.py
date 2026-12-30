"""run.py <chip> <build folder> <name>: lets an emulated board crash in every way there is in zoo.h, and keeps what it prints.

Kept in out/<name>: app.elf, <kind>.txt with the output, <kind>.ref with what the tools of the chip maker say about it."""
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import threading
import time

CHIP, BUILD, NAME = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3]
RISCV = CHIP == "esp32c3"
OUT = pathlib.Path("out") / NAME
OUT.mkdir(parents=True, exist_ok=True)
INO = next((x.name[:-4] for x in BUILD.glob("*.ino.elf")), "")
FLASH, EFUSE = OUT / "flash.bin", OUT / "efuse.bin"
sys.path.insert(0, os.path.join(os.environ["IDF_PATH"], "tools"))
from idf_py_actions.qemu_ext import QEMU_TARGETS  # noqa: E402


def image():
    flash = bytearray(b"\xff" * (4 << 20))
    if (BUILD / "flasher_args.json").is_file():
        files = json.loads((BUILD / "flasher_args.json").read_text())["flash_files"]
        shutil.copy(BUILD / "crash.elf", OUT / "app.elf")
    else:
        files = {"0x0" if RISCV else "0x1000": f"{INO}.bootloader.bin", "0x8000": f"{INO}.partitions.bin", "0x10000": f"{INO}.bin"}
        shutil.copy(BUILD / f"{INO}.elf", OUT / "app.elf")
    for offset, name in files.items():
        data = (BUILD / name).read_bytes()
        flash[int(offset, 16):int(offset, 16) + len(data)] = data
    return flash


def crash(flash, kind):
    flash[0x3F0000:0x3F0004] = kind.to_bytes(4, "little")
    FLASH.write_bytes(flash)
    EFUSE.write_bytes(QEMU_TARGETS[CHIP].default_efuse)
    dogs = kind in (13, 14)
    command = ["qemu-system-riscv32" if RISCV else "qemu-system-xtensa", *QEMU_TARGETS[CHIP].qemu_args.split(),
               "-drive", f"file={FLASH},if=mtd,format=raw", "-drive", f"file={EFUSE},if=none,format=raw,id=efuse",
               "-global", f"driver=nvram.{CHIP}.efuse,property=drive,value=efuse",
               "-global", f"driver=timer.{CHIP}.timg,property=wdt_disable,value={'false' if dogs else 'true'}",
               "-nographic", "-serial", "mon:stdio", "-no-reboot"]
    run = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines, end = [], time.monotonic() + (60 if dogs else 25)

    def read():
        for raw in run.stdout:
            lines.append(raw.decode("utf-8", "replace").rstrip("\r\n"))

    reader = threading.Thread(target=read, daemon=True)
    reader.start()
    while time.monotonic() < end and run.poll() is None:
        if any("Rebooting..." in x or "still alive" in x for x in lines):
            time.sleep(1)
            break
        time.sleep(0.2)
    run.kill()
    reader.join(3)
    return "\n".join(lines) + "\n"


def said_by_the_makers(text, kind):
    if RISCV and "Stack memory:" in text:
        part = OUT / "panic.txt"
        start = re.search(r"Core\s+0 register dump:", text).start()
        part.write_text(text[start:text.index("ELF file SHA256", start)] if "ELF file SHA256" in text[start:] else text[start:])
        done = subprocess.run(["riscv32-esp-elf-gdb", "--batch", "-n", str(OUT / "app.elf"), "-ex",
                               f'target remote | "{sys.executable}" -m esp_idf_panic_decoder --target esp32c3 "{part}"', "-ex", "bt"],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        return done.stdout
    found = re.findall(r"0x([0-9a-f]{8}):0x[0-9a-f]{8}", text)
    found += re.findall(r"^PC\s*: 0x([0-9a-f]{8})", text, re.M)
    if not found:
        return ""
    tool = "riscv32-esp-elf-addr2line" if RISCV else "xtensa-esp32-elf-addr2line"
    return subprocess.run([tool, "-pfiaC", "-e", str(OUT / "app.elf"), *("0x" + x for x in found)],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace").stdout


flash = image()
for kind in [int(x) for x in sys.argv[4:]] or range(1, 22):
    text = crash(flash, kind)
    (OUT / f"{kind}.txt").write_text(text)
    (OUT / f"{kind}.ref").write_text(said_by_the_makers(text, kind))
    first = next((x for x in text.splitlines() if re.search(r"Guru|abort\(\)|assert failed|CORRUPT|overflow|error check|still alive", x)), "nothing")
    print(f"{NAME} {kind}: {first}", flush=True)
for f in (FLASH, EFUSE, OUT / "panic.txt"):
    f.unlink(missing_ok=True)
