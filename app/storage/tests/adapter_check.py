import sys
from pathlib import Path
p=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(p/'b11/scripts'))
from reference import parse
a=Path('last.bin').read_bytes()
assert parse(a[:131072],0)==(1,{'/':None,'/work':None,'/work/data':b'hello\n'})
if int(sys.argv[1]) in (0,10):
    assert parse(a[131072:],1)==(2,{'/':None,'/work':None,'/work/data':b'hello\nworld\n'})
else:
    try:parse(a[131072:],1)
    except AssertionError:pass
    else:raise AssertionError('uncommitted B')
