"""Exercise software cursor on the real framebuffer; compare PPM pixels to CPU sprites."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import subprocess
import time

spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
state_pattern = re.compile(r'Cursor (?:ready|state): type=(\d+) visible=(\d+) x=(\d+) y=(\d+) buttons=(\d+) hx=(\d+) hy=(\d+) phase=(\d+) scene=(\d+) frame=(\d+)\r?\n')
keys = ('type', 'visible', 'x', 'y', 'buttons', 'hx', 'hy', 'phase', 'scene', 'frame')


def states(vm, start=0):
    return [dict(zip(keys, map(int, match.groups()))) for match in state_pattern.finditer(vm.clean(start).decode(errors='replace'))]


def expected_pixels(state, atlas):
    result = bytearray()
    for y in range(48):
        for x in range(64):
            bg = (0x505860 if state['scene'] else 0x39404a) if 16 <= x < 48 and 12 <= y < 36 else (0x1b1e23 if (x // 8 + y // 8) & 1 else 0x272b32)
            rgb = [(bg >> shift) & 255 for shift in (16, 8, 0)]
            sx, sy = x - state['x'] + state['hx'], y - state['y'] + state['hy']
            if state['visible'] and 0 <= sx < 24 and 0 <= sy < 24:
                offset = ((state['type'] * 8 + state['phase']) * 576 + sy * 24 + sx) * 4
                blue, green, red, alpha = atlas[offset:offset + 4]
                rgb = [(ink * alpha + background * (255 - alpha) + 127) // 255 for ink, background in zip((red, green, blue), rgb)]
            result.extend(rgb)
    return bytes(result)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--prepare-only', action='store_true')
    args = parser.parse_args()
    Path('build').mkdir(exist_ok=True)
    config = Path('build/limine-cursor.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    cmdline: selftest=cursor\n')
    image = Path('build/nexusos-cursor.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    if args.prepare_only:
        print(image)
        return
    report = Path('build/cursor-check.json')
    report.unlink(missing_ok=True)
    kernel, image_sha = sha('build/kernel.elf'), sha(image)
    atlas = subprocess.check_output(['build/tests/cursor', '--atlas'])
    assert len(atlas) == 7 * 8 * 24 * 24 * 4
    results = []
    for mode in ('bios', 'uefi'):
        screenshots, observed = [], []
        with module.TerminalVM(mode, 'cursor', iso=image, expect_prompt=False) as vm:
            vm.wait(lambda: bool(states(vm)), 'cursor ready')
            current = states(vm)[-1]

            def screenshot(state, animated=False):
                path = Path(f'build/cursor-{mode}-{len(screenshots)}.ppm').resolve()
                for attempt in range(4):
                    vm.monitor.execute('screendump', {'filename': str(path)})
                    magic, dimensions, maximum, pixels = path.read_bytes().split(b'\n', 3)
                    width, height = map(int, dimensions.split())
                    assert magic == b'P6' and maximum == b'255' and width >= 64 and height >= 48
                    assert len(pixels) == width * height * 3
                    viewport = b''.join(pixels[y * width * 3:y * width * 3 + 64 * 3] for y in range(48))
                    phases = range(8) if animated else (state['phase'],)
                    if any(viewport == expected_pixels({**state, 'phase': phase}, atlas) for phase in phases):
                        screenshots.append({'path': str(path.relative_to(Path.cwd())), 'sha256': sha(path), 'state': state, 'animated': animated})
                        return
                    assert animated, f'{mode}: pixel mismatch for {state}'
                    time.sleep(.03)  # A software-copy frame can be sampled mid-copy; no vblank guarantee.
                raise AssertionError(f'{mode}: no complete wait-cursor image sampled')

            def action(events, expected):
                nonlocal current
                start = len(vm.log.read_bytes())
                vm.monitor.execute('input-send-event', {'events': events})
                vm.wait(lambda: any(all(row[k] == value for k, value in expected.items()) for row in states(vm, start)), str(expected))
                current = next(row for row in states(vm, start) if all(row[k] == value for k, value in expected.items()))
                observed.append(current)
                return current

            def key(char, expected):
                return action([{'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': char}}} for down in (True, False)], expected)

            def move(dx, dy, x, y):
                return action([{'type': 'rel', 'data': {'axis': 'x', 'value': dx}},
                               {'type': 'rel', 'data': {'axis': 'y', 'value': dy}}], {'x': x, 'y': y})

            screenshot(current)
            screenshot(move(-31, -23, 32, 24))
            for button, mask in (('left', 1), ('right', 2), ('middle', 4)):
                for down in (True, False):
                    action([{'type': 'btn', 'data': {'down': down, 'button': button}}], {'buttons': mask if down else 0})
            for index in range(1, 6):
                screenshot(key(str(index + 1), {'type': index}))
            screenshot(key('k', {'hx': 0, 'hy': 0}))
            screenshot(key('d', {'hx': 11, 'hy': 11}))
            screenshot(key('u', {'scene': 1}))
            screenshot(key('h', {'visible': 0}))
            move(7, 5, 39, 29)
            action([{'type': 'btn', 'data': {'down': True, 'button': 'left'}}], {'buttons': 1, 'visible': 0})
            screenshot(key('r', {'visible': 1, 'x': 39, 'y': 29, 'buttons': 1}))
            action([{'type': 'btn', 'data': {'down': False, 'button': 'left'}}], {'buttons': 0})
            screenshot(key('1', {'type': 0, 'hx': 2, 'hy': 2}))
            for dx, dy, x, y in ((127, 127, 63, 47), (-127, -127, 0, 0), (127, 0, 63, 0), (-127, 127, 0, 47)):
                screenshot(move(dx, dy, x, y))
            move(32, -23, 32, 24)
            wait_start = len(vm.log.read_bytes())
            key('7', {'type': 6})
            vm.wait(lambda: len({row['phase'] for row in states(vm, wait_start) if row['type'] == 6}) >= 2, 'animated wait cursor')
            current = states(vm)[-1]
            screenshot(current, animated=True)
            screenshot(key('h', {'visible': 0}))
            vm.chord('f12')
            vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'restored terminal')
            done = re.search(rb'Cursor done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+)', vm.clean())
            assert done and done[1] == done[2] and done[3] == done[4]
            vm.command('echo cursor-terminal-ok', 'cursor-terminal-ok')
            vm.command('keymap abnt2', 'ABNT2')
            vm.command('echo ação', 'ação')
            vm.command('keymap us', 'US')
            vm.shutdown()
            results.append({'mode': mode, 'passed': True, 'states': observed, 'screenshots': screenshots,
                            'pmm_before': int(done[1]), 'pmm_after': int(done[2]), 'heap_before': int(done[3]), 'heap_after': int(done[4]),
                            'log': str(vm.log), 'log_sha256': sha(vm.log)})
        assert kernel == sha('build/kernel.elf') and image_sha == sha(image)
        print(f'OK: cursor/{mode}: {len(screenshots)} exact viewport captures, mouse/buttons, styles/hotspots, no trails, wait animation, memory and restored US/ABNT2 terminal', flush=True)
    report.write_text(json.dumps({'passed': True, 'kernel_sha256': kernel, 'iso_sha256': image_sha,
                                 'sprite_atlas_sha256': hashlib.sha256(atlas).hexdigest(), 'viewport': [64, 48], 'results': results}, indent=2) + '\n')


if __name__ == '__main__':
    main()
