"""Verify monotonic uptime, logical one-second waits and localized source info."""
from pathlib import Path
import importlib.util
import json
import re
import time
spec = importlib.util.spec_from_file_location("terminal_vm", Path(__file__).with_name("terminal-vm.py"))
vm_module = importlib.util.module_from_spec(spec); spec.loader.exec_module(vm_module)
results = []
for mode in ("bios", "uefi"):
    with vm_module.TerminalVM(mode, "time") as vm:
        def uptime():
            text = vm.command("uptime")
            match = re.search(r"Uptime: (\d+)\.(\d\d)s", text)
            assert match, text
            return int(match[1]) + int(match[2]) / 100
        previous = uptime(); started = time.monotonic(); time.sleep(2)
        current = uptime(); elapsed = time.monotonic() - started
        error = abs((current - previous) - elapsed) / elapsed
        assert current > previous and error < .20, (mode, previous, current, elapsed)
        vm.command("sched", "PIT: 100 Hz")
        vm.command("sysinfo", "Timer: PIT 100 Hz")
        started = time.monotonic(); vm.command("top", "amostra concluida")
        sample = time.monotonic() - started
        assert .8 <= sample <= 10, (mode, sample)
        assert uptime() >= current
        vm.command("lang en-US", "Language: en-US")
        vm.command("sched", "PIT: 100 Hz"); vm.command("sysinfo", "Keyboard: PS/2")
        vm.command("lang pt-BR", "Idioma: pt-BR")
        results.append({"mode": mode, "passed": True, "timer_error_fraction": error, "top_wall_seconds": sample})
        print(f"OK: time/{mode}: uptime, 100 Hz logical time, one-second sleep and localized timer info.", flush=True)
Path("build/time-results.json").write_text(json.dumps(results, indent=2) + "\n")
