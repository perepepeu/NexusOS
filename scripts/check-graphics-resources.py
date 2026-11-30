"""Exercise graphical text and VFS resources on the real software framebuffer."""
from pathlib import Path
import hashlib
import importlib.util
import json
import re
import subprocess

spec = importlib.util.spec_from_file_location('terminal_vm', Path(__file__).with_name('terminal-vm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    report = Path('build/graphics-resources-check.json')
    report.unlink(missing_ok=True)
    config = Path('build/limine-graphics-resources.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    cmdline: selftest=graphics-resources\n')
    image = Path('build/nexusos-graphics-resources.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    kernel_sha, image_sha = sha('build/kernel.elf'), sha(image)
    results = []
    for mode in ('bios', 'uefi'):
        with module.TerminalVM(mode, 'graphics-resources', iso=image) as vm:
            text = vm.clean().decode(errors='replace')
            drawing = re.search(r'Graphics resources: pt-BR hash=(\d+) en-US hash=(\d+); text/PSF/BMP/VFS/icons/controls/invalid inputs OK\.', text)
            cleanup = re.search(r'Graphics resources: PMM=(\d+)->(\d+) heap=(\d+)->(\d+) fds=(\d+)->(\d+); console/cwd/locale/framebuffer preserved\.', text)
            assert drawing and cleanup, text[-6000:]
            pt, en = map(int, drawing.groups())
            before, after, hb, ha, fb, fa = map(int, cleanup.groups())
            assert pt != en and before == after and hb == ha and fb == fa
            vm.command('echo graphics-resources-ok', 'graphics-resources-ok')
            vm.command('lang en-US', 'Language: en-US')
            vm.command('heap', 'Heap integrity: OK.')
            vm.shutdown()
            results.append({'mode': mode, 'hash_pt_BR': pt, 'hash_en_US': en,
                            'pmm_before': before, 'pmm_after': after, 'heap_before': hb, 'heap_after': ha,
                            'fds_before': fb, 'fds_after': fa, 'passed': True,
                            'serial_log': str(vm.log), 'log_sha256': sha(vm.log)})
        assert kernel_sha == sha('build/kernel.elf') and image_sha == sha(image)
        print(f'OK: graphics-resources/{mode}: Unicode, PSF2/BMP via VFS, localized controls, framebuffer restore and resource cleanup', flush=True)
    report.write_text(json.dumps({'passed': True, 'kernel_sha256': kernel_sha,
                                 'iso': str(image), 'iso_sha256': image_sha, 'viewport': [160, 160],
                                 'results': results, 'limits': 'Dedicated boot selftest; pixel assertions in kernel, two localized frames. No window server or user GUI applications.'}, indent=2) + '\n')


if __name__ == '__main__':
    main()
