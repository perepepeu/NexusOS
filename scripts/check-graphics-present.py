"""Validate CPU backbuffer presentation, kernel event sleep and cleanup in QEMU."""
from pathlib import Path
import hashlib
import importlib.util
import json
import re
import subprocess

spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
vm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vm)
digest = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()


def main():
    Path('build').mkdir(exist_ok=True)
    report = Path('build/graphics-present-check.json')
    report.unlink(missing_ok=True)
    kernel = digest('build/kernel.elf')
    config = Path('build/limine-graphics-present.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    cmdline: selftest=graphics-present\n')
    image = Path('build/nexusos-graphics-present.iso')
    result = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(result.stdout.decode(errors='replace'))
    image_sha = digest(image)
    results = []
    for mode in ('bios', 'uefi'):
        with vm.TerminalVM(mode, 'graphics-present', iso=image) as terminal:
            text = terminal.clean().decode(errors='replace')
            timing = re.search(r'Graphics present: frames=(\d+) copied=(\d+) buffer_bytes=(\d+) render_ns=(\d+) present_ns=(\d+) frame_ns=(\d+) frame_max_ns=(\d+)', text)
            cleanup = re.search(r'Graphics present: PMM=(\d+)->(\d+) heap=(\d+)->(\d+); event sleep/wake, early signal, FPS and 9 lifecycles OK\.', text)
            assert timing and cleanup, text[-5000:]
            metrics = dict(zip(('frames', 'output_pixels', 'buffer_bytes', 'render_max_ns', 'present_max_ns', 'last_frame_ns', 'frame_max_ns'), map(int, timing.groups())))
            assert metrics['frames'] == 3 and metrics['output_pixels'] == 3074 and metrics['buffer_bytes'] == 24576
            before, after, heap_before, heap_after = map(int, cleanup.groups())
            assert before == after and heap_before == heap_after
            terminal.command('echo graphics-present-ok', 'graphics-present-ok')
            terminal.command('lang en-US', 'Language: en-US')
            terminal.command('heap', 'Heap integrity: OK.')
            terminal.shutdown()
            results.append({'mode': mode, 'metrics': metrics, 'pmm_before': before, 'pmm_after': after,
                            'heap_before': heap_before, 'heap_after': heap_after, 'passed': True,
                            'serial_log': str(terminal.log), 'log_sha256': digest(terminal.log)})
        assert kernel == digest('build/kernel.elf') and image_sha == digest(image)
        print(f'OK: graphics-present/{mode}: actual framebuffer, dirty copies, blocked consumer/wake, FPS and buffer cleanup; {metrics}', flush=True)
    report.write_text(json.dumps({'passed': True, 'kernel_sha256': kernel, 'iso_sha256': image_sha,
                                 'clock_resolution_ns': 10000000, 'viewport': [64, 48], 'results': results,
                                 'limits': 'Dedicated boot selftest restores the framebuffer before terminal starts. Render load is 16 AA ellipses; zero times can occur below 10ms clock resolution. No vblank/GPU/desktop claim.'}, indent=2) + '\n')


if __name__ == '__main__':
    main()
