"""Continuous 10–15 minute storage/syscall/multitasking stability validation."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import signal
import statistics
import subprocess
import tempfile
import time

spec = importlib.util.spec_from_file_location("performance", Path(__file__).with_name("check-performance.py"))
performance = importlib.util.module_from_spec(spec)
spec.loader.exec_module(performance)

PAYLOAD = (b"nexus-stability-data-0123456789abcdef\n" * 128)[:4096]

def save(path, data):
    path = Path(path)
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, indent=2) + "\n")
    temporary.replace(path)

def snapshot(vm, phase, elapsed):
    heap = performance.heap(vm)
    pmm = vm.command("pmm")
    rss = re.search(r"VmRSS:\s+(\d+)", Path(f"/proc/{vm.process.pid}/status").read_text())
    return {"phase": phase, "elapsed_seconds": elapsed, "heap": heap,
            "allocated_pages": performance.number(pmm, "Allocated pages:"),
            "free_pages": performance.number(pmm, "Free pages:"),
            "qemu_rss_kib": int(rss[1]) if rss else None}

def start(vm, name):
    text = vm.command("run " + name)
    match = re.search(r"ELF process created:\s*(\d+)", text)
    assert match, text
    return match[1]

def isolation(vm):
    pid = start(vm, "fault")
    vm.command("wait " + pid, "status=-270")
    vm.command("echo isolation-ok", "isolation-ok")

def cycle(vm, index, begin):
    pids = [start(vm, "busy") for _ in range(2)]
    try:
        before = vm.command("sched")
        started = time.monotonic()
        top = vm.command("top")
        top_seconds = time.monotonic() - started
        after = vm.command("sched")
        cpu = re.findall(r"(?m)^\s*\d+\s+\S+\s+([\d.]+)%\s+\d+\s+R3\s+busy\s*$", top)
        assert len(cpu) == 2 and all(float(value) > 0 for value in cpu), top
        preemptions = performance.number(after, "Preemptions:") - performance.number(before, "Preemptions:")
        assert preemptions > 0
        peak = snapshot(vm, "during_load", time.monotonic() - begin)
        # Two more isolated user programs exercise write/sleep/ticks/exit syscalls.
        vm.command("elfdemo", "ELF demo: alpha=0 beta=0")
        if index % 5 == 0:
            isolation(vm)
    finally:
        for pid in pids:
            vm.command("kill " + pid)
            vm.command("wait " + pid, "Process collected:")
    cp_seconds = performance.timed_command(vm, "cp /mnt/SOURCE.BIN /mnt/CYCLE.BIN")
    cp_seconds += performance.timed_command(vm, "sync /mnt")
    content = vm.command("cat /mnt/CYCLE.BIN")
    assert PAYLOAD.decode() in content.replace("\r", ""), "Copied data mismatch"
    vm.command("rm /mnt/CYCLE.BIN", "OK:")
    vm.command("sync /mnt")
    vm.command("memtest", "Memtest: PMM, VMM and heap OK; no leaks.")
    steady = snapshot(vm, "after_cleanup", time.monotonic() - begin)
    vm.command("echo stability-ok", "stability-ok")
    assert vm.log.read_bytes().count(b"Terminal pronto. Digite help.") == 1
    assert b"KERNEL PANIC" not in vm.log.read_bytes()
    while vm.monitor.receive(.01):
        pass
    assert not any(e.get("event") in ("RESET", "SHUTDOWN") for e in vm.monitor.events)
    return {"iteration": index, "elapsed_seconds": time.monotonic() - begin,
            "top_seconds": top_seconds, "preemptions": preemptions,
            "busy_cpu_percent": [float(value) for value in cpu],
            "copy_sync_seconds": cp_seconds, "during": peak, "steady": steady}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("--mode", choices=("bios", "uefi"), default="bios")
    args = parser.parse_args()
    if not 600 <= args.seconds <= 900:
        parser.error("Duration must be between 600 and 900 seconds")
    output = Path("build/stability-check.json")
    output.unlink(missing_ok=True)
    wall_start = time.monotonic()
    report = {"mode": args.mode, "required_seconds": args.seconds, "maximum_seconds": 900,
              "passed": False, "samples": [], "artifacts": {
                  name: performance.digest(name) for name in
                  ("build/nexusos.iso", "build/x86_64/kernel.elf")}}
    def timeout(_signal, _frame):
        raise TimeoutError("Hard maximum of 900 seconds reached")
    previous = signal.signal(signal.SIGALRM, timeout)
    signal.setitimer(signal.ITIMER_REAL, 900)
    try:
        with tempfile.TemporaryDirectory(prefix="nexus-stability-") as directory:
            root = Path(directory)
            disk = root / "disk.img"
            with disk.open("wb") as stream:
                stream.truncate(64 * 1024 * 1024)
            subprocess.run(["mkfs.fat", "-F", "32", str(disk)], check=True, stdout=subprocess.PIPE)
            source = root / "source.bin"
            payload = PAYLOAD
            source.write_bytes(payload)
            subprocess.run(["mcopy", "-i", str(disk), str(source), "::/SOURCE.BIN"], check=True)
            with performance.module.TerminalVM(args.mode, "stability-10min", disk=disk) as vm:
                vm.command("lang en-US", "Language: en-US")
                vm.command("mountfatrw ata0 /mnt", "FAT32 mounted for reading and writing")
                vm.monitor.events.clear()
                # Warm caches before the comparable steady-state baseline.
                cycle(vm, 0, time.monotonic())
                baseline = snapshot(vm, "start", 0)
                report["initial"] = baseline
                begin = time.monotonic()
                index = 0
                while time.monotonic() - begin < args.seconds:
                    index += 1
                    row = cycle(vm, index, begin)
                    for key in ("allocations", "requested_bytes", "mapped_bytes"):
                        assert row["steady"]["heap"][key] == baseline["heap"][key], (key, row, baseline)
                    assert row["steady"]["allocated_pages"] == baseline["allocated_pages"], (row, baseline)
                    report["samples"].append(row)
                    save("build/stability-progress.json", {"elapsed_seconds": time.monotonic() - begin,
                         "required_seconds": args.seconds, "maximum_seconds": 900, "iterations": index,
                         "latest": row, "complete": False})
                    time.sleep(min(3, max(0, args.seconds - (time.monotonic() - begin))))
                report["final"] = snapshot(vm, "final", time.monotonic() - begin)
                report["continuous_seconds"] = time.monotonic() - begin
                report["iterations"] = index
                assert 600 <= report["continuous_seconds"] <= 900
                assert report["final"]["heap"] == baseline["heap"]
                assert report["final"]["allocated_pages"] == baseline["allocated_pages"]
                assert vm.monitor.execute("query-status")["running"]
                vm.command("umount /mnt")
                vm.shutdown()
            copied = root / "verified.bin"
            subprocess.run(["mcopy", "-i", str(disk), "::/SOURCE.BIN", str(copied)], check=True)
            assert copied.read_bytes() == payload
            subprocess.run(["fsck.fat", "-n", str(disk)], check=True, stdout=subprocess.PIPE)
        assert len(report["samples"]) >= 6
        trends = {}
        for key in ("copy_sync_seconds", "top_seconds"):
            first = statistics.median(row[key] for row in report["samples"][:3])
            last = statistics.median(row[key] for row in report["samples"][-3:])
            trends[key] = {"initial_median": first, "final_median": last,
                           "limit": first * 2 + .250}
            assert last <= trends[key]["limit"], (key, trends[key])
        report["degradation"] = trends
        assert report["artifacts"] == {name: performance.digest(name) for name in report["artifacts"]}
        report["total_wall_seconds"] = time.monotonic() - wall_start
        assert report["total_wall_seconds"] <= 900
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        signal.setitimer(signal.ITIMER_REAL, 0)
        signal.signal(signal.SIGALRM, previous)
        report["total_wall_seconds"] = time.monotonic() - wall_start
        save(output, report)
    save("build/stability-progress.json", {"complete": True, "passed": True,
         "elapsed_seconds": report["continuous_seconds"], "iterations": report["iterations"]})
    print(f"OK: {report['continuous_seconds']:.1f}s continuous stability; "
          f"{report['iterations']} cycles; RAM/heap, storage, syscalls, multitasking and isolation verified")

if __name__ == "__main__":
    main()
