from pathlib import Path
from hashlib import sha256
import json
base = Path(__file__).resolve().parent
manifest = {}
for line in (base/'SOURCE_SHA256.txt').read_text(encoding='utf8').splitlines():
    digest, rel = line.split('  ', 1)
    path = base / rel
    if rel in manifest or not path.is_file() or sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit('Missing or changed: ' + rel)
    manifest[rel] = digest
inputs = json.loads((base/'outputs/candidate12.json').read_bytes())
for name, digest in inputs.items():
    if manifest.get(name) != digest:
        raise SystemExit('Mismatched build input: ' + name)
if manifest['out/r12b/candidate.bit'] != json.loads((base/'outputs/build12.json').read_bytes())['bit']:
    raise SystemExit('Mismatched bitstream')
print('PASS',len(manifest),'files,',len(inputs),'release inputs, R12b bitstream verified')
