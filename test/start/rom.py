"""rom.py <out> <rom.elf ...>: the table of names that the ROM of a chip prints for its reset number, and the names of its boot modes."""
import pathlib
import re
import struct
import sys

from elftools.elf.elffile import ELFFile

out = pathlib.Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for path in sys.argv[2:]:
    with open(path, "rb") as f:
        elf = ELFFile(f)
        parts = [(s["sh_addr"], s.data()) for s in elf.iter_sections() if s["sh_type"] == "SHT_PROGBITS" and s["sh_addr"] and s["sh_size"]]

    def text(a):
        for base, data in parts:
            if base <= a < base + len(data):
                end = data.find(b"\0", a - base)
                raw = data[a - base:end]
                return raw.decode() if raw and len(raw) < 60 and all(32 <= c < 127 for c in raw) else None
        return None

    lines = [pathlib.Path(path).name]
    at = [base + m.start() for base, data in parts for m in re.finditer(rb"(?<=\0)(?:POWERON|POWER_ON|CHIP_POWER)[A-Z_]*\0", data)]
    for a in at:
        for base, data in parts:
            for m in re.finditer(re.escape(struct.pack("<I", a)), data):
                if (base + m.start()) % 4:
                    continue
                rows = []
                for n in range(-3, 40):
                    k = m.start() + 4 * n
                    word = struct.unpack_from("<I", data, k)[0] if 0 <= k <= len(data) - 4 else 0
                    rows.append(f"{n + 1}:{text(word) if text(word) else hex(word)}")
                lines.append(f"  table at {hex(base + m.start())}: " + " | ".join(rows))
    names = sorted({s.decode() for _, data in parts for s in re.findall(rb"[ -~]{4,90}(?=\0)", data)
                    if re.search(rb"RST|RESET|WDT|BOOT|DOWNLOAD|POWERON|SLEEP|boot:|rst:|flash read|csum|ets_main|invalid header|waiting", s)})
    (out / (pathlib.Path(path).stem + ".txt")).write_text("\n".join(lines) + "\n\n" + "\n".join(names) + "\n")
    print("\n".join(x[:900] for x in lines), flush=True)
