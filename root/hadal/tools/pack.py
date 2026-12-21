"""Place cabinet art and PCM in the guest ELF using basm's little-endian word directive."""
import pathlib
import struct
import sys


def assemble(paths):
    """Pad each named ROM to word alignment without extending its logical sample count."""
    print("  .rodata")
    for path in map(pathlib.Path,paths):
        data = path.read_bytes()
        data += bytes(-len(data) % 4)
        print(f"  .align 4\n  .global {path.stem}\n{path.stem}:")
        for word, in struct.iter_unpack("<I",data):
            print(f"  .fill 0x{word:08x}")


if __name__=="__main__":
    assemble(sys.argv[1:])
