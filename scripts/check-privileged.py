"""Check actual kernel text: privileged instructions belong to arch/ objects."""
from pathlib import Path
import argparse
import re
import subprocess

PRIVILEGED = {"cli", "sti", "hlt", "lgdt", "lidt", "lldt", "ltr", "invlpg", "invlpga",
              "invept", "invvpid", "rdmsr", "wrmsr", "swapgs", "clts", "lmsw", "wbinvd",
              "invd", "xsetbv", "sysret", "sysretq", "iret", "iretd", "iretq",
              "in", "out", "ins", "insb", "insw", "insd", "outs", "outsb", "outsw", "outsd"}
PREFIXES = {"data16", "addr32", "rep", "repz", "repnz", "lock", "bnd", "notrack"}

def violations(root):
    root = Path(root)
    objects = sorted(root.rglob("*.o"))
    if not objects:
        raise ValueError(f"No kernel objects in {root}")
    errors = []
    for path in objects:
        if path.relative_to(root).parts[0] == "arch":
            continue
        disassembly = subprocess.check_output(["objdump", "-d", "--no-show-raw-insn", "-Mintel", str(path)], text=True)
        for line in disassembly.splitlines():
            match = re.match(r"\s*[0-9a-f]+:\s+(.+)", line)
            if not match:
                continue
            instruction = match[1].split("#", 1)[0]
            words = instruction.split()
            while words and words[0] in PREFIXES:
                words.pop(0)
            if words and (words[0] in PRIVILEGED or
                          words[0] == "mov" and re.search(r"\b(?:cr|dr)[0-9]+\b", instruction)):
                errors.append(f"{path}: {instruction}")
    return len(objects), errors

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--objects", default="build/x86_64/obj")
    args = parser.parse_args()
    count, errors = violations(args.objects)
    if errors:
        raise SystemExit("Privileged instructions outside architecture:\n" + "\n".join(errors))
    print(f"OK: {count} kernel objects; privileged instructions isolated in arch/")
