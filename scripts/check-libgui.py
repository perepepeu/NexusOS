"""Run two independently linked LibGUI applications through the real GUI ABI."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import struct
import subprocess

spec=importlib.util.spec_from_file_location('compositor_checks',Path(__file__).with_name('check-compositor.py'))
compositor=importlib.util.module_from_spec(spec);spec.loader.exec_module(compositor)
windows=compositor.windows
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()

def pages(path):
    data=path.read_bytes();offset=struct.unpack_from('<Q',data,32)[0];size,count=struct.unpack_from('<HH',data,54)
    total=4
    for i in range(count):
        kind,flags,at,va,pa,files,mem,align=struct.unpack_from('<IIQQQQQQ',data,offset+i*size)
        if kind==1:total+=((va+mem+4095)//4096-va//4096)
    assert total<=64,(path,total)
    return total

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--prepare-only',action='store_true');parser.add_argument('--emergency-only',action='store_true');args=parser.parse_args()
    config=Path('build/limine-libgui.conf' if args.prepare_only else 'build/limine-libgui-check.conf')
    config.write_text(Path('boot/limine.conf').read_text()+''.join(f'\n    module_path: boot():/boot/programs/{name}.elf\n    module_string: {name}\n' for name in ('gui-controls','gui-notes'))+'    cmdline: selftest=libgui\n')
    image=Path('build/nexusos-libgui.iso' if args.prepare_only else 'build/nexusos-libgui-emergency.iso' if args.emergency_only else 'build/nexusos-libgui-check.iso')
    built=subprocess.run(['bash','scripts/build-iso.sh',str(config),str(image)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    assert not built.returncode,built.stdout.decode(errors='replace')
    if args.prepare_only:print(image);return
    report=Path('build/libgui-emergency-check.json' if args.emergency_only else 'build/libgui-check.json');report.unlink(missing_ok=True)
    executables=[Path(f'build/x86_64/user/{name}.elf') for name in ('gui-controls','gui-notes')]
    budget={str(p):pages(p) for p in executables};assert sha(executables[0])!=sha(executables[1])
    artifacts={str(p):sha(p) for p in [image,Path('build/kernel.elf'),Path('build/x86_64/user/libgui.a'),*executables]}
    results=[]
    for mode in (('bios',) if args.emergency_only else ('bios','uefi')):
        captures=[]
        with windows.module.TerminalVM(mode,'libgui-emergency' if args.emergency_only else 'libgui',iso=image,expect_prompt=False) as vm:
            def current():
                rows={r['serial']:r for r in windows.snapshots(vm)}
                for frame in reversed(compositor.records(vm)):
                    if frame['serial'] in rows:return {**rows[frame['serial']],'composite':frame}
                return None
            def wait(predicate,label):
                def ready():
                    s=current();return s is not None and predicate(s)
                vm.wait(ready,label);return current()
            def win(wid):return next(w for w in current()['windows'] if w['id']==wid)
            def generation(wid):return next(n['generation'] for n in current()['composite']['layers'] if n['id']==wid)
            initial=wait(lambda s:s['count']==2 and all(w['title'] in ('Controls: ready','Notes: ready') for w in s['windows']) and len(s['composite']['layers'])==2 and all(n['generation']>=1 for n in s['composite']['layers']),'two independently linked Ring3 applications publishing widgets')
            a=next(w['id'] for w in initial['windows'] if w['title'].startswith('Controls:'));b=next(w['id'] for w in initial['windows'] if w['title'].startswith('Notes:'))
            assert len({w['pid'] for w in initial['windows']})==2
            owners=[{k:w[k] for k in ('id','pid','endpoint','title')} for w in initial['windows']]
            def move(x,y):
                while current()['x']!=x or current()['y']!=y:
                    s=current();dx=max(-100,min(100,x-s['x']));dy=max(-100,min(100,y-s['y']));nx,ny=s['x']+dx,s['y']+dy
                    vm.monitor.execute('input-send-event',{'events':[{'type':'rel','data':{'axis':'x','value':dx}},{'type':'rel','data':{'axis':'y','value':dy}}]})
                    wait(lambda s:s['x']==nx and s['y']==ny,'pointer movement')
            def click(x,y):
                move(x,y)
                for down in (True,False):
                    serial=current()['serial'];vm.monitor.execute('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]})
                    wait(lambda s:s['serial']>serial,'pointer button')
            def local(wid,x,y):
                w=win(wid);click(w['x']+1+x*(w['w']-2)//216,w['y']+28+y*(w['h']-29)//144)
            def title(wid,value):return wait(lambda s:any(w['id']==wid and w['title']==value for w in s['windows']),value)
            def screenshot(label):
                path=Path(f'build/libgui-{mode}-{label}.ppm').resolve();vm.monitor.execute('screendump',{'filename':str(path)})
                magic,dims,maximum,raw=path.read_bytes().split(b'\n',3);width,height=map(int,dims.split());assert magic==b'P6' and maximum==b'255' and width>=640 and height>=480
                rgb=b''.join(raw[y*width*3:y*width*3+640*3] for y in range(480));target=Path(f'build/libgui-{mode}-{label}.png');windows.png(target,rgb)
                captures.append({'label':label,'path':str(target),'sha256':sha(target)});return rgb
            def pixel(rgb,wid,x,y):
                w=win(wid);at=((w['y']+28+y)*640+w['x']+1+x)*3;return rgb[at:at+3]
            if args.emergency_only:
                vm.chord('f12')
            else:
                screenshot('initial')
                w=win(a);click(w['x']+100,w['y']+14);wait(lambda s:s['focus']==a,'controls keyboard focus')
                local(a,40,44);title(a,'Controls: applied');rgb=screenshot('applied');assert pixel(rgb,a,150,110)==bytes((128,184,217))
                local(a,150,44);assert win(a)['title']=='Controls: applied','disabled button activated'
                local(a,20,72);title(a,'Controls: checked');screenshot('checked')
                local(a,90,95);title(a,'Controls: slider');g=generation(a);vm.chord('right');wait(lambda s:generation(a)>g,'slider keyboard change')
                local(a,40,129);vm.chord('down');title(a,'Controls: menu');screenshot('menu')
                g=generation(a);vm.chord('ret');wait(lambda s:generation(a)>g,'menu selection')
                local(a,150,129);title(a,'Controls: dialog');screenshot('dialog');vm.chord('tab');vm.chord('esc');title(a,'Controls: dismissed')
                w=win(b);click(w['x']+w['w']-7,w['y']+75);wait(lambda s:s['focus']==b,'notes keyboard focus')
                local(b,30,45);vm.text('nexus');local(b,45,78);title(b,'Notes: saved');screenshot('notes-saved');assert win(a)['title']=='Controls: dismissed'
                local(b,20,101);title(b,'Notes: locked');local(b,30,45);vm.text('z');local(b,45,78);title(b,'Notes: saved');screenshot('locked')
                local(b,145,78);title(b,'Notes: cleared');rgb=screenshot('cleared');assert pixel(rgb,b,20,119)==bytes((32,38,46))
                local(b,20,101);title(b,'Notes: unlocked');local(b,30,45);vm.chord('tab');vm.chord('ret');title(b,'Notes: saved')
                w=win(b);click(w['x']+18,w['y']+14);wait(lambda s:s['count']==1,'notes closed through API event')
                w=win(a);click(w['x']+18,w['y']+14)
            vm.wait(lambda:vm.prompt.search(vm.log.read_bytes()) is not None,'safe terminal return')
            text=vm.clean().decode(errors='replace');done=re.search(r'Windows done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+)',text)
            assert done and done[1]==done[2] and done[3]==done[4]
            exits=[{'pid':int(pid),'status':int(code),'negative':bool(int(negative))} for pid,code,negative in re.findall(r'Windows app result: pid=(\d+) status=(\d+) negative=(\d+)',text)]
            assert len(exits)==2 and all((e['status']==0 and not e['negative']) or (args.emergency_only and e['status']==9 and e['negative']) for e in exits)
            vm.command('keymap abnt2','ABNT2');vm.command('echo ação','ação');vm.command('keymap us','US');vm.command('lang en-US','Language: en-US');vm.command('heap','Heap integrity: OK.');vm.shutdown()
            results.append({'mode':mode,'passed':True,'owners':owners,'exits':exits,'captures':captures,'pmm_before':int(done[1]),'pmm_after':int(done[2]),'heap_before':int(done[3]),'heap_after':int(done[4]),'serial_log':str(vm.log),'log_sha256':sha(vm.log)})
        assert artifacts=={p:sha(p) for p in artifacts}
        print(f'OK: libgui/{mode}: two separate Ring3 ELFs, API lifecycle, widgets/input/themes, isolation and terminal/resource restoration'+(' (F12)' if args.emergency_only else ''),flush=True)
    report.write_text(json.dumps({'passed':True,'artifacts_sha256':artifacts,'user_pages_including_stack':budget,'results':results,'limits':'Fixed-size client canvases scaled by existing compositor on resize; portable LibGUI in user mode, diagnostic supervisor in kernel. Static library, no new syscalls/drivers, no automatic graphical boot.'},indent=2)+'\n')
if __name__=='__main__':main()
