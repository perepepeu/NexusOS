"""Real app pixels, retained surfaces and timed software-compositor effects."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import subprocess
spec = importlib.util.spec_from_file_location('window_checks', Path(__file__).with_name('check-windows.py'))
windows = importlib.util.module_from_spec(spec)
spec.loader.exec_module(windows)
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
pattern = re.compile(r'Composite: ([^\r\n]+)\r?\n(.*?)Composite end\.', re.S)
def records(vm):
    out = []
    for m in pattern.finditer(vm.clean().decode(errors='replace')):
        row = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', m[1])}
        row['layers'] = [{k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', line)} for line in m[2].splitlines() if line.startswith('Layer:')]
        out.append(row)
    return out
def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--prepare-only', action='store_true')
    parser.add_argument('--emergency-only', action='store_true')
    args = parser.parse_args()
    config = Path('build/limine-compositor.conf' if args.prepare_only else 'build/limine-compositor-check.conf')
    config.write_text(Path('boot/limine.conf').read_text() + '\n    module_path: boot():/boot/programs/compositor-probe.elf\n    module_string: compositor-probe\n    cmdline: selftest=compositor' + ('' if args.prepare_only else ' compositor=fixed') + '\n')
    image = Path('build/nexusos-compositor-emergency.iso' if args.emergency_only else 'build/nexusos-compositor.iso' if args.prepare_only else 'build/nexusos-compositor-check.iso')
    build = subprocess.run(['bash', 'scripts/build-iso.sh', str(config), str(image)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if build.returncode:
        raise RuntimeError(build.stdout.decode(errors='replace'))
    if args.prepare_only:
        print(image)
        return
    report = Path('build/compositor-emergency-check.json' if args.emergency_only else 'build/compositor-check.json')
    report.unlink(missing_ok=True)
    artifacts = {str(p): sha(p) for p in (image, Path('build/kernel.elf'), Path('build/x86_64/user/compositor-probe.elf'))}
    if args.emergency_only:
        with windows.module.TerminalVM('bios', 'compositor-emergency', iso=image, expect_prompt=False) as vm:
            vm.wait(lambda: any(any(n['surface'] for n in r['layers']) and r['active'] for r in records(vm)), 'live texture during animation')
            vm.chord('f12')
            vm.wait(lambda: vm.prompt.search(vm.log.read_bytes()) is not None, 'emergency terminal return')
            text = vm.clean().decode(errors='replace')
            done = re.search(r'Windows done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+)', text)
            assert done and done[1] == done[2] and done[3] == done[4]
            vm.command('lang en-US', 'Language: en-US');vm.command('heap', 'Heap integrity: OK.');vm.shutdown()
            assert artifacts == {p: sha(p) for p in artifacts}
            Path('build/compositor-emergency-check.json').write_text(json.dumps({'passed': True, 'artifacts_sha256': artifacts, 'serial_log': str(vm.log), 'log_sha256': sha(vm.log), 'pmm_before': int(done[1]), 'pmm_after': int(done[2]), 'heap_before': int(done[3]), 'heap_after': int(done[4])}, indent=2)+'\n')
        print('OK: compositor emergency F12 during live animation: immutable leases/pages collected and terminal restored.', flush=True)
        return
    results = []
    for mode in ('bios', 'uefi'):
        captures = []
        with windows.module.TerminalVM(mode, 'compositor', iso=image, expect_prompt=False) as vm:
            def current():
                states, frames = windows.snapshots(vm), records(vm)
                by_serial = {s['serial']: s for s in states}
                for frame in reversed(frames):
                    if frame['serial'] in by_serial:
                        return {**by_serial[frame['serial']], 'composite': frame}
                return None
            def wait(predicate, label):
                def ready():
                    state = current()
                    return state is not None and predicate(state)
                vm.wait(ready, label)
                return current()
            def layer(wid):
                return next(w for w in current()['composite']['layers'] if w['id'] == wid)
            def window(wid):
                return next(w for w in current()['windows'] if w['id'] == wid)
            def screenshot(label, static=False):
                state = current()
                path = Path(f'build/compositor-{mode}-{label}.ppm').resolve()
                vm.monitor.execute('screendump', {'filename': str(path)})
                magic, dims, maximum, raw = path.read_bytes().split(b'\n', 3)
                width, height = map(int, dims.split())
                assert magic == b'P6' and maximum == b'255' and width >= 640 and height >= 480
                view = b''.join(raw[y*width*3:y*width*3+640*3] for y in range(480))
                if static:
                    expected = bytes((a*(479-200)+b*200+239)//479 for a, b in zip((17,24,32),(41,45,52)))
                    assert view[(200*640+620)*3:(200*640+620)*3+3] == expected
                target = Path(f'build/compositor-{mode}-{label}.png')
                windows.png(target, view)
                captures.append({'label': label, 'path': str(target), 'sha256': sha(target), 'active': state['composite']['active'], 'effect': state['composite']['effect']})
                return view
            wait(lambda s: s['count'] == 2 and any(w['surface'] and 0 < w['collapse'] < 65536 for w in s['composite']['layers']), 'independent client surfaces during opening')
            screenshot('opening')
            state = wait(lambda s: s['count'] == 2 and not s['composite']['active'] and all(w['surface'] and w['generation'] >= 1 for w in s['composite']['layers']) and all(w['title'].startswith('Pixels ') for w in s['windows']), 'two published app frames and titles')
            a = next(w['id'] for w in state['windows'] if w['title'].startswith('Pixels A'))
            b = next(w['id'] for w in state['windows'] if w['title'].startswith('Pixels B'))
            assert len({w['pid'] for w in state['windows']}) == 2
            screenshot('alpha-shadows', True)
            def move(x, y):
                while current()['x'] != x or current()['y'] != y:
                    s = current();dx = max(-100,min(100,x-s['x']));dy = max(-100,min(100,y-s['y']));nx,ny=s['x']+dx,s['y']+dy
                    vm.monitor.execute('input-send-event', {'events':[{'type':'rel','data':{'axis':'x','value':dx}},{'type':'rel','data':{'axis':'y','value':dy}}]})
                    wait(lambda s:s['x']==nx and s['y']==ny,'pointer')
            def click(x, y):
                move(x,y)
                for down in (True,False):
                    serial=current()['serial'];vm.monitor.execute('input-send-event',{'events':[{'type':'btn','data':{'down':down,'button':'left'}}]})
                    wait(lambda s:s['serial']>serial,'button')
            w=window(a);click(w['x']+12,w['y']+80);wait(lambda s:s['focus']==a,'focus first app')
            move(600,400);frames=current()['composite']['frames'];move(610,400);assert current()['composite']['frames']==frames,'cursor-only move repainted the scene'
            before=screenshot('before-update',True)
            vm.chord('a');wait(lambda s:layer(a)['generation']>=2 and window(a)['title'].endswith('updated'),'client publishes changed pixels')
            after=screenshot('updated',True);w=window(a);x=w['x']+1+81;y=w['y']+28+99;at=(y*640+x)*3
            assert after[at:at+3]==bytes((0x80,0xb8,0xd9)) and before[at:at+3]!=after[at:at+3]
            click(w['x']+40,w['y']+14)
            wait(lambda s:window(a)['state']==1 and layer(a)['kind']==3 and layer(a)['collapse']>0,'Genie minimizing')
            screenshot('minimizing')
            dock_x=layer(a)['dx']+12;click(dock_x,454)
            wait(lambda s:window(a)['state']==0 and layer(a)['kind']==4 and layer(a)['collapse']<65536,'inverse Genie restore')
            screenshot('restoring')
            wait(lambda s:not s['composite']['active'],'restored final state')
            vm.chord('f8');wait(lambda s:s['composite']['duration']==250,'configured duration')
            vm.chord('f6');wait(lambda s:s['composite']['effect']==1,'simplified fallback')
            vm.chord('f7');wait(lambda s:not s['composite']['enabled'] and not s['composite']['active'],'animations disabled')
            w=window(a);click(w['x']+40,w['y']+14);wait(lambda s:window(a)['state']==1 and not s['composite']['active'],'instant minimize')
            click(layer(a)['dx']+12,454);wait(lambda s:window(a)['state']==0 and not s['composite']['active'],'instant restore')
            vm.chord('f7');wait(lambda s:s['composite']['enabled'],'animations reenabled')
            vm.chord('f9');closing=wait(lambda s:s['count']==1 and any(n['id']==b and n['closing'] for n in s['composite']['layers']),'dead app retained for close animation')
            dead_dock_x=next(n['dx']+12 for n in closing['composite']['layers'] if n['id']==b)
            screenshot('dead-app-close')
            click(dead_dock_x,454)  # A retiring icon cannot revive a dead window or panic.
            wait(lambda s:all(n['id']!=b for n in s['composite']['layers']) and not s['composite']['active'],'dead app texture safely collected')
            screenshot('collected',True)
            w=window(a);click(w['x']+18,w['y']+14)
            vm.wait(lambda:vm.prompt.search(vm.log.read_bytes()) is not None,'terminal after animated close')
            text=vm.clean().decode(errors='replace');metric=re.search(r'Composite metrics: ([^\r\n]+)',text);assert metric
            metrics={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',metric[1])}
            assert metrics['peak']>=1 and metrics['frames']>5 and metrics['input_events']>0 and metrics['animation_ns']>0
            metrics['session_fps_milli']=metrics['frames']*100000//max(1,metrics['wall_ticks'])
            metrics['animation_fps_milli']=metrics['animation_frames']*10**12//metrics['animation_ns']
            metrics['server_cpu_permille']=metrics['server_ticks']*1000//max(1,metrics['wall_ticks'])
            metrics['busy_cpu_permille']=max(0,metrics['wall_ticks']-metrics['idle_ticks'])*1000//max(1,metrics['wall_ticks'])
            done=re.search(r'Windows done: restored=1 pmm_before=(\d+) pmm_after=(\d+) heap_before=(\d+) heap_after=(\d+)',text)
            assert done and done[1]==done[2] and done[3]==done[4]
            vm.command('echo compositor-ok','compositor-ok');vm.command('lang en-US','Language: en-US');vm.command('heap','Heap integrity: OK.');vm.shutdown()
            results.append({'mode':mode,'passed':True,'captures':captures,'metrics':metrics,'pmm_before':int(done[1]),'pmm_after':int(done[2]),'heap_before':int(done[3]),'heap_after':int(done[4]),'serial_log':str(vm.log),'log_sha256':sha(vm.log)})
        assert artifacts=={p:sha(p) for p in artifacts}
        print(f'OK: compositor/{mode}: independent app pixels, alpha/shadows, Genie and inverse, cancel/config/fallback, dead-owner leases and measured metrics {metrics}',flush=True)
    report.write_text(json.dumps({'passed':True,'artifacts_sha256':artifacts,'viewport':[640,480],'results':results,'limits':'Fixed full quality for deterministic effect validation; manual preview defaults adaptive. Tick resolution 10ms; FPS/CPU are logical-guest diagnostic estimates, not hardware benchmarks. Compositor is portable; supervisor remains diagnostic kernel code, no automatic desktop.'},indent=2)+'\n')
if __name__=='__main__':main()
