"""Shared QMP terminal harness. Only caller-created disposable disks are used."""
from pathlib import Path
import importlib.util,re,shutil,subprocess,tempfile,time
spec=importlib.util.spec_from_file_location("power_checks",Path(__file__).with_name("check-power.py"))
power=importlib.util.module_from_spec(spec);spec.loader.exec_module(power)
class TerminalVM:
    # Replayed scrollback contains plain prompts. Only the live editor emits
    # this erase-line + empty prompt + caret sequence.
    prompt=re.compile(rb"\r\x1b\[2Knexus:[^\r\n]*> \r\x1b\[[0-9]+C")
    editor=re.compile(rb"\r\x1b\[2K([^\r\n]*)\r\x1b\[[0-9]+C")
    def __init__(self,mode,label,disk=None,layout="us",iso="build/nexusos.iso",machine="q35",expect_prompt=True):
        self.mode=mode;self.label=label;self.layout=layout;self.directory=tempfile.TemporaryDirectory(prefix="nexus-modern-")
        root=Path(self.directory.name);sock=root/"qmp.sock";self.log=Path(f"build/{label}-{mode}.log");self.output=self.log.open("wb")
        args=["qemu-system-x86_64","-machine",machine,"-accel","tcg","-m","128M","-boot","d","-net","none","-cdrom",str(iso),
              "-display","none","-serial","stdio","-monitor","none","-no-reboot","-qmp",f"unix:{sock},server=on,wait=off"]
        if disk:args += ["-device","piix3-ide,id=storageide","-drive",f"file={disk},if=none,id=disk,format=raw","-device","ide-hd,drive=disk,bus=storageide.0,unit=0"]
        if mode=="uefi":
            variables=root/"vars.fd";shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd",variables)
            args += ["-drive","if=pflash,format=raw,unit=0,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd","-drive",f"if=pflash,format=raw,unit=1,file={variables}"]
        self.process=subprocess.Popen(args,stdout=self.output,stderr=subprocess.STDOUT);self.monitor=None
        try:
            self.wait(sock.exists,"QMP");self.monitor=power.Monitor(str(sock))
            if expect_prompt:self.wait(lambda:self.prompt.search(self.log.read_bytes()) is not None,"initial prompt")
        except Exception:self.close();raise
    def clean(self,start=0):return re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]",b"",self.log.read_bytes()[start:])
    def wait(self,predicate,label,timeout=90):
        end=time.monotonic()+timeout
        while not predicate():
            if self.process.poll() is not None or b"KERNEL PANIC" in self.clean() or time.monotonic()>end:
                raise RuntimeError(f"{self.mode}/{self.label}: {label}\n"+self.clean()[-6000:].decode(errors="replace"))
            time.sleep(.03)
    def chord(self,*keys):
        self.monitor.execute("input-send-event",{"events":[{"type":"key","data":{"down":down,"key":{"type":"qcode","data":key}}}
            for down,group in ((True,keys),(False,reversed(keys))) for key in group]});time.sleep(.035)
    def text(self,value):
        accents={"á":("bracket_left","a"),"é":("bracket_left","e"),"í":("bracket_left","i"),"ó":("bracket_left","o"),"ú":("bracket_left","u"),
                 "ã":("apostrophe","a"),"õ":("apostrophe","o"),"ñ":("apostrophe","n")}
        for c in value:
            lower=c.lower()
            if self.layout=="abnt2" and lower in accents:
                accent,base=accents[lower];self.chord(accent);self.chord(*(("shift",base) if c!=lower else (base,)));continue
            if self.layout=="abnt2" and lower=="ç":self.chord(*(("shift","semicolon") if c!=lower else ("semicolon",)));continue
            ordinary={" ":"spc","/":"ro" if self.layout=="abnt2" else "slash",".":"dot","-":"minus","=":"equal",
                      "'":"grave_accent" if self.layout=="abnt2" else "apostrophe","\\":"less" if self.layout=="abnt2" else "backslash"}
            shifted={"_":"minus",'"':"grave_accent" if self.layout=="abnt2" else "apostrophe",":":"slash" if self.layout=="abnt2" else "semicolon"}
            if c in shifted:self.chord("shift",shifted[c])
            elif c in ordinary:self.chord(ordinary[c])
            elif c.isascii() and c.isupper():self.chord("shift",lower)
            elif c.isascii() and (c.islower() or c.isdigit()):self.chord(c)
            else:raise ValueError(f"No physical key mapping for {c!r} in {self.layout}")
    def command(self,value,expected=None):
        start=len(self.log.read_bytes());self.text(value)
        if value:
            suffix=value[-8:].encode()
            self.wait(lambda:any(m[1].endswith(suffix) for m in self.editor.finditer(self.log.read_bytes()[start:])),"typed input: "+value)
        start=len(self.log.read_bytes());self.chord("ret")
        self.wait(lambda:self.prompt.search(self.log.read_bytes()[start:]) is not None,value)
        raw=self.log.read_bytes()[start:];end=self.prompt.search(raw)
        fragment=re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]",b"",raw[:end.start()]);body=fragment[fragment.index(b"\r\n")+2:].decode("utf-8")
        if expected is not None:assert expected in body,(value,expected,body)
        if value.lower() in ("keymap us","keymap abnt2"):self.layout=value.split()[1].lower()
        return body
    def shutdown(self):self.text("shutdown");self.chord("ret");self.process.wait(timeout=30);assert self.process.returncode==0
    def close(self):
        if self.monitor:self.monitor.close()
        if self.process.poll() is None:self.process.terminate();self.process.wait(timeout=10)
        self.output.close();self.directory.cleanup()
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
