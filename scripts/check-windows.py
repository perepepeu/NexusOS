"""Exercise window policy, real IPC clients and diagnostic framebuffer preview."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import subprocess
import struct
import zlib
spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
snapshot_re = re.compile(r'Windows snapshot: serial=(\d+) focus=(\d+) count=(\d+) x=(\d+) y=(\d+)\r?\n(.*?)Windows snapshot end\.', re.S)
row_re = re.compile(r'Window: z=(\d+) slot=(\d+) id=(\d+) endpoint=(\d+) pid=(\d+) x=(\d+) y=(\d+) w=(\d+) h=(\d+) state=(\d+) icon=(\d+) title=([^\r\n]*)')


def snapshots(vm):
    result = []
    for match in snapshot_re.finditer(vm.clean().decode(errors='replace')):
        serial, focus, count, x, y = map(int, match.groups()[:5])
        rows = []
        for row in row_re.finditer(match[6]):
            data = dict(zip(('z', 'slot', 'id', 'endpoint', 'pid', 'x', 'y', 'w', 'h', 'state', 'icon'), map(int, row.groups()[:11])))
            data['title'] = row[12]
            rows.append(data)
        assert len(rows) == count
        result.append({'serial': serial, 'focus': focus, 'count': count, 'x': x, 'y': y, 'windows': rows})
    return result


def png(path, pixels):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    rows = b''.join(b'\0' + pixels[y*640*3:(y+1)*640*3] for y in range(480))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 640, 480, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--prepare-only', action='store_true')
    args = parser.parse_args()
    config = Path('build/limine-windows.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    module_path: boot():/boot/programs/window-probe.elf\n    module_string: window-probe\n    cmdline: selftest=windows\n')
    image = Path('build/nexusos-windows.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    if args.prepare_only:
        print(image)
        return
    report = Path('build/windows-check.json')
    report.unlink(missing_ok=True)
    artifacts = {str(p): sha(p) for p in (image, Path('build/kernel.elf'), Path('build/x86_64/user/window-probe.elf'))}
    results = []
    for mode in ('bios', 'uefi'):
        captures, observed = [], []
        with module.TerminalVM(mode, 'windows', iso=image, expect_prompt=False) as vm:
            def current():
                rows = snapshots(vm)
                return rows[-1] if rows else None

            def wait(predicate, label):
                vm.wait(lambda: bool(current()) and predicate(current()), label)
                row = current()
                observed.append(row)
                return row

            state = wait(lambda s: s['count'] == 2 and any(w['title'].startswith('Terminal —') for w in s['windows']) and any(w['title'].startswith('Arquivos —') and w['icon'] == 1 for w in s['windows']), 'two independent titled windows')
            a = next(w['id'] for w in state['windows'] if w['title'].startswith('Terminal'))
            b = next(w['id'] for w in state['windows'] if w['title'].startswith('Arquivos'))
            assert a != b and len({w['pid'] for w in state['windows']}) == 2

            def window(wid):
                return next(w for w in current()['windows'] if w['id'] == wid)

            def move(x, y):
                while current()['x'] != x or current()['y'] != y:
                    before = current()
                    dx = max(-100, min(100, x-before['x']))
                    dy = max(-100, min(100, y-before['y']))
                    nx, ny = before['x']+dx, before['y']+dy
                    vm.monitor.execute('input-send-event', {'events': [
                        {'type': 'rel', 'data': {'axis': 'x', 'value': dx}},
                        {'type': 'rel', 'data': {'axis': 'y', 'value': dy}}]})
                    wait(lambda s: s['x'] == nx and s['y'] == ny, 'pointer position')
                return current()

            def button(down):
                start = current()['serial']
                vm.monitor.execute('input-send-event', {'events': [{'type': 'btn', 'data': {'down': down, 'button': 'left'}}]})
                return wait(lambda s: s['serial'] > start, 'button transition')

            def click(x, y):
                move(x, y)
                button(True)
                button(False)

            def screenshot(label):
                state = current()
                path = Path(f'build/windows-{mode}-{label}.ppm').resolve()
                vm.monitor.execute('screendump', {'filename': str(path)})
                magic, dims, maximum, raw = path.read_bytes().split(b'\n', 3)
                width, height = map(int, dims.split())
                assert magic == b'P6' and maximum == b'255' and width >= 640 and height >= 480
                view = b''.join(raw[y*width*3:y*width*3+640*3] for y in range(480))
                checked = 0
                # Exact interior pixels are independent of font/AA algorithms.
                for y in range(40, 432, 16):
                    for x in range(16, 640, 16):
                        if state['x']-12 <= x <= state['x']+24 and state['y']-12 <= y <= state['y']+24:
                            continue
                        expected = 0x15191f
                        skip = False
                        for w in reversed(state['windows']):
                            if w['state'] != 1 and w['x'] <= x < w['x']+w['w'] and w['y'] <= y < w['y']+w['h']:
                                if min(x-w['x'], w['x']+w['w']-1-x, y-w['y'], w['y']+w['h']-1-y) < 12 or y-w['y'] < 30:
                                    skip = True
                                expected = 0x272b32 if w['id'] == state['focus'] else 0x1e2228
                                break
                        if not skip:
                            at = (y*640+x)*3
                            assert view[at:at+3] == expected.to_bytes(3, 'big'), (mode, label, x, y, hex(expected), view[at:at+3])
                            checked += 1
                assert checked > 100
                image_path = Path(f'build/windows-{mode}-{label}.png')
                png(image_path, view)
                captures.append({'label': label, 'path': str(image_path), 'sha256': sha(image_path), 'exact_interior_pixels': checked, 'state': state})

            screenshot('initial')
            w = window(a)
            click(w['x']+12, w['y']+80)
            wait(lambda s: s['focus'] == a and s['windows'][-1]['id'] == a, 'raise/focus inactive window')
            w = window(a)
            start_x, start_y = w['x'], w['y']
            move(start_x+110, start_y+14)
            button(True)
            move(start_x+270, start_y+94)
            button(False)
            wait(lambda s: window(a)['x'] == start_x+160 and window(a)['y'] == start_y+80, 'title drag')
            screenshot('dragged')
            w = window(a)
            old_width, old_height = w['w'], w['h']
            x, y = w['x']+w['w']-4, w['y']+w['h']-4
            move(x, y)
            button(True)
            move(x+70, y+40)
            button(False)
            wait(lambda s: window(a)['w'] == old_width+70 and window(a)['h'] == old_height+40, 'corner resize')
            screenshot('resized')
            saved = dict(window(a))
            click(saved['x']+40, saved['y']+14)
            wait(lambda s: window(a)['state'] == 1 and s['focus'] == b, 'minimize/refocus')
            screenshot('minimized')
            index = next(i for i, w in enumerate(sorted(current()['windows'], key=lambda w: w['slot'])) if w['id'] == a)
            click(24+index*40, 454)
            wait(lambda s: window(a)['state'] == 0 and s['focus'] == a, 'restore through associated icon')
            assert all(window(a)[k] == saved[k] for k in ('x', 'y', 'w', 'h'))
            click(saved['x']+62, saved['y']+14)
            wait(lambda s: window(a)['state'] == 2 and window(a)['w'] == 640 and window(a)['h'] == 432, 'maximize to workarea')
            screenshot('maximized')
            click(62, 14)
            wait(lambda s: window(a)['state'] == 0, 'restore maximized geometry')
            assert all(window(a)[k] == saved[k] for k in ('x', 'y', 'w', 'h'))
            vm.chord('a')
            wait(lambda s: window(a)['title'].endswith('tecla A'), 'focused app updates its own title')
            assert not window(b)['title'].endswith('tecla A')
            screenshot('restored')
            vm.chord('f9')
            wait(lambda s: s['count'] == 1 and s['windows'][0]['id'] == a, 'dead process windows removed')
            screenshot('process-cleanup')
            w = window(a)
            click(w['x']+18, w['y']+14)
            vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'restored terminal')
            done = re.search(rb'Windows done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+) snapshots=(\d+)', vm.clean())
            assert done and done[1] == done[2] and done[3] == done[4]
            vm.command('echo windows-ok', 'windows-ok')
            vm.command('keymap abnt2', 'ABNT2')
            vm.command('echo ação', 'ação')
            vm.command('keymap us', 'US')
            vm.command('lang en-US', 'Language: en-US')
            vm.command('heap', 'Heap integrity: OK.')
            vm.shutdown()
            results.append({'mode': mode, 'passed': True, 'captures': captures, 'observed': observed,
                            'pmm_before': int(done[1]), 'pmm_after': int(done[2]), 'heap_before': int(done[3]), 'heap_after': int(done[4]),
                            'serial_log': str(vm.log), 'log_sha256': sha(vm.log)})
        assert artifacts == {p: sha(p) for p in artifacts}
        print(f'OK: windows/{mode}: drag/resize/focus/Z/buttons/restore/Dock association, Ring3 title input, process cleanup, {len(captures)} pixel-checked captures and restored terminal', flush=True)
    with module.TerminalVM('bios', 'windows-exit', iso=image, expect_prompt=False) as vm:
        vm.wait(lambda: bool(snapshots(vm)) and snapshots(vm)[-1]['count'] == 2, 'two live windows before emergency exit')
        vm.chord('f12')
        vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'F12 restored terminal')
        done = re.search(rb'Windows done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+)', vm.clean())
        assert done and done[1] == done[2] and done[3] == done[4]
        vm.command('echo windows-exit-ok', 'windows-exit-ok')
        vm.shutdown()
        emergency_exit = {'mode': 'bios', 'passed': True, 'live_windows': 2, 'pmm_before': int(done[1]), 'pmm_after': int(done[2]),
                          'heap_before': int(done[3]), 'heap_after': int(done[4]), 'serial_log': str(vm.log), 'log_sha256': sha(vm.log)}
    assert artifacts == {p: sha(p) for p in artifacts}
    print('OK: windows/F12: two live apps terminated, display/input/resources restored', flush=True)
    report.write_text(json.dumps({'passed': True, 'artifacts_sha256': artifacts, 'viewport': [640, 480], 'results': results, 'emergency_exit': emergency_exit,
                                 'limits': 'Portable manager tested by diagnostic kernel supervisor and two independent Ring3 apps. Diagnostic icon selector, not a full Dock. No shared application surfaces/compositor or automatic GUI boot.'}, indent=2, ensure_ascii=False) + '\n')


if __name__ == '__main__':
    main()
