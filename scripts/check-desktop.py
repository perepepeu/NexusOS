"""Exercise the desktop task, user apps, FAT-backed appearance and guest power."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import struct
import subprocess
import tempfile
import zlib

spec=importlib.util.spec_from_file_location('terminal_vm',Path(__file__).with_name('terminal-vm.py'))
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
pattern=re.compile(r'Desktop: ([^\r\n]+)\r?\n(.*?)Desktop end\.',re.S)
def values(s):return {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',s)}
def snapshots(vm):
    result=[]
    for match in pattern.finditer(vm.clean().decode(errors='replace')):
        row=values(match[1]);row['apps']=[];row['windows']=[]
        for line in match[2].splitlines():
            if line.startswith('Desktop app:'):row['apps'].append(values(line))
            if line.startswith('Desktop window:'):
                data,title=line.split(' title=',1);row['windows'].append({**values(data),'title':title})
        if len(row['apps'])==4 and len(row['windows'])==row['count']:result.append(row)
    return result
def png(path,w,h,pixels):
    def chunk(tag,data):return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    rows=b''.join(b'\0'+pixels[y*w*3:(y+1)*w*3] for y in range(h))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b''))
def user_pages(path):
    data=path.read_bytes();offset=struct.unpack_from('<Q',data,32)[0];size,count=struct.unpack_from('<HH',data,54);total=4
    for i in range(count):
        kind,flags,at,va,pa,files,mem,align=struct.unpack_from('<IIQQQQQQ',data,offset+i*size)
        if kind==1:total+=(va+mem+4095)//4096-va//4096
    assert total<=64,(path,total)
    return total
def seed(disk,root):
    with disk.open('xb') as f:f.truncate(64*1024*1024)
    subprocess.run(['mkfs.fat','-F','32',str(disk)],check=True,stdout=subprocess.PIPE)
    text=b'NEXUS-CONFIG 1\nlayout=us\nlanguage=pt-BR\nforeground=dcebf5\nbackground=101820\nscale=1\nhspace=0\nvspace=0\ngeneration=1\nfont=\nfont_hash=00000000\n'
    checksum=2166136261
    for b in text:checksum=((checksum^b)*16777619)&0xffffffff
    source=root/'NEXUS.CFG';source.write_bytes(text+f'checksum={checksum:08x}\n'.encode())
    subprocess.run(['mcopy','-o','-i',str(disk),str(source),'::/NEXUS.CFG'],check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
def records(disk):
    out=[]
    for name in ('NEXUS.CFG','NEXUS.BAK'):
        p=subprocess.run(['mtype','-i',str(disk),'::/'+name],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        if p.returncode:continue
        data=p.stdout;prefix=data[:data.rindex(b'checksum=')];h=2166136261
        for b in prefix:h=((h^b)*16777619)&0xffffffff
        fields=dict(line.split('=',1) for line in data.decode().splitlines()[1:]);assert h==int(fields['checksum'],16)
        out.append({'name':name,'fields':fields,'sha256':hashlib.sha256(data).hexdigest()})
    return sorted(out,key=lambda row:int(row['fields']['generation']))
class UI:
    def __init__(self,vm,label):self.vm=vm;self.label=label;self.captures=[]
    def current(self):
        rows=snapshots(self.vm);return rows[-1] if rows else None
    def wait(self,predicate,label):
        def ready():
            s=self.current();return s is not None and predicate(s)
        self.vm.wait(ready,label);return self.current()
    def window(self,app):
        s=self.current();pid=s['apps'][app]['pid'];return next(w for w in s['windows'] if w['pid']==pid)
    def move(self,x,y):
        while self.current()['x']!=x or self.current()['y']!=y:
            s=self.current();dx=max(-100,min(100,x-s['x']));dy=max(-100,min(100,y-s['y']));nx,ny=s['x']+dx,s['y']+dy
            self.vm.monitor.execute('input-send-event',{'events':[{'type':'rel','data':{'axis':'x','value':dx}},{'type':'rel','data':{'axis':'y','value':dy}}]})
            self.wait(lambda s:s['x']==nx and s['y']==ny,'pointer position')
    def click(self,x,y,final=False):
        self.move(x,y)
        if final:
            # PS/2 can collapse simultaneous down/up into a zero-change packet.
            # The guest acts on press and can power off before a release is sent.
            self.vm.monitor.execute('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':True}}]});return
        for down in (True,False):
            serial=self.current()['serial'];self.vm.monitor.execute('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]})
            self.wait(lambda s:s['serial']>serial,'pointer button')
    def local(self,app,x,y):
        w=self.window(app);self.click(w['x']+1+x*(w['w']-2)//216,w['y']+28+y*(w['h']-29)//136)
    def dock(self,app):
        s=self.current();self.click((s['width']-216)//2+36+app*48,s['height']-42)
    def shot(self,label):
        s=self.current();path=Path(f'build/desktop-{self.label}-{label}.ppm').resolve();self.vm.monitor.execute('screendump',{'filename':str(path)})
        magic,dims,maximum,raw=path.read_bytes().split(b'\n',3);w,h=map(int,dims.split());assert magic==b'P6' and maximum==b'255' and w>=s['width'] and h>=s['height']
        width,height=s['width'],s['height'];rgb=b''.join(raw[y*w*3:y*w*3+width*3] for y in range(height));target=Path(f'build/desktop-{self.label}-{label}.png');png(target,width,height,rgb)
        self.captures.append({'label':label,'path':str(target),'sha256':sha(target),'width':width,'height':height,'state':{k:s[k] for k in ('menu','focus','count','wallpaper','animations','duration','magnify','locale')}})
        return rgb,width,height
def done(vm,crash=False):
    vm.wait(lambda:vm.prompt.search(vm.log.read_bytes()) is not None,'restored terminal')
    m=re.search(r'Desktop done: ([^\r\n]+)',vm.clean().decode(errors='replace'));assert m
    metrics=values(m[1]);assert metrics['restored']==1 and metrics['surfaces']==0 and not metrics['failed']
    assert metrics['pmm_before']==metrics['pmm_after'] and metrics['heap_before']==metrics['heap_after'] and metrics['fds_before']==metrics['fds_after']
    assert (metrics['status'],metrics['negative'])==((11,1) if crash else (0,0))
    vm.command('lang en-US','Language: en-US');vm.command('heap','Heap integrity: OK.');vm.command('keymap abnt2','ABNT2');vm.command('echo ação','ação');vm.command('keymap us','US');vm.shutdown()
    return metrics
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--prepare-only',action='store_true');parser.add_argument('--quick',action='store_true');parser.add_argument('--power-only',action='store_true');args=parser.parse_args()
    config=Path('build/limine-desktop.conf' if args.prepare_only else 'build/limine-desktop-check.conf')
    config.write_text(Path('boot/limine.conf').read_text()+''.join(f'\n    module_path: boot():/boot/programs/{p}.elf\n    module_string: {p}\n' for p in ('sysinfo','appearance','gui-controls','gui-notes'))+('    cmdline: desktop=on\n' if args.prepare_only else '    resolution: 800x600x32\n    cmdline: selftest=desktop\n'))
    image=Path('build/nexusos-desktop.iso' if args.prepare_only else 'build/nexusos-desktop-power.iso' if args.power_only else 'build/nexusos-desktop-check.iso')
    built=subprocess.run(['bash','scripts/build-iso.sh',str(config),str(image)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT);assert not built.returncode,built.stdout.decode(errors='replace')
    if args.prepare_only:print(image);return
    report=Path('build/desktop-power-check.json' if args.power_only else 'build/desktop-check.json');report.unlink(missing_ok=True)
    artifacts={str(p):sha(p) for p in (image,Path('build/kernel.elf'),Path('build/x86_64/user/sysinfo.elf'),Path('build/x86_64/user/appearance.elf'))}
    budgets={str(p):user_pages(p) for p in (Path('build/x86_64/user/sysinfo.elf'),Path('build/x86_64/user/appearance.elf'))}
    results=[]
    with tempfile.TemporaryDirectory(prefix='nexus-desktop-',dir='/tmp') as directory:
        root=Path(directory)
        for mode in (('bios',) if args.quick else ('bios','uefi')):
            disk=root/f'{mode}.raw';seed(disk,root)
            if args.power_only:
                kind='shutdown' if mode=='bios' else 'reboot'
                with module.TerminalVM(mode,'desktop-'+kind,disk,iso=image,expect_prompt=False) as vm:
                    ui=UI(vm,mode+'-'+kind);s=ui.wait(lambda s:s['frames']>0,'desktop power menu');ui.click(s['width']-20,12);ui.wait(lambda s:s['menu']==3,'power menu');ui.shot('menu')
                    ui.click(s['width']-150,44);ui.wait(lambda s:s['menu']==4,'shutdown confirmation');ui.shot('confirm')
                    x,y=(s['width']-296)//2,(s['height']-128)//2;ui.click(x+220,y+102);ui.wait(lambda s:s['menu']==0,'cancel preserves desktop');assert vm.process.poll() is None
                    ui.click(s['width']-20,12);ui.wait(lambda s:s['menu']==3,'power menu again');ui.click(s['width']-150,44 if kind=='shutdown' else 68);ui.wait(lambda s:s['menu']==4,'confirmed guest power action');ui.click(x+75,y+102,final=True)
                    vm.process.wait(timeout=45);assert vm.process.returncode==0
                    log=vm.clean().decode(errors='replace');assert 'Desktop done: restored=1' in log and '[power]' in log
                    while vm.monitor.receive(0.05):pass
                    if kind=='shutdown':assert 'Desligamento solicitado: ACPI S5.' in log and any(e['event']=='SHUTDOWN' and e.get('data',{}).get('guest') for e in vm.monitor.events)
                    else:assert 'Reinicializacao solicitada.' in log and any(e.get('data',{}).get('reason')=='guest-reset' or e['event']=='RESET' and e.get('data',{}).get('guest') for e in vm.monitor.events)
                    results.append({'mode':mode,'operation':kind,'passed':True,'qmp_events':vm.monitor.events,'captures':ui.captures,'serial_log':str(vm.log),'log_sha256':sha(vm.log)})
                print(f'OK: desktop/{mode}/{kind}: cancel and confirm, session cleanup and real guest HAL power',flush=True)
                continue
            with module.TerminalVM(mode,'desktop',disk,iso=image,expect_prompt=False) as vm:
                ui=UI(vm,mode);s=ui.wait(lambda s:s['pid']>1 and s['frames']>0 and s['count']==0,'independent desktop process')
                assert s['clock'] and 0<=s['hour']<24 and 0<=s['minute']<60
                first,w,h=ui.shot('initial');at=(200*w+w-4)*3;before=first[at:at+3]
                center=(w-216)//2+36;ui.move(center,h-42);ui.wait(lambda s:s['apps'][0]['size']>24,'smooth Dock magnification');ui.shot('dock-magnified')
                ui.dock(0);ui.wait(lambda s:s['apps'][0]['user']==1 and any(v['pid']==s['apps'][0]['pid'] and v['generation'] for v in s['windows']),'Ring3 system information')
                vm.chord('ctrl','esc');ui.wait(lambda s:s['menu']==1,'Nexus menu');ui.shot('nexus-menu');vm.chord('down');vm.chord('ret')
                ui.wait(lambda s:s['apps'][1]['user']==1 and any(v['pid']==s['apps'][1]['pid'] and v['generation'] for v in s['windows']),'Ring3 appearance settings')
                ids=[s['pid'] for s in ui.current()['apps'][:2]];assert len(set(ids))==2 and ui.current()['pid'] not in ids
                ui.local(1,40,37);vm.chord('down');vm.chord('down');vm.chord('ret')
                ui.local(1,150,37);vm.chord('down');vm.chord('ret')
                ui.local(1,20,61);ui.local(1,20,83)
                ui.local(1,45,109);vm.chord('down');vm.chord('ret');ui.local(1,155,109)
                ui.wait(lambda s:(s['wallpaper'],s['animations'],s['duration'],s['magnify'],s['locale'])==(2,0,500,0,1),'applied visual preferences and language')
                vm.wait(lambda:b'Desktop preferences: saved=1' in vm.log.read_bytes(),'durable FAT settings save')
                ui.wait(lambda s:any(v['title']=='System info' for v in s['windows']),'live English system information')
                changed,w,h=ui.shot('english-strata');assert changed[at:at+3]!=before,'wallpaper pixels did not change'
                ui.shot('appearance')
                settings=ui.window(1);ui.click(settings['x']+40,settings['y']+14);ui.wait(lambda s:any(v['pid']==ids[1] and v['state']==1 for v in s['windows']),'minimize settings')
                ui.click(120,12);ui.wait(lambda s:s['menu']==2,'open window list');ui.shot('window-list');vm.chord('esc');ui.wait(lambda s:s['menu']==0,'close window list')
                ui.dock(1);ui.wait(lambda s:any(v['pid']==ids[1] and v['state']==0 and v['id']==s['focus'] for v in s['windows']),'Dock restores minimized application')
                settings_id=ui.window(1)['id'];info_id=ui.window(0)['id'];vm.chord('alt','tab');ui.wait(lambda s:s['focus']==info_id,'Alt-Tab switches applications');vm.chord('alt','shift','tab');ui.wait(lambda s:s['focus']==settings_id,'reverse application switch');ui.shot('active-dock')
                vm.chord('f12');metrics=done(vm)
                results.append({'mode':mode,'phase':'interaction','passed':True,'desktop_pid':s['pid'],'ring3_pids':ids,'metrics':metrics,'captures':ui.captures,'serial_log':str(vm.log),'log_sha256':sha(vm.log)})
            cfg=records(disk);latest=cfg[-1]['fields'];assert latest['language']=='en-US' and latest['desktop_wallpaper']=='2' and latest['desktop_animations']=='0' and latest['desktop_duration']=='500' and latest['desktop_magnify']=='0'
            with module.TerminalVM(mode,'desktop-persist',disk,iso=image,expect_prompt=False) as vm:
                ui=UI(vm,mode+'-persist');ui.wait(lambda s:(s['wallpaper'],s['animations'],s['duration'],s['magnify'],s['locale'])==(2,0,500,0,1),'preferences restored on fresh boot');ui.shot('restored')
                ui.dock(0);ui.wait(lambda s:s['apps'][0]['user']==1 and any(v['generation'] for v in s['windows']),'live app before desktop crash')
                vm.chord('f11');metrics=done(vm,crash=True)
                results.append({'mode':mode,'phase':'persist-crash','passed':True,'metrics':metrics,'configuration_records':cfg,'captures':ui.captures,'serial_log':str(vm.log),'log_sha256':sha(vm.log)})
            check=subprocess.run(['/usr/sbin/fsck.fat','-n',str(disk)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT);assert not check.returncode,check.stdout.decode(errors='replace')
            assert artifacts=={p:sha(p) for p in artifacts}
            print(f'OK: desktop/{mode}: task, Ring3 info/settings, translated desktop, Dock/windows/shortcuts, real FAT persistence and crash-safe terminal restoration',flush=True)
    report.write_text(json.dumps({'passed':True,'artifacts_sha256':artifacts,'user_pages_including_stack':budgets,'results':results,'limits':'Desktop compositor task is privileged kernel code; applications run in Ring3. Explicit desktop profile only, no automatic default boot or gui/exitgui commands. Power tests use only disposable guests. User pages remain bounded.'},indent=2,ensure_ascii=False)+'\n')
if __name__=='__main__':main()
