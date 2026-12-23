import argparse
import struct
import zlib
from pathlib import Path

MAGIC = 0x31474D49
HEADER_SIZE = 256
SLOT_SIZE = 512 * 1024

parser = argparse.ArgumentParser()
parser.add_argument("input")
parser.add_argument("output")
parser.add_argument("--version", type=int, default=1)
args = parser.parse_args()

data = Path(args.input).read_bytes()

if not 64 <= len(data) <= SLOT_SIZE - HEADER_SIZE:
    raise ValueError("Invalid application size")

if not 1 <= args.version <= 0xFFFFFFFF:
    raise ValueError("Invalid firmware version")

# magic number, version and application size
prefix = struct.pack(
    "<III",
    MAGIC,
    args.version,
    len(data)
)

# calculate CRC32 over metadata and application
crc = zlib.crc32(prefix + data) & 0xFFFFFFFF

header = prefix + struct.pack("<I", crc)
header = header.ljust(HEADER_SIZE, b"\xff")

Path(args.output).write_bytes(header + data)

print("Firmware image created")
print(f"Version: {args.version}")
print(f"Application size: {len(data)} bytes")
print(f"CRC32: 0x{crc:08X}")
