"""run.py <chip> <build folder> <sketch> <file>: starts an emulated board, lets it restart as often as it wants, and keeps what it prints."""
import os
import pathlib
import subprocess
import sys
import threading
import time

CHIP, BUILD, INO, TO = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3], pathlib.Path(sys.argv[4])
RISCV = CHIP == "esp32c3"
sys.path.insert(0, os.path.join(os.environ["IDF_PATH"], "tools"))
from idf_py_actions.qemu_ext import QEMU_TARGETS  # noqa: E402

WHAT = sys.argv[5] if len(sys.argv) > 5 else "all"      # which parts lie in the flash: all, none, boot, noapp
PARTS = {"all": 3, "none": 0, "boot": 1, "noapp": 2}[WHAT]
flash = bytearray(b"\xff" * (4 << 20))
for offset, name in ((0 if RISCV else 0x1000, "bootloader"), (0x8000, "partitions"), (0x10000, ""))[:PARTS]:
    data = (BUILD / (f"{INO}.ino.{name}.bin" if name else f"{INO}.ino.bin")).read_bytes()
    flash[offset:offset + len(data)] = data
pathlib.Path("flash.bin").write_bytes(flash)
pathlib.Path("efuse.bin").write_bytes(QEMU_TARGETS[CHIP].default_efuse)
run = subprocess.Popen(["qemu-system-riscv32" if RISCV else "qemu-system-xtensa", *QEMU_TARGETS[CHIP].qemu_args.split(),
                        "-drive", "file=flash.bin,if=mtd,format=raw", "-drive", "file=efuse.bin,if=none,format=raw,id=efuse",
                        "-global", f"driver=nvram.{CHIP}.efuse,property=drive,value=efuse",
                        "-global", f"driver=timer.{CHIP}.timg,property=wdt_disable,value={'false' if INO == 'stuck' or WHAT != 'all' else 'true'}",
                        "-nographic", "-serial", "mon:stdio"],
                       stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
lines = []


def read():
    for raw in run.stdout:
        lines.append(raw.decode("utf-8", "replace").rstrip("\r\n"))


threading.Thread(target=read, daemon=True).start()
end = time.monotonic() + (60 if INO == "tour" else 40 if INO == "stuck" or WHAT != "all" else 25)
while time.monotonic() < end and run.poll() is None and not any("the tour is over" in x for x in lines):
    time.sleep(0.3)
run.kill()
TO.write_text("\n".join(lines) + "\n")
print("==", TO.name)
print("\n".join(x for x in lines if x.startswith(("rst:", "reset reason", "step", "Guru", "abort", "the tour", "invalid", "flash", "E (", "ets", "csum"))), flush=True)
