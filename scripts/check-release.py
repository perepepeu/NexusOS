"""Valida o artefato final com no maximo duas VMs em paralelo."""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import argparse
from threading import Lock

parser=argparse.ArgumentParser()
parser.add_argument("--resume",action="store_true",help="Reuse completed suites only for the same ISO and unchanged test inputs")
parser.add_argument("--jobs",type=int,choices=(1,2),default=2,help="Maximum simultaneous QEMU suites")
options=parser.parse_args()

suites = [
    ("gdb", ["scripts/check-gdb.py"]),
    ("basics", ["scripts/check-basics.py"]),
    ("devices", ["scripts/check-devices.py"]),
    ("graphics-present", ["scripts/check-graphics-present.py"]),
    ("mouse", ["scripts/check-mouse.py"]),
    ("cursor", ["scripts/check-cursor.py"]),
    ("graphics-resources", ["scripts/check-graphics-resources.py"]),
    ("gui-ipc", ["scripts/check-gui-ipc.py"]),
    ("windows", ["scripts/check-windows.py"]),
    ("compositor", ["scripts/check-compositor.py"]),
    ("libgui", ["scripts/check-libgui.py"]),
    ("desktop", ["scripts/check-desktop.py"]),
    ("terminal-modern", ["scripts/check-terminal-modern.py"]),
    ("terminal-settings", ["scripts/check-terminal-settings.py"]),
    ("terminal-ui", ["scripts/check-terminal-ui.py"]),
    ("keyboard-layouts", ["scripts/check-keyboard-layouts.py"]),
    ("fs-integration", ["scripts/check-fs-integration.py"]),
    ("fs-syscalls", ["scripts/check-fs-syscalls.py"]),
    ("fat32-write", ["scripts/check-fat32-write.py"]),
    ("fat32", ["scripts/check-fat32.py"]),
    ("ramfs", ["scripts/check-ramfs.py"]),
    ("vfs", ["scripts/check-vfs.py"]),
    ("storage", ["scripts/check-storage.py"]),
    ("diagnostics", ["scripts/check-kernel.py", "--diagnostics"]),
    ("scheduler", ["scripts/check-kernel.py", "--scheduler"]),
    ("user", ["scripts/check-kernel.py", "--user", "--quick"]),
    ("syscalls", ["scripts/check-kernel.py", "--syscalls", "--quick"]),
    ("elf", ["scripts/check-kernel.py", "--elf", "--quick"]),
    ("processes", ["scripts/check-kernel.py", "--processes", "--quick"]),
    ("memtest", ["scripts/check-kernel.py", "--memtest", "--quick"]),
    ("normal", ["scripts/check-kernel.py"]),
    ("terminal", ["scripts/check-kernel.py", "--terminal", "--quick"]),
    ("power", ["scripts/check-power.py"]),
    ("nmi", ["scripts/check-nmi.py"]),
    ("time", ["scripts/check-time.py"]),
    ("memory-hal", ["scripts/check-kernel.py", "--vmm", "--quick"]),
]
report = Path("build/release-check.json")
Path("build").mkdir(exist_ok=True)
# Um resultado antigo nao pode ser confundido com a validacao deste build.
if report.exists(): report.unlink()
image = Path("build/nexusos.iso")
image_hash = hashlib.sha256(image.read_bytes()).hexdigest()
version = Path("VERSION").read_text().strip()
checkpoint=Path("build/release-progress.json")
artifact_paths=[Path("build/kernel.elf"),image,Path("build/x86_64/kernel.elf"),Path("build/x86_64/nexusos.iso"),*sorted(Path("build/user").glob("*.elf")),*sorted(Path("build/x86_64/user").glob("*.elf"))]
artifacts={str(path):hashlib.sha256(path.read_bytes()).hexdigest() for path in artifact_paths}
for native in [Path("build/x86_64/kernel.elf"),Path("build/x86_64/nexusos.iso"),*Path("build/x86_64/user").glob("*.elf")]:
    public=Path("build")/native.relative_to("build/x86_64")
    if artifacts[str(native)]!=artifacts.get(str(public)):raise RuntimeError(f"Native/public artifacts differ: {native}")
