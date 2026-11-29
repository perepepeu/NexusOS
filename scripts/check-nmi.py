"""Inject a real NMI via QMP and verify the fatal IST path in both firmwares."""
from pathlib import Path
import importlib.util
import json
import time

spec = importlib.util.spec_from_file_location("terminal_vm", Path(__file__).with_name("terminal-vm.py"))
vm_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vm_module)
results = []
for mode in ("bios", "uefi"):
    with vm_module.TerminalVM(mode, "nmi") as vm:
        vm.monitor.events.clear()
        vm.monitor.execute("inject-nmi")
        deadline = time.monotonic() + 20
        while b"Sistema interrompido. Reinicie a maquina." not in vm.log.read_bytes():
            if vm.process.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError(f"NMI did not reach fatal handler: {vm.log}")
            time.sleep(.03)
        text = vm.clean()
        for marker in (b"KERNEL PANIC codigo=5: NMI", b"Vetor=2 Erro=0x0", b"IST NMI ativa.", b"RAX=", b"RIP="):
            assert marker in text, (mode, marker)
        assert vm.process.poll() is None and vm.monitor.execute("query-status")["running"]
        assert not any(event.get("event") in ("RESET", "SHUTDOWN") for event in vm.monitor.events)
        results.append({"mode": mode, "passed": True, "log": str(vm.log)})
        print(f"OK: NMI/{mode}: real QMP injection, IST stack, fatal diagnostics and halted guest.", flush=True)
Path("build/nmi-results.json").write_text(json.dumps(results, indent=2) + "\n")
