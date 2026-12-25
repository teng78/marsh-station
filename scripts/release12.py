"""Freeze an audited board run. Include the working inputs, routable project, live packets and offline checks."""
from pathlib import Path as P
import sys,subprocess,hashlib,json,zipfile,re
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def files(tag):
    yield from map(P,['README.md','verify.py','outputs/baseline12.json',f'out/{tag}.log'])
    for folder in ['app','boot','generated','constraints','rtl','h12','h13','sim','scripts','viewer',
                   'rollback','outputs','out/ip','out/vendor','out/app','out/reference','out/rv','out/viz','out/desk9','out/tour12_rv']:
        for p in P(folder).rglob('*'):
            if not p.is_file() or '__pycache__' in p.parts or p.suffix in ('.pyc','.pb','.jou','.o','.su'):continue
            if p.as_posix() in ('outputs/candidate9.json','outputs/build9.json','outputs/resources9.json','scripts/release9.py'):continue
            if folder=='out/tour12_rv' and p.suffix not in ('.gpu','.txt'):continue
            if p.as_posix().startswith(('viewer/session_','viewer/sram_')):continue
            if folder in ('out/reference','out/viz','out/rv','out/desk9') and p.suffix not in ('.gpu','.in','.meta','.aux'):continue
            yield p
    yield P('out/Win9.exe')
    cli=P('out')/tag
    runs=json.loads(P('outputs/runs12.json').read_text())
    for p in cli.iterdir():
        if p.is_file() and p.name!='synth.dcp' and p.suffix in ['.rpt','.tsv','.dcp','.bit','.json']:yield p
    for d in sorted(set(runs.values())):
        assert re.fullmatch('[A-Za-z0-9_]+',d)
        sub=cli/d
        assert sub.is_dir(),sub
        for p in sub.rglob('*'):
            if p.is_file():yield p
        if sub.with_suffix('.log').exists():yield sub.with_suffix('.log')
        if re.fullmatch(r'test[0-9]+',d):
            yield P(f'out/{tag}_{d}.log')
            for p in cli.glob(d+'_boot*'):
                if p.is_file():yield p
                else:
                    for f in p.rglob('*'):
                        if f.is_file():yield f
    names=json.loads((cli/'audit.json').read_bytes())['simulation_origin']['r12']+['full12']
    for name in names:
        yield P(f'out/sim_{name}/xsim.log')
    yield from P('out/sim_tilt12').glob('*.csv')
    for x in names:
        yield P('out/sim_'+x+'/boot/image.bin')
def main(dest):
    assert __debug__ and P.cwd()==P(__file__).resolve().parents[1] and not dest.exists()
    tag=json.loads(P('outputs/build12.json').read_bytes())['tag']
    subprocess.run([sys.executable,'-B','scripts/check.py',tag],check=True)
    hashes={p.as_posix():digest(p) for p in sorted(set(files(tag)))}
    P('SHA256SUMS').write_bytes(''.join(h+'  '+f+'\n' for f,h in hashes.items()).encode('utf8'))
    subprocess.run([sys.executable,'-B','verify.py'],check=True)
    hashes['SHA256SUMS']=digest(P('SHA256SUMS'))
    with zipfile.ZipFile(dest,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for name in hashes:
            z.write(name,name,compress_type=zipfile.ZIP_STORED if name.endswith(('.zip','.mp4','.dcp','.png')) else zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(dest) as z:
        assert len(hashes)==len(z.namelist()) and set(hashes)==set(z.namelist())
        for k,h in hashes.items():assert hashlib.sha256(z.read(k)).hexdigest()==h,k
    h=digest(dest)
    dest.with_name(dest.name+'.sha256').write_text(h+'  '+dest.name+'\n',encoding='utf8')
    print('PASS archived, read back and SHA-256 checked',len(hashes),dest.stat().st_size,h)
if __name__=='__main__':main(P(sys.argv[1]).resolve())
