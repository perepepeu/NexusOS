"""Compile privileged instructions, disassemble them, never execute them."""
from pathlib import Path
import importlib.util
import shutil
import subprocess
import tempfile

spec = importlib.util.spec_from_file_location("privileged", "scripts/check-privileged.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
with tempfile.TemporaryDirectory(prefix="nexus-privileged-") as directory:
    root = Path(directory)
    generic = root / "kernel/probe.o"
    generic.parent.mkdir()
    source = root / "probe.s"
    for instruction in ("cli", "sti", "hlt", "mov %cr3,%rax", "inb $0x64,%al"):
        source.write_text(".text\n.global probe\nprobe:\n " + instruction + "\n ret\n")
        subprocess.run(["gcc", "-c", str(source), "-o", str(generic)], check=True)
        assert module.violations(root)[1], instruction
    native = root / "arch/x86_64/probe.o"
    native.parent.mkdir(parents=True)
    shutil.copyfile(generic, native)
    source.write_text(".text\n.global probe\nprobe:\n xor %eax,%eax\n ret\n")
    subprocess.run(["gcc", "-c", str(source), "-o", str(generic)], check=True)
    count, errors = module.violations(root)
    assert count == 2 and not errors
print("OK: real opcode isolation, privileged instructions rejected outside arch/ and ordinary code accepted")
