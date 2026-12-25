"""Select frozen R6 evidence. Build logs are included, simulator caches are excluded."""
from pathlib import Path as P
from zipfile import ZipFile,ZIP_STORED,ZIP_DEFLATED
import hashlib,json,subprocess,sys
root=P(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def files():
    for k in ['verify.py','README.md','baseline.log','out/r6b.log','out/read5.log','out/wire6.bin']:
        yield P(k)
    for d in ['app','rtl','boot','generated','constraints','scripts','sim','h12','h13','viewer','rollback','outputs','out/ip','out/vendor','out/app','out/rv','out/reference','out/viz','out/r6b']:
        for p in P(d).rglob('*'):
            if not p.is_file() or '__pycache__' in p.parts or p.suffix in ('.pyc','.jou','.pb','.o','.su'):continue
            s=p.as_posix()
            if s.startswith(('viewer/session_','viewer/sram_','outputs/board5/','outputs/board5end/')):continue
            if s.startswith(('out/reference/','out/viz/','out/rv/')) and p.suffix not in ('.gpu','.meta','.in'):continue
            if s.startswith('out/r6b/') and p.name=='synth.dcp':continue
            yield p
    for name in ['out/r6b_test*.log','out/sim_*/xsim.log','out/sim_tilt6/*.csv']:
        yield from P('.').glob(name)
def build(dest):
    assert __debug__ and root==P.cwd() and not dest.exists()
    selected=sorted(set(files()),key=lambda p:p.as_posix())
    hashes={p.as_posix():digest(p)for p in selected}
    P('SHA256SUMS').write_bytes(''.join(h+'  '+n+'\n' for n,h in hashes.items()).encode('utf8'))
    subprocess.run([sys.executable,'-B','verify.py'],check=True)
    hashes['SHA256SUMS']=digest(P('SHA256SUMS'))
    with ZipFile(dest,'x',compression=ZIP_DEFLATED,compresslevel=5)as z:
        for n in hashes:
            z.write(n,n,compress_type=ZIP_STORED if n.endswith(('.zip','.mp4','.dcp','.gif'))else ZIP_DEFLATED)
    with ZipFile(dest)as z:
        assert len(z.namelist())==len(hashes)
        for k,h in hashes.items():assert hashlib.sha256(z.read(k)).hexdigest()==h,k
    value=digest(dest);dest.with_name(dest.name+'.sha256').write_text(value+'  '+dest.name+'\n',encoding='utf8')
    print('PASS zipped, reread and hash verified',dest,len(hashes),dest.stat().st_size,value)
if __name__=='__main__':build(P(sys.argv[1]).resolve())