identity={"version":version,"iso_sha256":image_hash,"artifacts":artifacts}
completed={};checkpoint_lock=Lock()
if options.resume and checkpoint.exists():
    saved=json.loads(checkpoint.read_text())
    if all(saved.get(key)==value for key,value in identity.items()):completed=saved.get("completed",{})
def fingerprint(args):
    paths={Path(args[0]),Path(__file__),Path("scripts/check-power.py"),Path("scripts/build-iso.sh"),Path("boot/limine.conf")}
    paths.update(Path("build/user").glob("*.elf"))
    paths.update(Path("build/x86_64/user").glob("*.elf"))
    paths.update(Path("mk").rglob("*.mk"))
    paths.update((Path("Makefile"),Path("toolchain.mk"),Path("scripts/check-elf-arch.py")))
    if args[0] in ("scripts/check-nmi.py","scripts/check-time.py","scripts/check-devices.py","scripts/check-graphics-present.py","scripts/check-mouse.py","scripts/check-cursor.py","scripts/check-graphics-resources.py","scripts/check-gui-ipc.py","scripts/check-windows.py"):
        paths.add(Path("scripts/terminal-vm.py"))
    if args[0]=="scripts/check-cursor.py":paths.update((Path("tests/cursor_test.c"),Path("build/tests/cursor")))
    if args[0]=="scripts/check-compositor.py":paths.update((Path("scripts/terminal-vm.py"),Path("scripts/check-windows.py")))
    if args[0]=="scripts/check-libgui.py":paths.update((Path("scripts/terminal-vm.py"),Path("scripts/check-windows.py"),Path("scripts/check-compositor.py"),Path("build/x86_64/user/libgui.a")))
    if args[0]=="scripts/check-desktop.py":paths.add(Path("scripts/terminal-vm.py"))
    if args[0] in ("scripts/check-terminal-modern.py","scripts/check-terminal-settings.py"):
        paths.update((Path("scripts/terminal-vm.py"),Path("locales/commands.tsv"),Path("fonts/terminus/ter-u16n.bdf")))
    digest=hashlib.sha256()
    for path in sorted(paths):digest.update(str(path).encode()+b"\0"+path.read_bytes())
    return digest.hexdigest()

def run_suite(item):
    name, args = item
    log = Path(f"build/release-check-{name}.log")
    signature=fingerprint(args)
    with checkpoint_lock:
        previous=completed.get(name)
        if previous and previous.get("fingerprint")==signature and log.exists() and previous.get("log_sha256")==hashlib.sha256(log.read_bytes()).hexdigest():
            print(f"OK: release/{name} (same tested artifact)",flush=True)
            return previous
    print(f"INICIANDO: {name}; log: {log}", flush=True)
    with log.open("wb") as output:
        result = subprocess.run([sys.executable, *args], stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(f"Suite {name} falhou; consulte {log}")
    if fingerprint(args)!=signature:raise RuntimeError(f"Test inputs changed during suite {name}")
    record={"suite":name,"command":args,"log":str(log),"passed":True,"fingerprint":signature,"log_sha256":hashlib.sha256(log.read_bytes()).hexdigest()}
    with checkpoint_lock:
        completed[name]=record
        temporary=checkpoint.with_suffix(".tmp")
        temporary.write_text(json.dumps({**identity,"completed":completed},indent=2)+"\n")
        temporary.replace(checkpoint)
    print(f"OK: release/{name}", flush=True)
    return record

results = []
with ThreadPoolExecutor(max_workers=options.jobs) as pool:
    pending = [pool.submit(run_suite, item) for item in suites]
    try:
        for future in as_completed(pending): results.append(future.result())
    except Exception:
        for future in pending: future.cancel()
        raise
if {str(path):hashlib.sha256(path.read_bytes()).hexdigest() for path in artifact_paths} != artifacts or Path("VERSION").read_text().strip() != version:
    raise RuntimeError("ISO/VERSION alterados durante a validacao")
report.write_text(json.dumps({**identity,"jobs":options.jobs,
    "suites": sorted(results, key=lambda item: item["suite"])}, indent=2) + "\n")
print(f"OK: release {version}; SHA256 da ISO: {image_hash}; resultado: {report}", flush=True)
