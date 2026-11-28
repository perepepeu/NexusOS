"""Captured serial protocol forms: normal redraw, clear, and scrollback."""
from pathlib import Path
import importlib.util
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("terminal_vm",root/"scripts/terminal-vm.py")
vm=importlib.util.module_from_spec(spec);spec.loader.exec_module(vm)
prompt=vm.TerminalVM.prompt
live=b"\r\x1b[2Knexus:/> \r\x1b[9C"
assert prompt.search(b"\r\n"+live)
assert prompt.search(b"\r\n\x1b[2J\x1b[H"+live)
assert not prompt.search(b"Hist\xc3\xb3rico visual\r\nnexus:/> \r\nnexus:/> pwd\r\n/\r\n")
assert not prompt.search(b"\r\x1b[2Knexus:/> clear\r\x1b[14C")
assert prompt.search("\r\x1b[2Knexus:/tmp/ação> \r\x1b[17C".encode())
assert prompt.search(b"nexus:/> old prompt\r\n"+live).start()==len(b"nexus:/> old prompt\r\n")
typed=b"\r\x1b[2Knexus:/> pwd\r\x1b[12C"
assert not any(m[1].endswith(b"pwd") for m in vm.TerminalVM.editor.finditer(live))
assert any(m[1].endswith(b"pwd") for m in vm.TerminalVM.editor.finditer(live+typed))
print("OK: serial prompt distinguishes live input, clear and replayed scrollback.")
