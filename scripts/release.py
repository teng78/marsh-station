"""Run from the release root after freezing the board results."""
from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
import json,sys,subprocess,hashlib,difflib
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def selected(p):
    n=p.as_posix()
    if not p.is_file() or '__pycache__' in n or p.suffix in ('.pyc','.jou','.pb'):return False
    if n.startswith(('viewer/proof/','viewer/session_','viewer/sram_')):return False
    if n.startswith('r4/'):return n in ('r4/SHA256SUMS','r4/out/r4a/audit.json','r4/out/r4a/pins.tsv') or n.startswith(('r4/out/r4a/test3','r4/out/r4a/capture5','r4/outputs/viz/gen'))
    if n.startswith('out/rv/'):return p.suffix in ('.gpu','.in')
    if n.startswith('out/ui_samples/'):return p.suffix in ('.pkt','.png')
    if n.startswith('out/viz/'):return p.suffix=='.gpu'
    if n.startswith(('app/storage/out/','viewer/regression/','app/board_test/','app/rtl/','app/tests/')):return False
    if n in ('app/replay.sh','app/rules.sh','app/stimulus.py','app/run_game.c','app/run_shell.c'):return False
    if n.startswith('out/r5c/') and p.suffix in ('.bit','.dcp'):return False
    if n in ('out/sim_tilt3/poses.csv','out/sim_tilt3/buttons.csv','out/sim_tilt3/tilt.csv'):return True
    if n.startswith(('app/','rtl/','h12/','h13/','boot/','generated/','constraints/','viewer/','outputs/','rollback/','sim/','out/ip/','out/vendor/','out/r5b/','out/r5c/','out/r5d/','out/axis2/')):return True
    if n.startswith('scripts/'):return p.name not in ('focus.py','idle_board.py','latency.py','live.py','evidence.py','fixture.tcl','fixture_audit.py','fixture_board.tcl','frames.py','pixels.py')
    if n.startswith('out/check_c/'):return True
    if n.startswith('out/reference/'):return p.suffix=='.gpu'
    if n.startswith('out/app/'):return p.suffix!='.o'
    if n.startswith('out/sim_tilt1/'):return False
    if n.startswith('out/sim_'):return len(p.parts)==3 and p.suffix in ('.log','.stdout','.png','.txt')
    if n.startswith('out/') and len(p.parts)==2:return p.suffix=='.log' or p.name in ('rv_build.txt','storage_sim.txt','storagelog.txt','regression.txt')
    return n in ('README.md','verify.py')
def files():
    return sorted(p for root in 'r4 app rtl h12 h13 boot generated constraints viewer outputs rollback sim scripts out'.split()
       for p in Path(root).rglob('*') if selected(p))+[Path('README.md'),Path('verify.py')]
def diff():
    original={n:v for v,n in (l.split('  ',1) for l in Path("r4/SHA256SUMS").read_text(encoding='utf8').splitlines())}
    changed=[]
    for p in files():
        n=p.as_posix()
        if not n.startswith(('app/','rtl/','boot/','h13/','scripts/','sim/','viewer/','constraints/','generated/')):continue
        if original.get(n)!=sha(p):changed.append(('M ' if n in original else 'A ')+n+'  '+sha(p))
    Path('outputs/增量索引.md').write_text('# R5 相对 R4 的源文件与镜像变化\n\nM 表示内容变更，A 表示新增。每行末尾是当前 SHA-256。完整基线清单位于 r4/SHA256SUMS。\n\n```\n'+'\n'.join(changed)+'\n```\n',encoding='utf8')
if __name__=='__main__':
    dst=Path(sys.argv[1]);assert not dst.exists()
    subprocess.run([sys.executable,'-B','scripts/check.py','r5d'],check=True)
    diff()
    items=files()
    sys.path=[p for p in sys.path if Path(p).resolve()!=Path(__file__).resolve().parent]
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(6) as pool:
        blob=dict(zip(items,pool.map(Path.read_bytes,items)))
    index=Path('SHA256SUMS')
    blob[index]=''.join(hashlib.sha256(b).hexdigest()+'  '+p.as_posix()+'\n' for p,b in blob.items()).encode()
    index.write_bytes(blob[index])
    with ZipFile(dst,'x',ZIP_DEFLATED,compresslevel=6) as z:
        for p,b in blob.items():z.writestr(p.as_posix(),b)
    subprocess.run([sys.executable,'-B','verify.py',str(dst)],check=True)
    Path(str(dst)+'.sha256').write_bytes((sha(dst)+'  '+dst.name+'\n').encode())
    print(dst,dst.stat().st_size,sha(dst))
