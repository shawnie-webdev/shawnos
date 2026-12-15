#!/usr/bin/env python3
"""Wrap an ELF32 ET_REL object in a ShawnOS KLE v002 container."""
import pathlib
import struct
import sys

PAGE_SIZE = 4096
MAX_PAYLOAD = 8 * 1024 * 1024
SIGNATURE = b"ValidKLE-SOS002\0"

def main() -> int:
    if len(sys.argv) != 3:
        print("usage: ./tools klepack <module.o> <output.KLE>", file=sys.stderr)
        return 2
    source = pathlib.Path(sys.argv[1])
    destination = pathlib.Path(sys.argv[2])
    payload = source.read_bytes()
    if len(payload) < 52 or len(payload) > MAX_PAYLOAD:
        raise SystemExit("KLE: payload size is outside the supported range")
    if payload[:7] != b"\x7fELF\x01\x01\x01":
        raise SystemExit("KLE: input is not a little-endian ELF32 object")
    elf_type, machine = struct.unpack_from("<HH", payload, 16)
    if elf_type != 1 or machine != 3:
        raise SystemExit("KLE: input must be ELF32 ET_REL for i386")
    header = struct.pack("<QQ2sI4s16s", len(payload), 0, b"\0" * 2, PAGE_SIZE, b"\0" * 4, SIGNATURE)
    if len(header) != 42:
        raise SystemExit("KLE: internal header-size error")
    destination.write_bytes(header + payload)
    print(f"KLE: wrote {destination} ({len(payload)} byte ELF payload)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
