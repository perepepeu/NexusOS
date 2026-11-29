"""Preservation checks for generic subsystems, against one immutable build."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import subprocess
import sys

SUITES = [
    ("vfs", ["scripts/check-vfs.py"]),
    ("ramfs", ["scripts/check-ramfs.py"]),
    ("fat32", ["scripts/check-fat32.py"]),
    ("fat32-write", ["scripts/check-fat32-write.py"]),
    ("fs-integration", ["scripts/check-fs-integration.py"]),
    ("elf", ["scripts/check-kernel.py", "--elf", "--quick"]),
    ("terminal-modern", ["scripts/check-terminal-modern.py"]),
    ("terminal-settings", ["scripts/check-terminal-settings.py"]),
    ("terminal-ui", ["scripts/check-terminal-ui.py"]),
    ("keyboard-layouts", ["scripts/check-keyboard-layouts.py"]),
    ("devices", ["scripts/check-devices.py"]),
]

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def inputs():
    paths = set()
    for directory in ("kernel", "hal", "arch", "platform", "drivers", "boot", "user", "tests", "scripts", "locales", "fonts", "unicode", "mk"):
        paths.update(p for p in Path(directory).rglob("*") if p.is_file() and p.suffix in
                     (".mk", ".c", ".h", ".asm", ".ld", ".py", ".json", ".tsv", ".conf", ".bdf", ".txt"))
    paths.update(Path(p) for p in ("Makefile", "toolchain.mk", "VERSION"))
    signature = hashlib.sha256()
    for path in sorted(paths):
        signature.update(str(path).encode() + b"\0" + path.read_bytes() + b"\0")
    return signature.hexdigest()

def main():
    output = Path("build/subsystems-check.json")
    output.unlink(missing_ok=True)
    artifacts = [Path("build/kernel.elf"), Path("build/nexusos.iso"), *sorted(Path("build/user").glob("*.elf"))]
    artifacts += [Path("build/x86_64/kernel.elf"), Path("build/x86_64/nexusos.iso"), *sorted(Path("build/x86_64/user").glob("*.elf"))]
    identity = {str(path): digest(path) for path in artifacts}
    signature = inputs()

    def run(item):
        name, args = item
        log = Path(f"build/subsystems-{name}.log")
        print(f"INICIANDO: {name}; log: {log}", flush=True)
        with log.open("wb") as stream:
            result = subprocess.run([sys.executable, *args], stdout=stream, stderr=subprocess.STDOUT)
        print(("OK: " if result.returncode == 0 else "FAIL: ") + name, flush=True)
        return {"suite": name, "command": args, "passed": result.returncode == 0, "log": str(log)}

    with ThreadPoolExecutor(max_workers=2) as pool:
        results = list(pool.map(run, SUITES))
    unchanged = signature == inputs() and identity == {str(path): digest(path) for path in artifacts}
    report = {"version": Path("VERSION").read_text().strip(), "artifacts": identity,
              "inputs_sha256": signature, "unchanged": unchanged, "suites": results}
    output.write_text(json.dumps(report, indent=2) + "\n")
    if not unchanged or not all(result["passed"] for result in results):
        raise SystemExit("FAIL: subsystems; inspect logs and build/subsystems-check.json")
    print(f"OK: {len(results)} subsystem suites, unchanged inputs/artifacts; {output}", flush=True)

if __name__ == "__main__":
    main()
