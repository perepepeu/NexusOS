#!/usr/bin/env python3
"""Exercise actual tables, 8x16 framebuffer, cwd preservation and long editing."""
from pathlib import Path
import importlib.util,json,re,shutil,struct,subprocess,tempfile,time,zlib
spec=importlib.util.spec_from_file_location("power_checks","scripts/check-power.py")
power=importlib.util.module_from_spec(spec);spec.loader.exec_module(power)
report=Path("build/terminal-ui-results.json")
if report.exists():report.unlink()
results=[]
def png_from_ppm(source,target):
    magic,dimensions,maximum,pixels=source.read_bytes().split(b"\n",3)
    width,height=map(int,dimensions.split());assert magic==b"P6" and maximum==b"255" and len(pixels)==width*height*3
    def chunk(kind,data):return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data))
    raw=b"".join(b"\0"+pixels[y*width*3:(y+1)*width*3] for y in range(height))
    target.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",width,height,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b""))
    return width,height
for mode,width,height in (("bios",640,480),("uefi",1024,768)):
    config=Path(f"build/limine-terminal-ui-{mode}.conf")
    config.write_text(Path("boot/limine.conf").read_text()+f"\n    resolution: {width}x{height}x32\n")
    iso=Path(f"build/nexusos-terminal-ui-{mode}.iso")
    r=subprocess.run(["bash","scripts/build-iso.sh",str(config),str(iso)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    if r.returncode:raise RuntimeError(r.stdout.decode(errors="replace"))
    log=Path(f"build/terminal-ui-{mode}.log")
    with tempfile.TemporaryDirectory(prefix="nexus-terminal-ui-") as directory:
        root=Path(directory);sock=root/"qmp.sock";disk=root/"disposable.raw"
        with disk.open("wb") as f:f.truncate(32*1024*1024)
        args=["qemu-system-x86_64","-machine","q35","-accel","tcg","-m","128M","-boot","d","-net","none",
              "-cdrom",str(iso),"-display","none","-serial","stdio","-monitor","none","-no-reboot","-qmp",f"unix:{sock},server=on,wait=off",
              "-device","piix3-ide,id=storageide","-drive",f"file={disk},if=none,id=disk,format=raw",
              "-device","ide-hd,drive=disk,bus=storageide.0,unit=0"]
        if mode=="uefi":
            variables=root/"vars.fd";shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd",variables)
            args += ["-drive","if=pflash,format=raw,unit=0,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
                     "-drive",f"if=pflash,format=raw,unit=1,file={variables}"]
        with log.open("wb") as out,subprocess.Popen(args,stdout=out,stderr=subprocess.STDOUT) as process:
            monitor=None
            try:
                def clean(start=0):return re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]",b"",log.read_bytes()[start:])
                def wait(predicate,label,timeout=75):
                    end=time.monotonic()+timeout
                    while not predicate():
                        if process.poll() is not None or b"KERNEL PANIC" in clean() or time.monotonic()>end:
                            raise RuntimeError(f"{mode}: {label}\n"+clean()[-6000:].decode(errors="replace"))
                        time.sleep(.03)
                wait(sock.exists,"QMP");monitor=power.Monitor(str(sock))
                wait(lambda:b"Terminal pronto. Digite help." in clean(),"terminal")
                wait(lambda:b"\r\n\rnexus:/> " in clean(),"initial prompt")
                def chord(*keys):
                    monitor.execute("input-send-event",{"events":[{"type":"key","data":{"down":down,"key":{"type":"qcode","data":key}}}
                        for down,group in ((True,keys),(False,reversed(keys))) for key in group]});time.sleep(.03)
                def text(value):
                    for c in value:
                        key={" ":"spc","/":"slash",".":"dot","-":"minus","_":"minus"}.get(c,c.lower())
                        chord(*(("shift",key) if c=="_" or c.isupper() else (key,)))
                prompt=re.compile(rb"\r\n\rnexus:[^\r\n]*> \r")
                def command(value):
                    previous=len(log.read_bytes());text(value);chord("ret")
                    wait(lambda:prompt.search(clean(previous)) is not None,value)
                    fragment=clean(previous);end=prompt.search(fragment)
                    return fragment[fragment.index(b"\r\n")+2:end.start()].decode("utf-8")
                def table(value,headings,right=()):
                    body=command(value);lines=body.splitlines();header=next(line for line in lines if line.split()==headings)
                    start=lines.index(header)+1;rows=[];header_fields=list(re.finditer(r"\S+",header))
                    for line in lines[start:]:
                        if not line.strip() or line.startswith("Top:"):break
                        fields=list(re.finditer(r"\S+",line))
                        assert len(fields)>=len(headings),(value,line)
                        for i,heading in enumerate(headings):
                            if i in right:assert fields[i].end()==header_fields[i].end(),(value,heading,line,header)
                            else:assert fields[i].start()==header_fields[i].start(),(value,heading,line,header)
                        rows.append(line)
                    assert rows,value
                    assert max(map(len,[header,*rows]))<=(width-48)//8,(value,header,rows)
                    return body,rows
                created=[]
                for _ in range(2):
                    previous=clean().count(b"ELF busy: CPU sem sleep/yield; limite 30s.")
                    found=re.search(r"Processo ELF criado: (\d+)",command("run busy"));assert found;created.append(found[1])
                    wait(lambda:clean().count(b"ELF busy: CPU sem sleep/yield; limite 30s.")>previous,"busy startup")
                command("clear")
                table("ps",["PID","PPID","ESTADO","THREADS","TICKS","SAIDA","MODO","NOME"],(0,1,3,4,5))
                table("top",["PID","ESTADO","CPU%","TICKS","MODO","NOME"],(0,2,3))
                table("threads",["TID","PID","ESTADO","TICKS","SAIDA","NOME"],(0,1,3,4))
                capture=Path(f"build/terminal-typography-{mode}.ppm").resolve();monitor.execute("screendump",{"filename":str(capture)})
                assert png_from_ppm(capture,Path(f"build/terminal-typography-{mode}.png"))==(width,height)
                for pid in created:command("kill "+pid);assert "status=-9" in command("wait "+pid)
                table("programs",["NOME","BYTES","ENTRY","SEG","ESTADO"],(1,2,3))
                table("memmap",["REG","BASE","TAMANHO","COD","TIPO"],(0,1,2,3))
                table("mount",["FS","MODO","DISCO","CAMINHO"])
                body=command("df");assert "LIVRES(B)" in body and "/boot/modules" in body
                table("disks",["DISCO","SETORES","SETOR","TOTAL(B)","MODO","MODELO"],(1,2,3))
                command("cd /tmp");parts=["documentos","projeto_nexusos","planejamento","diagnosticos","memoria_virtual","processos","fontes_e_terminal"]
                cwd="/tmp"
                for part in parts:command("mkdir "+part);command("cd "+part);cwd+="/"+part
                assert cwd in command("pwd")
                assert b"nexus:/tmp/.../fontes_e_terminal> " in clean()
                command("write nota cwd-preservado");assert "cwd-preservado" in command("cat nota")
                assert "VFS: nao encontrado." in command("cd inexistente")
                for value in ("history","clear","ps","keymap abnt2","keymap us"):
                    command(value);assert cwd in command("pwd")
                child=re.search(r"Processo ELF criado: (\d+)",command("run alpha"));assert child
                assert "status=0" in command("wait "+child[1]);assert cwd in command("pwd")
                # The input viewport scrolls; the original command remains complete.
                previous=len(log.read_bytes());text("echo "+"x"*100);chord("home")
                for _ in range(5):chord("right")
                chord("delete");text("y");chord("end");chord("ret")
                wait(lambda:b"\r\ny"+b"x"*99+b"\r\n" in clean(previous),"viewport editing")
                command("clear");command("pwd");command("echo Caminho atual preservado")
                capture=Path(f"build/terminal-paths-{mode}.ppm").resolve();monitor.execute("screendump",{"filename":str(capture)})
                assert png_from_ppm(capture,Path(f"build/terminal-paths-{mode}.png"))==(width,height)
                command("cd ..");assert cwd.rsplit("/",1)[0] in command("pwd")
                long_name="abcdefghijklmnopqrstuvwxyz12345"
                command("mkdir /tmp/"+long_name);command("cd /tmp/"+long_name)
                assert "/tmp/"+long_name in command("pwd")
                assert "\u2026".encode() in clean()
                # Every redraw fits one serial row and is complete UTF-8.
                redraws=re.findall(rb"\r\x1b\[2K([^\r\n]*)\r",log.read_bytes());assert len(redraws)>300
                assert max(len(row.decode("utf-8")) for row in redraws)<=min((width-48)//8,80)-1
                command("cd /");assert command("pwd").strip()=="/"
                text("shutdown");chord("ret");process.wait(timeout=20);assert not process.returncode
                results.append({"mode":mode,"resolution":[width,height],"passed":True})
                print(f"OK: terminal-ui/{mode}: 8x16, tabelas, cwd, caminhos longos e viewport.",flush=True)
            finally:
                if monitor:monitor.close()
                if process.poll() is None:process.terminate();process.wait(timeout=10)
report.write_text(json.dumps(results,indent=2)+"\n")
