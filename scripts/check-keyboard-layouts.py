#!/usr/bin/env python3
"""Physical QMP keys -> PS/2 IRQ -> layouts -> UTF-8 terminal and Ring 3 I/O."""
from pathlib import Path
import importlib.util,json,re,shutil,subprocess,tempfile,time
spec=importlib.util.spec_from_file_location("power_checks","scripts/check-power.py")
power=importlib.util.module_from_spec(spec);spec.loader.exec_module(power)
report=Path("build/keyboard-layouts-results.json")
if report.exists():report.unlink()
results=[]
for mode in ("bios","uefi"):
    log=Path(f"build/keyboard-layouts-{mode}.log")
    with tempfile.TemporaryDirectory(prefix="nexus-keymap-") as directory:
        root=Path(directory);sock=root/"qmp.sock"
        args=["qemu-system-x86_64","-machine","q35","-accel","tcg","-m","128M","-boot","d","-net","none",
              "-cdrom","build/nexusos.iso","-display","none","-serial","stdio","-monitor","none","-no-reboot",
              "-qmp",f"unix:{sock},server=on,wait=off"]
        if mode=="uefi":
            variables=root/"vars.fd";shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd",variables)
            args += ["-drive","if=pflash,format=raw,unit=0,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
                     "-drive",f"if=pflash,format=raw,unit=1,file={variables}"]
        with log.open("wb") as out,subprocess.Popen(args,stdout=out,stderr=subprocess.STDOUT) as process:
            monitor=None
            try:
                def clean(start=0):return re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]",b"",log.read_bytes()[start:])
                def wait(predicate,label,timeout=60):
                    end=time.monotonic()+timeout
                    while not predicate():
                        if process.poll() is not None or b"KERNEL PANIC" in clean() or time.monotonic()>end:
                            raise RuntimeError(f"{mode}: {label}\n"+clean()[-5000:].decode(errors="replace"))
                        time.sleep(.03)
                wait(sock.exists,"QMP");monitor=power.Monitor(str(sock))
                wait(lambda:b"Terminal pronto. Digite help." in clean(),"terminal")
                def chord(*keys):
                    monitor.execute("input-send-event",{"events":[
                        {"type":"key","data":{"down":down,"key":{"type":"qcode","data":key}}}
                        for down,group in ((True,keys),(False,reversed(keys))) for key in group]})
                    time.sleep(.035)
                selected="us"
                accents={"á":("bracket_left","a"),"é":("bracket_left","e"),"í":("bracket_left","i"),
                         "ó":("bracket_left","o"),"ú":("bracket_left","u"),"à":("grave","a"),
                         "ã":("apostrophe","a"),"õ":("apostrophe","o"),"ñ":("apostrophe","n"),
                         "â":("circumflex","a"),"ê":("circumflex","e"),"ô":("circumflex","o"),
                         "ü":("diaeresis","u"),"ä":("diaeresis","a")}
                def text(value):
                    for c in value:
                        lower=c.lower()
                        if selected=="abnt2" and lower in accents:
                            accent,base=accents[lower]
                            if accent=="grave":chord("shift","bracket_left")
                            elif accent=="circumflex":chord("shift","apostrophe")
                            elif accent=="diaeresis":chord("shift","6")
                            else:chord(accent)
                            chord(*(("shift",base) if c!=lower else (base,)))
                        elif selected=="abnt2" and lower=="ç":chord(*(("shift","semicolon") if c!=lower else ("semicolon",)))
                        else:
                            key={" ":"spc","/":"ro" if selected=="abnt2" else "slash",".":"dot","-":"minus"}.get(c,c)
                            if c.isascii() and c.isalpha() and c.isupper():chord("shift",lower)
                            else:chord(key)
                def command(value,expected):
                    start=len(log.read_bytes());text(value);chord("ret")
                    wait(lambda:expected in clean(start),value)
                command("keymap",b"Layout atual: US")
                command("keymap invalid",b"Sintaxe: keymap [us/abnt2]")
                command("keymap",b"Layout atual: US")
                command("keymap abnt2",b"Layout selecionado: ABNT2");selected="abnt2"
                phrase="ação çÇ áÁ àãâä éêíóôõúü ñ"
                command("echo "+phrase,("\r\n"+phrase+"\r\n").encode())
                start=len(log.read_bytes());text("echo ")
                for keys in (("alt_r","q"),("alt_r","w"),("alt_r","2"),("alt_r","bracket_right"),("alt_r","backslash"),("shift","alt_r","5")):
                    chord(*keys)
                chord("ret");wait(lambda:"\r\n/?²ªº⅜\r\n".encode() in clean(start),"AltGr/Shift+AltGr")
                start=len(log.read_bytes());text("echo ");chord("caps_lock");chord("semicolon");chord("shift","semicolon")
                chord("bracket_left");chord("a");chord("bracket_left");chord("shift","a");chord("shift","1");chord("caps_lock");chord("ret")
                wait(lambda:"\r\nÇçÁá!\r\n".encode() in clean(start),"Shift/Caps")
                start=len(log.read_bytes());text("echo ");chord("apostrophe");chord("x");chord("bracket_left");chord("spc");chord("apostrophe");chord("apostrophe");chord("ret")
                wait(lambda:"\r\n~x´~\r\n".encode() in clean(start),"dead-key fallback/space/repeat")
                start=len(log.read_bytes());text("echo ");chord("bracket_left");chord("backspace");text("a");chord("ret")
                wait(lambda:b"\r\na\r\n" in clean(start),"backspace cancels dead key")
                start=len(log.read_bytes());text("echo aça");chord("left");chord("backspace");text("é")
                chord("home")
                for _ in range(5):chord("right")
                chord("delete");chord("end");chord("left");chord("delete");text("ç");chord("ret")
                wait(lambda:"\r\néç\r\n".encode() in clean(start),"multibyte insertion/navigation/deletion")
                start=len(log.read_bytes());chord("up");chord("ret")
                wait(lambda:"\r\néç\r\n".encode() in clean(start),"UTF-8 history")
                start=len(log.read_bytes());text("echo órfão");chord("up");chord("down");chord("ret")
                wait(lambda:"\r\nórfão\r\n".encode() in clean(start),"UTF-8 draft")
                start=len(log.read_bytes());text("echo ");chord("bracket_left");chord("ctrl","u");text("echo limpo");chord("ret")
                wait(lambda:b"\r\nlimpo\r\n" in clean(start),"Ctrl-U composition reset")
                command("mkdir /tmp/ação",b"\r\n\rnexus:/> ")
                command("cd /tmp/ação","\r\n\rnexus:/tmp/ação> ".encode())
                command("pwd","\r\n/tmp/ação\r\n".encode())
                command("write café olá","\r\n\rnexus:/tmp/ação> ".encode())
                command("cat café","\r\nolá\r\n".encode())
                command("cd /",b"\r\n\rnexus:/> ")
                command("sysdemo",b"Syscalls Ring 3: digite uma linha")
                assert "UTF-8: ação € 😀\r\n".encode() in clean()
                start=len(log.read_bytes());text("ação ç áéíóú ü");chord("shift","alt_r","5");chord("ret")
                wait(lambda:"Ring 3 recebeu: ação ç áéíóú ü⅜\r\n".encode() in clean(start),"sys_read one-byte UTF-8")
                wait(lambda:b"Sysdemo concluido: status=0" in clean(start),"Ring 3 exit")
                # Reject an entire two-byte character at a one-byte boundary.
                start=len(log.read_bytes());text("echo "+"x"*121+"ç");chord("ret")
                wait(lambda:b"Limite de 127 bytes por linha (UTF-8)." in clean(start),"UTF-8 line capacity")
                wait(lambda:b"\r\n"+b"x"*121+b"\r\n" in clean(start),"capacity result without partial UTF-8")
                command("keymap us",b"Layout selecionado: US");selected="us"
                start=len(log.read_bytes());text("echo ");chord("semicolon");chord("bracket_left");chord("ret")
                wait(lambda:b"\r\n;[\r\n" in clean(start),"US restored")
                command("echo unicode-ok",b"\r\nunicode-ok\r\n")
                command("shutdown",b"Desligamento solicitado");process.wait(timeout=20);assert process.returncode==0
                results.append({"mode":mode,"passed":True});print(f"OK: layouts/UTF-8 {mode}: ABNT2/US, modifiers, dead keys, editing, cwd, limits, Ring3 byte I/O.",flush=True)
            finally:
                if monitor:monitor.close()
                if process.poll() is None:process.terminate();process.wait(timeout=10)
report.write_text(json.dumps(results,indent=2)+"\n")
