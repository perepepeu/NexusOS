"""Reject foreign/corrupt ELF inputs before touching a linked artifact."""
from pathlib import Path
import sys

def validate(architecture, paths):
    if architecture != "x86_64":
        raise ValueError(f"Arquitetura nao implementada: {architecture}")
    for name in paths:
        path = Path(name)
        with path.open("rb") as stream:
            header = stream.read(64)
        if (len(header) != 64 or header[:7] != b"\x7fELF\x02\x01\x01" or
                int.from_bytes(header[18:20], "little") != 62):
            raise ValueError(f"ELF incompativel com ARCH=x86_64: {path}")

if __name__ == "__main__":
    try:
        if len(sys.argv) < 3:
            raise ValueError("Uso: check-elf-arch.py ARCH ELF...")
        validate(sys.argv[1], sys.argv[2:])
    except (ValueError, OSError) as error:
        raise SystemExit(str(error))
