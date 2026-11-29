"""Guest terminal catalog view, localized details, help and completion."""
from pathlib import Path
import importlib.util,json,re,tempfile
spec=importlib.util.spec_from_file_location("terminal_vm",Path(__file__).with_name("terminal-vm.py"))
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
results=[]
for mode in ("bios","uefi"):
    # One absent-storage VM and one existing ATA driver with a disposable disk.
    for present in (False,True):
        with tempfile.TemporaryDirectory(prefix="nexus-devices-") as directory:
            disk=Path(directory)/"disk.img"
            if present:
                with disk.open("wb") as f:f.truncate(8*1024*1024)
            with module.TerminalVM(mode,"devices-"+("disk" if present else "empty"),disk=disk if present else None) as vm:
                def listing():
                    body=vm.command("devices")
                    rows={m[2]:(m[1],m[3],m[4],m[5]) for m in re.finditer(r"(?m)^\s*(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s*$",body)}
                    assert all(n in rows for n in ("serial0","video0","storage","keyboard0")),body
                    assert ("ata0" in rows)==present,body
                    return rows
                rows=listing();serial=rows["serial0"][0];storage=rows["storage"][0]
                assert rows["serial0"][1:]==("Serial","Plataforma","Pronto")
                assert rows["storage"][1:]==("Controlador","PCI","Pronto" if present else "Indisponível")
                body=vm.command("devices "+serial,"Nome: serial0")
                assert "Código do erro: 0" in body and "Último erro: Sem erro" in body
                body=vm.command("devices "+storage)
                assert ("Código do erro: 0" if present else "Código do erro: 5") in body,body
                assert ("Sem erro" if present else "Dispositivo ausente") in body,body
                vm.command("devices 0","ID inválido")
                vm.command("devices -1","ID inválido")
                vm.command("devices abc","ID inválido")
                vm.command("devices 4294967296","ID inválido")
                vm.command("devices 999","Dispositivo não encontrado")
                vm.command("devices 1 2","devices [ID]")
                vm.command("help devices","Lista dispositivos registrados")
                vm.command("devices --help","devices [ID]")
                vm.command("lang en-US","Language: en-US")
                body=vm.command("devices "+storage,"Name: storage")
                assert ("Error code: 0" if present else "Error code: 5") in body
                assert ("Last error: No error" if present else "Last error: No device") in body
                vm.command("devices 0","Invalid ID")
                vm.command("devices 999","Device not found")
                vm.command("help devices","Lists registered devices")
                vm.command("devices --help","devices [ID]")
                vm.text("devic");vm.chord("tab");vm.text(serial)
                start=len(vm.log.read_bytes());vm.chord("ret")
                vm.wait(lambda:vm.prompt.search(vm.log.read_bytes()[start:]) is not None,"completion")
                assert b"Name: serial0" in vm.clean(start),vm.clean(start)
                vm.command("lang pt-BR","Idioma: pt-BR")
                assert listing()==rows,"Query changed catalog metadata"
                if present:
                    body=vm.command("devices "+rows["ata0"][0],"Nome: ata0")
                    assert "Classe: Bloco" in body and "Barramento: PCI" in body
                vm.shutdown()
            results.append({"mode":mode,"disk":present,"devices":len(rows),"locales":2,"passed":True})
            print(f"OK: devices/{mode}/disk={present}: catalog, errors, locales, help, completion and unchanged state",flush=True)
Path("build/devices-results.json").write_text(json.dumps(results,indent=2)+"\n")
