"""Ring 3 GUI IPC, physical PS/2 input, blocking deadlines and cleanup."""
from pathlib import Path
import hashlib
import importlib.util
import json
import re
import subprocess
import time
spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    report = Path('build/gui-ipc-check.json')
    report.unlink(missing_ok=True)
    config = Path('build/limine-gui-ipc.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    module_path: boot():/boot/programs/ipc-probe.elf\n    module_string: ipc-probe\n    cmdline: selftest=gui-ipc\n')
    image = Path('build/nexusos-gui-ipc.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    artifacts = {str(p): sha(p) for p in (image, Path('build/kernel.elf'), Path('build/x86_64/user/ipc-probe.elf'))}
    results = []
    for mode in ('bios', 'uefi'):
        with module.TerminalVM(mode, 'gui-ipc', iso=image, expect_prompt=False) as vm:
            for client in (1, 2):
                vm.wait(lambda: f'GUI IPC input ready: client={client} '.encode() in vm.clean(), f'focused Ring 3 client {client}')
                vm.chord('a')
                vm.monitor.execute('input-send-event', {'events': [
                    {'type': 'rel', 'data': {'axis': 'x', 'value': 11}},
                    {'type': 'rel', 'data': {'axis': 'y', 'value': 7}}]})
                time.sleep(.05)
                for down in (True, False):
                    vm.monitor.execute('input-send-event', {'events': [{'type': 'btn', 'data': {'down': down, 'button': 'left'}}]})
                    time.sleep(.05)
                vm.monitor.execute('input-send-event', {'events': [
                    {'type': 'btn', 'data': {'down': down, 'button': 'wheel-down'}} for down in (True, False)]})
            vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'restored terminal')
            text = vm.clean().decode(errors='replace')
            assert text.count('GUI-USER-OK') == 2
            frames = re.search(r'GUI IPC: two Ring3 clients, 14 requests, physical key/move/button/wheel, timed/blocking wait, kill/disconnect and frames=(\d+) OK\.', text)
            cleanup = re.search(r'GUI IPC: PMM=(\d+)->(\d+) heap=(\d+)->(\d+); queues cleared, input returned to terminal\.', text)
            assert frames and int(frames[1]) >= 2 and cleanup, text[-7000:]
            before, after, hb, ha = map(int, cleanup.groups())
            assert before == after and hb == ha
            vm.command('echo gui-ipc-ok', 'gui-ipc-ok')
            vm.command('keymap abnt2', 'ABNT2')
            vm.command('echo ação', 'ação')
            vm.command('keymap us', 'US')
            vm.command('lang en-US', 'Language: en-US')
            vm.command('heap', 'Heap integrity: OK.')
            vm.shutdown()
            results.append({'mode': mode, 'passed': True, 'ring3_clients': 2, 'requests': 14,
                            'offscreen_animation_frames': int(frames[1]), 'pmm_before': before, 'pmm_after': after,
                            'heap_before': hb, 'heap_after': ha, 'serial_log': str(vm.log), 'log_sha256': sha(vm.log)})
        assert artifacts == {p: sha(p) for p in artifacts}
        print(f'OK: gui-ipc/{mode}: two isolated Ring3 clients, PS/2 events, deadlines, concurrent offscreen frames and cleanup', flush=True)
    report.write_text(json.dumps({'passed': True, 'artifacts_sha256': artifacts, 'results': results,
                                 'limits': 'Supervisor in kernel; two independent test apps in Ring 3. Animation renders offscreen 64x48, not a desktop or window manager.'}, indent=2) + '\n')


if __name__ == '__main__':
    main()
