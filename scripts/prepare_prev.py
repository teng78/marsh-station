"""Extract only verified R4 rendering inputs into a private replay workspace."""
from zipfile import ZipFile
from pathlib import Path
import hashlib,sys
f=Path(sys.argv[1])
if hashlib.sha256(f.read_bytes()).hexdigest()!='6d806888218d008738d5069716dfbc8a24d466426a6719dea2f8de59e72cfe37':
    raise SystemExit('Use the original R4 ZIP.')
dst=Path('out/prev')
dst.mkdir(exist_ok=False)
with ZipFile(f) as z:
    for n in z.namelist():
        if n.startswith(('app/desk/','app/firmware/','rtl/','generated/','sim/native.cpp','sim/lab_host.c','scripts/veri.sh','scripts/lab_host.sh','out/reference/')):
            z.extract(n,dst)
