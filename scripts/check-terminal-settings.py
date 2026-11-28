#!/usr/bin/env python3
from pathlib import Path
import argparse,importlib.util,json,struct,subprocess,tempfile,re,hashlib
spec=importlib.util.spec_from_file_location("terminal_vm",Path(__file__).with_name("terminal-vm.py"))
vm=importlib.util.module_from_spec(spec);spec.loader.exec_module(vm)
parser=argparse.ArgumentParser();parser.add_argument("--quick",action="store_true");args=parser.parse_args()
def copy(disk,root,name,data):
    source=root/"source.bin";source.write_bytes(data);subprocess.run(["mcopy","-o","-i",str(disk),str(source),"::/"+name],check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
def font():
    records=[];code=None;bitmap=False
    for line in Path("fonts/terminus/ter-u16n.bdf").read_text().splitlines():
        if line.startswith("ENCODING "):code=int(line.split()[1])
        elif line=="BITMAP":rows=[];bitmap=True
        elif line=="ENDCHAR":records.append((code,bytes(rows)));bitmap=False
        elif bitmap:rows.append(int(line,16))
    records.sort();mapping=b"".join(chr(c).encode()+ (b"\xfee\xcc\x81" if c==0xe9 else b"")+b"\xff" for c,_ in records)
    return struct.pack("<8I",0x864ab572,0,32,1,len(records),16,16,8)+b"".join(rows for _,rows in records)+mapping
def decode(data):
    lines=data.decode().splitlines();assert lines[0]=="NEXUS-CONFIG 1";h=2166136261
    end=data.rindex(b"checksum=")
    for byte in data[:end]:h=((h^byte)*16777619)&0xffffffff
    values=dict(line.split("=",1) for line in lines[1:]);assert int(values.pop("checksum"),16)==h;return values
results=[]
with tempfile.TemporaryDirectory(prefix="nexus-settings-disk-",dir="/tmp") as directory:
    root=Path(directory)
    for mode in (("bios",) if args.quick else ("bios","uefi")):
        disk=root/f"{mode}.raw"
        with disk.open("wb") as f:f.truncate(64*1024*1024)
        subprocess.run(["mkfs.fat","-F","32",str(disk)],check=True,stdout=subprocess.PIPE)
        copy(disk,root,"TERM.PSF",font());copy(disk,root,"BAD.PSF",b"bad-font");copy(disk,root,"COMBINE.TXT","e\u0301 a\u0303\u0323 n\u0303\n".encode())
        with vm.TerminalVM(mode,"modern-settings-create",disk) as t:
            t.command("help cp","cp ORIGEM DESTINO");t.command("cp --help","Exemplo:")
            t.command("mkdir '/tmp/pasta com espacos'","OK:")
            t.command('write "/tmp/pasta com espacos/minha nota" "um  dois"',"OK:")
            t.command('cat "/tmp/pasta com espacos/minha nota"',"um  dois")
            t.command('write "/tmp/pasta com espacos/minha nota" "bad',"inválido")
            t.command('cat "/tmp/pasta com espacos/minha nota"',"um  dois")
            before=hashlib.sha256(disk.read_bytes()).hexdigest()
            t.command("mountfat ata0 /mnt","FAT32")
            t.command("config save /mnt/NEXUS.CFG","somente leitura")
            t.command("umount /mnt")
            assert hashlib.sha256(disk.read_bytes()).hexdigest()==before,"read-only config attempt modified disk"
            t.command("mountfatrw ata0 /mnt","FAT32")
            heap=t.command("heap");baseline=int(re.search(r"Alocacoes ativas: (\d+)",heap)[1])
            t.command("font load /mnt/BAD.PSF","PSF2")
            for _ in range(3):
                t.command("font load /mnt/TERM.PSF","OK:");t.command("font load /mnt/BAD.PSF","PSF2");t.command("font builtin","OK:")
            heap=t.command("heap");assert int(re.search(r"Alocacoes ativas: (\d+)",heap)[1])==baseline,"font reload leaked allocations"
            t.command("font load /mnt/TERM.PSF","OK:")
            t.command("cat /mnt/COMBINE.TXT","e\u0301")
            t.command("font size 2","OK:");t.command("font spacing 1 2","OK:");t.command("color eeddcc 102030","OK:")
            t.monitor.execute("screendump",{"filename":str(Path("build/terminal-font-"+mode+".ppm").resolve())})
            t.command("config save /mnt/NEXUS.CFG","salvas")
            t.command("keymap abnt2","ABNT2");t.command("lang en-US","Language: en-US")
            t.command("help cp","Copies a regular file")
            t.command("umount /mnt")
            t.command("color ffeedd 112233","OK:")
            t.command("config show","Persistence: yes");t.shutdown()
        records=[]
        for name in ("NEXUS.CFG","NEXUS.BAK"):
            data=subprocess.check_output(["mtype","-i",str(disk),"::/"+name]);records.append((name,data,decode(data)))
        latest=max(records,key=lambda row:int(row[2]["generation"]));assert latest[2]["layout"]=="abnt2" and latest[2]["language"]=="en-US"
        with vm.TerminalVM(mode,"modern-settings-reboot",disk,layout="abnt2") as t:
            assert b"\x1b[38;2;255;238;221m" in t.log.read_bytes() and b"\x1b[48;2;17;34;51m" in t.log.read_bytes(),"serial palette was not restored at boot"
            t.command("keymap","ABNT2");t.command("lang","Language: en-US");t.command("font info","Scale: 2")
            t.command("color","0xffeedd");t.command("config show","Generation: "+latest[2]["generation"]);t.shutdown()
        damaged=bytearray(latest[1]);damaged[damaged.index(b"layout=")+7]^=1;copy(disk,root,latest[0],damaged)
        older=min(records,key=lambda row:int(row[2]["generation"]))
        with vm.TerminalVM(mode,"modern-settings-recovery",disk,layout="abnt2") as t:
            t.command("config show",("Generation: " if older[2]["language"]=="en-US" else "Geração: ")+older[2]["generation"]);t.shutdown()
        check=subprocess.run(["/usr/sbin/fsck.fat","-n",str(disk)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT);assert check.returncode==0,check.stdout
        results.append({"mode":mode,"passed":True});print(f"OK: settings/{mode}: PSF2/VFS, quotes, locale/layout, colors, persistence and damaged-record fallback.",flush=True)
    # Two FAT32 partitions on one physical device must retain distinct identities.
    blank=root/"blank.raw"
    with blank.open("wb") as f:f.truncate(64*1024*1024)
    subprocess.run(["mkfs.fat","-F","32",str(blank)],check=True,stdout=subprocess.PIPE)
    partitioned=root/"partitioned.raw";sectors=131072;starts=(2048,2048+sectors);mbr=bytearray(512);mbr[510:]=b"\x55\xaa"
    for i,start in enumerate(starts):mbr[446+i*16+4]=0x0c;struct.pack_into("<II",mbr,446+i*16+8,start,sectors)
    with partitioned.open("wb") as f:
        f.truncate((starts[1]+sectors)*512);f.seek(0);f.write(mbr)
        for start,source in zip(starts,(blank,disk)):f.seek(start*512);f.write(source.read_bytes())
    with vm.TerminalVM("bios","settings-partitions",partitioned,layout="abnt2") as t:
        t.command("config show","Persistence: yes");t.command("mountfatrw ata0 /mnt 2048 131072","FAT32")
        t.command("mkdir /tmp/second","OK:");t.command(f"mountfatrw ata0 /tmp/second {starts[1]} 131072","FAT32")
        t.command("config save /tmp/second/NEXUS.CFG","saved");t.command("color aabbcc 001122","OK:");t.shutdown()
    first=subprocess.run(["mtype","-i",str(partitioned)+"@@"+str(starts[0]*512),"::/NEXUS.CFG"],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    assert first.returncode!=0,"saved configuration to the wrong partition"
    with vm.TerminalVM("bios","settings-partitions-reboot",partitioned,layout="abnt2") as t:
        t.command("color","0xaabbcc");t.command("config show","Persistence: yes");t.shutdown()
    results.append({"mode":"bios","partitions":2,"passed":True});print("OK: settings/MBR: two mounted partitions retain independent settings and survive reboot.",flush=True)
Path("build/terminal-settings-results.json").write_text(json.dumps(results,indent=2)+"\n")
