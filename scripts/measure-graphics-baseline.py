"""Measure the unchanged v0.5 ISO before graphical development (WSL/Linux)."""
from pathlib import Path
import argparse
import importlib.util
import json
import statistics
import subprocess
import tempfile
import time
from datetime import datetime, timezone


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--iso', required=True)
    parser.add_argument('--sha256', required=True)
    parser.add_argument('--source-commit', required=True)
    parser.add_argument('--output', default='build/v0.6-audit/baseline.json')
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location('performance', Path(__file__).with_name('check-performance.py'))
    performance = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(performance)
    assert performance.digest(args.iso) == args.sha256, 'Unexpected reference ISO'
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    report = {
        'version': '0.5', 'source_commit': args.source_commit,
        'iso': args.iso, 'iso_sha256': args.sha256,
        'started_utc': datetime.now(timezone.utc).isoformat(), 'passed': False,
        'qemu': subprocess.check_output(['qemu-system-x86_64', '--version'], text=True).splitlines()[0],
        'method': 'Sequential q35/TCG/128MiB/one-vCPU, 3 fresh boots per firmware. Boot includes firmware/QMP. '
                  'First boot per firmware: existing performance workload, 5 clear commands, and memory after cleanup. '
                  'Command timing excludes typed input, includes serial/prompt and polling; clear is not a compositor/FPS benchmark. '
                  'Idle CPU is host QEMU CPU seconds / 5 seconds wall time; guest memory is distinct from QEMU RSS. '
                  'FAT32 16KiB copies use disposable cached disks. No physical hardware claims.',
        'results': {},
    }
    for mode in ('bios', 'uefi'):
        record = report['results'][mode] = {'boot_seconds': []}
        for sample in range(3):
            with tempfile.TemporaryDirectory(prefix='nexus-graphics-baseline-') as directory:
                root = Path(directory)
                disk = root / 'disk.img'
                with disk.open('wb') as stream:
                    stream.truncate(64 * 1024 * 1024)
                subprocess.run(['mkfs.fat', '-F', '32', str(disk)], check=True, stdout=subprocess.PIPE)
                payload = bytes((index * 17 + 3) & 255 for index in range(16384))
                source = root / 'source.bin'
                source.write_bytes(payload)
                subprocess.run(['mcopy', '-i', str(disk), str(source), '::/SOURCE.BIN'], check=True)
                started = time.monotonic()
                with performance.module.TerminalVM(mode, f'graphics-baseline-{sample}', disk=disk, iso=args.iso) as vm:
                    record['boot_seconds'].append(time.monotonic() - started)
                    if sample == 0:
                        video = performance.re.search(rb'Framebuffer: (\d+)x(\d+) pitch=(\d+) bpp=(\d+)', vm.log.read_bytes())
                        assert video, 'No framebuffer metadata'
                        record['framebuffer'] = dict(zip(('width', 'height', 'pitch', 'bpp'), map(int, video.groups())))
                        record['workload'] = performance.workload(vm, len(payload))
                        record['clear_seconds'] = [performance.timed_command(vm, 'clear') for _ in range(5)]
                        record['heap_after_clear'] = performance.heap(vm)
                        record['pmm_after_cleanup_text'] = vm.command('pmm')
                        record['qemu_rss_kib'] = performance.number(Path(f'/proc/{vm.process.pid}/status').read_text(), 'VmRSS:')
                        assert record['heap_after_clear'] == record['workload']['heap_before']
                    vm.shutdown()
                if sample == 0:
                    for index in range(5):
                        copy = root / f'copy{index}.bin'
                        subprocess.run(['mcopy', '-i', str(disk), f'::/COPY{index}.BIN', str(copy)], check=True)
                        assert copy.read_bytes() == payload
            assert performance.digest(args.iso) == args.sha256, 'Reference ISO changed'
            output.with_suffix('.progress.json').write_text(json.dumps(report, indent=2) + '\n')
            print(f'OK: baseline/{mode}/{sample + 1}: {record["boot_seconds"][-1]:.3f}s', flush=True)
        record['boot_median_seconds'] = statistics.median(record['boot_seconds'])
        record['clear_median_seconds'] = statistics.median(record['clear_seconds'])
    report['passed'] = True
    report['finished_utc'] = datetime.now(timezone.utc).isoformat()
    output.write_text(json.dumps(report, indent=2) + '\n')
    print(f'OK: baseline complete: {output}', flush=True)


if __name__ == '__main__':
    main()
