"""Real builds in an isolated root: architecture, stale exports and flags."""
from pathlib import Path
import hashlib
import importlib.util
import os
import subprocess
import tempfile
import time

spec = importlib.util.spec_from_file_location("elf_arch", "scripts/check-elf-arch.py")
elf_arch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(elf_arch)

def run(args, ok=True):
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    assert (result.returncode == 0) == ok, result.stdout.decode(errors="replace")[-8000:]
    return result.stdout.decode(errors="replace")

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    for arch in ("arm64", "aarch64", "riscv64", "i686", "../x86_64"):
        assert "nao implementad" in run(["make", "-n", "kernel", "ARCH=" + arch], False)
    assert "nao implementada" in run(["make", "-n", "kernel", "TOOLCHAIN=missing"], False)
    config = run(["make", "-s", "print-build-config"])
    assert "ARCH=x86_64\n" in config and "BUILD_DIR=build/x86_64\n" in config
    assert "KERNEL_LINKER=arch/x86_64/linker.ld" in config
    assert "build/kernel/" not in config
    sources = next(line[8:] for line in config.splitlines() if line.startswith("SOURCES=")).split()
    assert len(sources) == len(set(sources)) and all(Path(p).is_file() for p in sources)
    assert "arch/x86_64/cpu.c" in sources and "kernel/process.c" in sources
    flags = next(line[7:] for line in config.splitlines() if line.startswith("CFLAGS="))
    run(["make", "check-toolchain"])
    run(["make", "check-toolchain", "ARCH=i686"])

    with tempfile.TemporaryDirectory(prefix="build-contract-", dir="build") as directory:
        root = Path(directory)
        native = root / "x86_64"
        options = ["make", "-j2", "BUILD_ROOT=" + str(root)]
        run([*options, "kernel", str(root / "user/alpha.elf")])
        kernel = native / "kernel.elf"
        obj = native / "obj/kernel/main.o"
        elf_arch.validate("x86_64", [str(kernel), str(obj), str(native / "user/alpha.elf")])
        assert sha(kernel) == sha(root / "kernel.elf")
        assert sha(native / "user/alpha.elf") == sha(root / "user/alpha.elf")
        times = {p: p.stat().st_mtime_ns for p in native.rglob("*.o")}
        run([*options, "kernel"])
        assert all(p.stat().st_mtime_ns == stamp for p, stamp in times.items()), "Incremental build recompiled unchanged objects"
        assert not any((root / "kernel").glob("*.o")), "Legacy object directory used"

        (root / "kernel.elf").write_bytes(b"stale public export")
        run([*options, "kernel"])
        assert sha(kernel) == sha(root / "kernel.elf"), "Newer stale export was reused"

        original, stamp, previous = obj.read_bytes(), obj.stat(), sha(kernel)
        source = root / "foreign.c"
        source.write_text("int foreign_object;\n")
        run(["gcc", "-m32", "-ffreestanding", "-fno-pie", "-c", str(source), "-o", str(obj)])
        future = time.time() + 2
        os.utime(obj, (future, future))
        failure = run([*options, "kernel"], False)
        assert "ELF incompativel" in failure and sha(kernel) == previous
        obj.write_bytes(original)
        os.utime(obj, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))

        # Configuration changes invalidate a real object even if sources do not change.
        before = obj.stat().st_mtime_ns
        run([*options, str(obj), "CFLAGS=" + flags + " -DNEXUS_BUILD_CONTRACT=1"])
        assert obj.stat().st_mtime_ns != before
        assert "NEXUS_BUILD_CONTRACT" in (native / "config.stamp").read_text()
        run([*options, "kernel"])
        assert "NEXUS_BUILD_CONTRACT" not in (native / "config.stamp").read_text()
        assert sha(kernel) == sha(root / "kernel.elf")

        good = bytearray(kernel.read_bytes()[:64])
        for offset, value in ((4, 1), (5, 2), (18, 183)):
            bad = good.copy()
            bad[offset] = value
            path = root / "bad.elf"
            path.write_bytes(bad)
            run(["python3", "scripts/check-elf-arch.py", "x86_64", str(path)], False)
        path.write_bytes(b"\x7fELF")
        run(["python3", "scripts/check-elf-arch.py", "x86_64", str(path)], False)
    print("OK: real isolated builds, x86_64/i686 probes, unsupported targets, incremental flags, ELF mix rejection and fresh exports", flush=True)

if __name__ == "__main__":
    main()
