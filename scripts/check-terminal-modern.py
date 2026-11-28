#!/usr/bin/env python3
"""Real PS/2/QMP regression for completion, help, catalogs and scrollback."""
from pathlib import Path
import argparse,importlib.util,json,re
spec=importlib.util.spec_from_file_location("terminal_vm",Path(__file__).with_name("terminal-vm.py"))
vm=importlib.util.module_from_spec(spec);spec.loader.exec_module(vm)
parser=argparse.ArgumentParser();parser.add_argument("--quick",action="store_true");args=parser.parse_args()
commands=[line.split(";")[0] for line in Path("locales/commands.tsv").read_text().splitlines() if line and not line.startswith("#")]
results=[]
for mode in (("bios",) if args.quick else ("bios","uefi")):
    with vm.TerminalVM(mode,"terminal-modern") as t:
        def finish(expected):
            start=len(t.log.read_bytes());t.chord("ret")
            t.wait(lambda:t.prompt.search(t.log.read_bytes()[start:]) is not None,expected)
            assert expected.encode() in t.clean(start),t.clean(start)
        t.text("vers");t.chord("tab");finish("NexusOS "+Path("VERSION").read_text().strip())
        t.command("color eeddcc 102030","OK:");start=len(t.log.read_bytes());t.command("config reset","OK:")
        assert b"\x1b[38;2;220;235;245m" in t.log.read_bytes()[start:] and b"\x1b[48;2;16;24;32m" in t.log.read_bytes()[start:],"reset did not restore the serial palette"
        t.command('mkdir "/tmp/completion space"',"OK:")
        t.command('write "/tmp/completion space/my note" "completion-ok"',"OK:")
        t.text("cat '/tmp/completion s");t.chord("tab");t.text("my");t.chord("tab");finish("completion-ok")
        start=len(t.log.read_bytes());t.text("he");t.chord("tab")
        t.wait(lambda:b"\r\nhelp\r\n" in t.clean(start) and b"\r\nheap\r\n" in t.clean(start),"ambiguous command list")
        t.chord("ctrl","u")
        # Complete a token in the middle of a command and preserve its tail.
        t.text('cp /tmp/completion\\ space/my /tmp/copied')
        for _ in range(len(" /tmp/copied")):t.chord("left")
        t.chord("tab");finish("OK:");t.command("cat /tmp/copied","completion-ok")
        for locale in ("en-US","pt-BR"):
            t.command("lang "+locale,"Language: en-US" if locale=="en-US" else "Idioma: pt-BR")
            for command in commands:
                body=t.command(command+" --help","Syntax: " if locale=="en-US" else "Sintaxe: ")
                assert command+" - " in body and ("Example: " if locale=="en-US" else "Exemplo: ") in body
            t.command("lang invalid","pt-BR, en-US")
            t.command("meminfo","Total identified RAM:" if locale=="en-US" else "RAM total identificada:")
            t.command("pmm","Free pages:" if locale=="en-US" else "Paginas livres:")
            t.command("vmm","Private window:" if locale=="en-US" else "Janela propria:")
            t.command("heap","Heap integrity: OK." if locale=="en-US" else "Integridade do heap: OK.")
            t.command("ps","STATE" if locale=="en-US" else "ESTADO")
            t.command("top","sample complete" if locale=="en-US" else "amostra concluida")
            t.command("cat /missing","not found" if locale=="en-US" else "nao encontrado")
        t.command('echo "um  dois "',"um  dois ")
        t.command('echo -- --help',"--help")
        t.command('write /tmp/copied "unfinished',"inválido")
        t.command("cat /tmp/copied","completion-ok")
        t.command("clear")
        for n in range(45):t.command("echo scroll-marker-"+str(n))
        t.command("scroll up","scroll-marker-")
        t.command("scroll end")
        start=len(t.log.read_bytes())
        t.chord("shift","pgup");t.chord("shift","pgup");t.chord("shift","pgdn");t.command("pwd","/")
        blocks=t.clean(start).decode().split("Histórico visual")[1:]
        rows=[[int(n) for n in re.findall(r"(?m)^scroll-marker-(\d+)\r?$",block)] for block in blocks]
        assert len(rows)==3 and all(rows) and min(rows[1])<min(rows[0]) and min(rows[2])==min(rows[0]),rows
        t.command("keymap abnt2","ABNT2");t.command("echo ação","ação")
        t.text("echo e");t.chord("alt_r","j");t.chord("spc");t.chord("shift","alt_r","j");t.chord("spc")
        t.chord("backspace");t.text("grapheme-ok");finish("grapheme-ok")
        t.command("lang en-US","Language: en-US")
        t.command("keymap us","US");t.command("lang pt-BR","Idioma: pt-BR")
        t.monitor.execute("screendump",{"filename":str(Path("build/terminal-modern-"+mode+".ppm").resolve())})
        t.shutdown()
    results.append({"mode":mode,"commands":len(commands),"locales":2,"passed":True})
    print(f"OK: terminal-modern/{mode}: all-command help, locale diagnostics, completion, quoting and scrollback.",flush=True)
Path("build/terminal-modern-results.json").write_text(json.dumps(results,indent=2)+"\n")
