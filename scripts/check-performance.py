"""Compare source-built v0.4.5 and candidate, serially, on identical QEMU hardware."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import os
import re
import statistics
import subprocess
import tempfile
import time

spec = importlib.util.spec_from_file_location("terminal_vm", Path(__file__).with_name("terminal-vm.py"))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def cpu_seconds(pid):
    fields = Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")

def number(text, label):
    match = re.search(re.escape(label) + r"\s*(\d+)", text)
    assert match, (label, text)
    return int(match[1])

def heap(vm):
    text = vm.command("heap", "Heap integrity: OK.")
    return {name: number(text, label) for name, label in (
        ("allocations", "Active allocations:"), ("arenas", "Active arenas:"),
        ("requested_bytes", "Requested bytes:"), ("mapped_bytes", "Mapped bytes:"))}

def timed_command(vm, command):
    # Keyboard injection is outside the measured interval. Prompt rendering remains included.
    typed_at = len(vm.log.read_bytes())
    vm.text(command)
    vm.wait(lambda: any(m[1].endswith(command[-8:].encode()) for m in vm.editor.finditer(vm.log.read_bytes()[typed_at:])), "typed benchmark command")
    offset = len(vm.log.read_bytes())
    started = time.perf_counter()
    vm.chord("ret")
    vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()[offset:]) is not None, command)
    elapsed = time.perf_counter() - started
    raw = vm.log.read_bytes()[offset:]
    end = vm.prompt.search(raw)
    body = re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]", b"", raw[:end.start()]).decode("utf-8")
    assert "Error:" not in body, body
    return elapsed

def workload(vm, copy_bytes):
    vm.command("lang en-US", "Language: en-US")
    memory = vm.command("memory")
    pages = vm.command("pmm")
    result = {"kernel_and_modules_bytes": number(memory, "Kernel and modules:"),
              "pmm": {key: number(pages, label) for key, label in (
                  ("total_pages", "Total pages:"), ("free_pages", "Free pages:"),
                  ("allocated_pages", "Allocated pages:"), ("metadata_pages", "Metadata pages:"))},
              "heap_before": heap(vm)}
    started, cpu = time.monotonic(), cpu_seconds(vm.process.pid)
    time.sleep(5)
    result["idle_cpu_fraction"] = (cpu_seconds(vm.process.pid) - cpu) / (time.monotonic() - started)
    pids = []
    for _ in range(2):
        text = vm.command("run busy")
        match = re.search(r"ELF process created:\s*(\d+)", text)
        assert match, text
        pids.append(match[1])
    scheduler = []
    for _ in range(3):
        before = vm.command("sched")
        started = time.monotonic()
        top = vm.command("top")
        after = vm.command("sched")
        elapsed = time.monotonic() - started
        rows = re.findall(r"(?m)^\s*(\d+)\s+\S+\s+([\d.]+)%\s+(\d+)\s+R3\s+busy\s*$", top)
        assert len(rows) == 2 and all(float(row[1]) > 0 for row in rows), top
        preemptions = number(after, "Preemptions:") - number(before, "Preemptions:")
        switches = number(after, "Context switches:") - number(before, "Context switches:")
        assert preemptions > 0 and switches > 0
        scheduler.append({"wall_seconds": elapsed, "preemptions": preemptions, "switches": switches,
                          "preemptions_per_second": preemptions / elapsed,
                          "busy_cpu_percent": [float(row[1]) for row in rows]})
    result["scheduler"] = scheduler
    for pid in pids:
        vm.command("kill " + pid)
        vm.command("wait " + pid, "Process collected:")
    vm.command("mountfatrw ata0 /mnt", "FAT32 mounted for reading and writing")
    times = []
    for sample in range(5):
        seconds = timed_command(vm, f"cp /mnt/SOURCE.BIN /mnt/COPY{sample}.BIN")
        seconds += timed_command(vm, "sync /mnt")
        times.append(seconds)
    vm.command("umount /mnt")
    result["copy_sync_seconds"] = times
    result["copy_payload_bytes"] = copy_bytes
    result["copy_payload_bytes_per_second"] = result["copy_payload_bytes"] / statistics.median(times)
    result["heap_after"] = heap(vm)
    assert result["heap_before"]["requested_bytes"] == result["heap_after"]["requested_bytes"], result
    assert result["heap_before"]["allocations"] == result["heap_after"]["allocations"], result
    return result

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--baseline", required=True, help="Source-built v0.4.5 ISO")
    parser.add_argument("--baseline-commit", required=True)
    parser.add_argument("--candidate", default="build/nexusos.iso")
    parser.add_argument("--samples", type=int, default=3)
    parser.add_argument("--copy-bytes", type=int, default=16384)
    args = parser.parse_args()
    if not 512 <= args.copy_bytes <= 1024 * 1024:
        parser.error("Copy payload must be between 512 bytes and 1 MiB")
    if args.samples < 3:
        parser.error("At least three independent boots per firmware/build")
    output = Path("build/performance-check.json")
    output.unlink(missing_ok=True)
    images = {"v0.4.5": args.baseline, "candidate": args.candidate}
    hashes = {name: digest(path) for name, path in images.items()}
    results = {name: {} for name in images}
    payload = bytes((index * 17 + 3) & 255 for index in range(args.copy_bytes))
    for mode in ("bios", "uefi"):
        for sample in range(args.samples):
            for name in (list(images) if sample % 2 == 0 else list(reversed(images))):
                with tempfile.TemporaryDirectory(prefix="nexus-performance-") as directory:
                    root = Path(directory)
                    disk = root / "disk.img"
                    with disk.open("wb") as stream:
                        stream.truncate(64 * 1024 * 1024)
                    subprocess.run(["mkfs.fat", "-F", "32", str(disk)], check=True, stdout=subprocess.PIPE)
                    source = root / "source.bin"
                    source.write_bytes(payload)
                    subprocess.run(["mcopy", "-i", str(disk), str(source), "::/SOURCE.BIN"], check=True)
                    started = time.monotonic()
                    with module.TerminalVM(mode, f"performance-{name}-{sample}", disk=disk, iso=images[name]) as vm:
                        boot = time.monotonic() - started
                        record = results[name].setdefault(mode, {"boot_seconds": []})
                        record["boot_seconds"].append(boot)
                        if sample == 0:
                            record["workload"] = workload(vm, args.copy_bytes)
                        vm.shutdown()
                    if sample == 0:
                        for index in range(5):
                            destination = root / f"copy{index}.bin"
                            subprocess.run(["mcopy", "-i", str(disk), f"::/COPY{index}.BIN", str(destination)], check=True)
                            assert destination.read_bytes() == payload
                    Path("build/performance-progress.json").write_text(json.dumps(results, indent=2) + "\n")
                    print(f"OK: performance/{mode}/{name}/boot={sample + 1}/{args.samples}: {boot:.3f}s", flush=True)
    assert hashes == {name: digest(path) for name, path in images.items()}
    for release in results.values():
        for record in release.values():
            record["boot_median_seconds"] = statistics.median(record["boot_seconds"])
    report = {"baseline_commit": args.baseline_commit, "images": images, "sha256": hashes,
              "samples": args.samples, "results": results, "passed": True,
              "qemu": subprocess.check_output(["qemu-system-x86_64", "--version"], text=True).splitlines()[0],
              "method": f"Sequential fresh q35/TCG/128MiB/one-vCPU VMs; boot includes firmware and QMP startup. Three scheduler windows and five {args.copy_bytes}-byte cp+sync operations in first boot; input typing excluded from copy timing. CPU cadence/fairness, not context-switch cycle cost. Cached emulated I/O, not physical disk throughput."}
    output.write_text(json.dumps(report, indent=2) + "\n")
    print(f"OK: source-built baseline/candidate comparison; {output}", flush=True)

if __name__ == "__main__":
    main()
