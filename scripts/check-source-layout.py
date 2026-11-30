"""Enforce the stage-2 boundary between generic sources and x86 internals."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
errors = []
private = root / "arch/x86_64/include"
public_roots = [root / name for name in (
    "kernel/include", "hal/include", "boot/limine/include", "platform/pc/include", "gui/include"
)]
for folder in ("kernel", "hal", "drivers", "platform", "boot", "gui"):
    for path in (root / folder).rglob("*"):
        if path.suffix not in (".c", ".h", ".asm") or path.name == "limine.h":
            continue
        relative = path.relative_to(root)
        if path.suffix == ".asm":
            errors.append(f"{relative}: Assembly must live under arch/")
        for number, line in enumerate(path.read_text().splitlines(), 1):
            match = re.match(r'\s*#\s*include\s*[<"]([^>"]+)', line)
            if match:
                name = match[1]
                if folder != "boot" and name in ("boot/limine.h", "boot/limine_adapter.h"):
                    errors.append(f"{relative}:{number}: boot protocol include outside adapter: {name}")
                include_path = Path(name)
                suspicious = include_path.is_absolute() or ".." in include_path.parts
                candidates = [path.parent / name, *(base / name for base in public_roots)]
                if name.startswith("arch/") or (suspicious and any(
                    p.resolve().is_relative_to(private) for p in candidates
                )):
                    errors.append(f"{relative}:{number}: private architecture include: {name}")
            # Empty inline asm is a compiler barrier, not a CPU instruction.
            if re.search(r'\b(?:__asm__|__asm|asm)\b\s*(?:volatile\s*)?\(\s*"[^"\s]', line):
                errors.append(f"{relative}:{number}: CPU instructions must live under arch/")
            if folder != "boot" and re.search(r'\b(?:struct\s+limine_\w+|LIMINE_\w+)\b', line):
                errors.append(f"{relative}:{number}: boot protocol type/constant outside adapter")
for path in (root / "user/include").rglob("*.h"):
    for number, line in enumerate(path.read_text().splitlines(), 1):
        if re.search(r'\b(?:__asm__|__asm|asm)\b\s*(?:volatile\s*)?\(\s*"[^"\s]', line):
            errors.append(f"{path.relative_to(root)}:{number}: userspace CPU instructions must live under user/arch/")
boundaries={
    "kernel/power.c":r'\b(?:inb|inw|outb|outw|platform_power_s5|hal_machine_reboot)\s*\(',
    "kernel/hal_power.c":r'\b(?:inb|inw|outb|outw|platform_power_s5|hal_machine_reboot)\s*\(',
    "kernel/keyboard.c":r'\b(?:inb|inw|inl|outb|outw|outl)\s*\(',
    "kernel/mouse.c":r'\b(?:inb|inw|inl|outb|outw|outl)\s*\(',
    "kernel/mouse_core.c":r'\b(?:inb|inw|inl|outb|outw|outl)\s*\(',
    "kernel/terminal.c":r'\b(?:inb|inw|inl|outb|outw|outl)\s*\(',
    "kernel/console.c":r'\b(?:boot_framebuffer|boot_video|BOOT_FRAMEBUFFER_RGB)\b',
    "drivers/storage/ata_runtime.c":r'\b0x(?:cf8|cfc)\b',
}
for filename,pattern in boundaries.items():
    if re.search(pattern,(root/filename).read_text()):errors.append(f"{filename}: device boundary violation")
# Filesystem and text/UI policy must never acquire hardware transports.
subsystems=("vfs", "ramfs", "bootfs", "fat32", "settings", "font", "psf2",
            "renderer", "grapheme", "utf8", "completion", "shell", "table", "terminal_view", "devices",
            "graphics_text", "graphics_assets", "graphics_resources", "gui_ipc")
transport=re.compile(r'\b(?:in[bwl]|out[bwl]|hal_io_\w+|hal_mmio_\w+)\s*\(')
for path in (root/"kernel").glob("*.c"):
    if any(path.stem==name or path.stem.startswith(name+"_") for name in subsystems):
        for number,line in enumerate(path.read_text().splitlines(),1):
            if transport.search(line):errors.append(f"{path.relative_to(root)}:{number}: hardware transport in generic subsystem")
if errors:
    raise SystemExit("\n".join(errors))
print("OK: generic sources have no private x86 includes or inline CPU instructions.")
