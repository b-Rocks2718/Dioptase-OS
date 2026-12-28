"""Compare host C with the Dioptase assembly on identical maps and cameras."""
from pathlib import Path
import struct
import subprocess
import sys

build = Path(sys.argv[1])
expected = subprocess.check_output([build / "check"], text=True).strip()
image = build / "run.hex"
with image.open("w", encoding="ascii") as out:
    out.write((build / "check.hex").read_text(encoding="ascii"))
    for address, name in [(0x01000000, "land.dat"), (0x02000000, "grain.dat")]:
        data = (Path("data") / name).read_bytes()
        if len(data) % 4 or not 0 < len(data) <= 0x1000000 - 4096:
            sys.exit(f"invalid length for {name} in draw test: {len(data)} bytes")
        out.write(f"\n@{address // 4:x}\n{len(data):08x}\n@{(address + 4096) // 4:x}\n")
        out.writelines(f"{word:08x}\n" for word, in struct.iter_unpack("<I", data))
run = subprocess.run([sys.argv[2], "--ram", image, "--cores", "1", "--max-cycles", "4000000000",
                      "--profile", build / "profile", "--symbols", build / "check.hex",
                      "--profile-start", "measure_begin", "--profile-stop", "measure_end"],
                     text=True, capture_output=True)
if run.returncode or run.stdout.strip() != expected:
    sys.exit(f"expected host colour and depth {expected}, got Dioptase {run.stdout!r}\n{run.stderr}")
print(f"Flight and adaptive views agree in colour and depth ({expected}), instruction profile in {build / 'profile'}")
