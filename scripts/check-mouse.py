"""PS/2 IRQ12 integration: relative movement, buttons, wheel and real i8042 absence."""
from pathlib import Path
import hashlib
import importlib.util
import json
import re
import subprocess

spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
event_pattern = re.compile(r'Mouse event: seq=(\d+) x=(-?\d+) y=(-?\d+) dx=(-?\d+) dy=(-?\d+) wheel=(-?\d+) buttons=(\d+) changed=(\d+) flags=(\d+) irq=(\d+)\r?\n')


def main():
    report = Path('build/mouse-check.json')
    report.unlink(missing_ok=True)
    identity = {p: sha(p) for p in ('build/kernel.elf', 'build/nexusos.iso')}
    config = Path('build/limine-mouse.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    cmdline: selftest=mouse\n')
    image = Path('build/nexusos-mouse.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    image_sha = sha(image)
    results = []
    for mode in ('bios', 'uefi'):
        with module.TerminalVM(mode, 'mouse', iso=image, expect_prompt=False) as vm:
            vm.wait(lambda: b'Mouse test: ready id=3 bounds=64x48 x=63 y=47.\r\n' in vm.clean(), 'mouse ready details')
            observed = []

            def inject(events, expected):
                start = len(vm.log.read_bytes())
                vm.monitor.execute('input-send-event', {'events': events})

                def read():
                    keys = ('sequence', 'x', 'y', 'dx', 'dy', 'wheel', 'buttons', 'changed', 'flags', 'irq')
                    return [dict(zip(keys, map(int, match.groups()))) for match in event_pattern.finditer(vm.clean(start).decode(errors='replace'))]

                vm.wait(lambda: any(all(row[k] == value for k, value in expected.items()) for row in read()), 'mouse event ' + str(expected))
                row = next(row for row in read() if all(row[k] == value for k, value in expected.items()))
                assert 0 <= row['x'] < 64 and 0 <= row['y'] < 48 and not row['flags'], row
                observed.append(row)

            def move(x, y, expected_x, expected_y):
                inject([{'type': 'rel', 'data': {'axis': 'x', 'value': x}},
                        {'type': 'rel', 'data': {'axis': 'y', 'value': y}}],
                       {'dx': x, 'dy': y, 'x': expected_x, 'y': expected_y})

            move(-10, -6, 53, 41)
            move(4, 3, 57, 44)
            move(127, 127, 63, 47)
            move(-127, -127, 0, 0)
            for button, mask in (('left', 1), ('right', 2), ('middle', 4)):
                for down in (True, False):
                    inject([{'type': 'btn', 'data': {'down': down, 'button': button}}], {'buttons': mask if down else 0, 'changed': mask})
            for button, wheel in (('wheel-up', -1), ('wheel-down', 1)):
                inject([{'type': 'btn', 'data': {'down': True, 'button': button}},
                        {'type': 'btn', 'data': {'down': False, 'button': button}}], {'wheel': wheel})
            vm.chord('f12')
            vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'terminal after mouse test')
            done = re.search(rb'Mouse test: done irq=(\d+) dropped=(\d+) desync=(\d+)\.', vm.clean())
            assert done and int(done[1]) > 0 and int(done[2]) == int(done[3]) == 0
            body = vm.command('devices')
            row = re.search(r'(?m)^\s*(\d+)\s+mouse0\s+Entrada\s+Plataforma\s+Pronto\s*$', body)
            assert row, body
            vm.command('devices ' + row[1], 'Nome: mouse0')
            vm.command('keymap abnt2', 'ABNT2')
            vm.command('echo ação', 'ação')
            vm.command('keymap us', 'US')
            vm.command('echo keyboard-mouse-ok', 'keyboard-mouse-ok')
            vm.command('lang en-US', 'Language: en-US')
            vm.command('devices ' + row[1], 'Name: mouse0')
            vm.shutdown()
            results.append({'mode': mode, 'present': True, 'events': observed, 'irq_count': int(done[1]), 'dropped': int(done[2]), 'desync': int(done[3]),
                            'layouts': ['US', 'ABNT2'], 'passed': True,
                            'log': str(vm.log), 'log_sha256': sha(vm.log)})
        print(f'OK: mouse/{mode}: IRQ12, signs/clamping, 3 buttons, wheel, catalog and US/ABNT2', flush=True)
        with module.TerminalVM(mode, 'mouse-absent', machine='q35,i8042=off', expect_prompt=False) as vm:
            vm.wait(lambda: b'Driver mouse0: unavailable erro=5' in vm.clean(), 'absent mouse catalog')
            assert b'Driver keyboard0: unavailable erro=5' in vm.clean()
            assert b'KERNEL PANIC' not in vm.clean() and vm.monitor.execute('query-status')['running']
            absent_log = vm.log
        results.append({'mode': mode, 'present': False, 'machine': 'q35,i8042=off', 'passed': True,
                        'limits': 'Real controller absence also removes PS/2 keyboard; AUX-only absence with preserved keyboard is covered by host protocol tests.',
                        'log': str(absent_log), 'log_sha256': sha(absent_log)})
        assert identity == {p: sha(p) for p in identity} and image_sha == sha(image)
        print(f'OK: mouse/{mode}/absent: real i8042 disabled, unavailable catalog, bounded probe and live kernel', flush=True)
    report.write_text(json.dumps({'passed': True, 'artifacts': identity, 'mouse_iso_sha256': image_sha, 'results': results}, indent=2) + '\n')


if __name__ == '__main__':
    main()
