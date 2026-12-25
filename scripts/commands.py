"""Additional line editor, VFS and command tests using a fresh RAMFS mount, no save."""
from view import Watch
from serial_port import connect
from pathlib import Path
import time,sys
def exercise(w):
    a=w.wait('start',0,0x340)
    w.tap(30);b=w.wait('restore',2,4096,'restored A g3')
    assert b['reads']>a['reads']
    def run(tag,s,needle,rc=0):
        w.line(s)
        f=w.wait(tag,2,4096+rc,needle)
        assert f['reads']==b['reads']
    run('help','help','Pipe: ^')
    # export x=ok, enter, env, and echo $x via the same raw key path.
    for code in (36,34,77,68,45,44,41,34,85,68,66,90):w.tap(code,.012)
    w.wait('export',2,4096,'export x=ok\ns2>')
    run('env','env','env\nx=ok\ns2>')
    def variable(status=False):
        for code in (36,33,51,68,41):w.tap(code,.012)
        w.send(49,18);time.sleep(.01);w.tap(37,.01)
        if status:w.tap(74,.01)
        w.send(50,18);time.sleep(.01)
        if not status:w.tap(34,.01)
        w.tap(90,.012)
    variable();w.wait('variable',2,4096,'echo $x\nok\ns2>')
    run('unset','unset x','unset x\ns2>')
    run('clear','clear','s2>')
    run('cd','cd work','cd work\ns2>')
    run('pwd','pwd','pwd\n/work\ns2>')
    run('parent','cd ..','cd ..\ns2>')
    run('make','mkdir test6','mkdir test6\ns2>')
    run('empty','touch test6/log','touch test6/log\ns2>')
    run('pipe2','echo a^cat>test6/log','cat>test6/log\ns2>')
    run('pipe3','echo b^cat^cat>>test6/log','cat>>test6/log\ns2>')
    run('read','cat <test6/log','<test6/log\na\nb\ns2>')
    run('copy','cp test6/log test6/c','cp test6/log test6/c\ns2>')
    run('move','mv test6/c test6/d','mv test6/c test6/d\ns2>')
    run('stat','stat test6/d','file 4 d\ns2>')
    run('rm','rm test6/d','rm test6/d\ns2>')
    run('list','ls test6','ls test6\nlog\ns2>')
    run('df','df','/64 nodes')
    run('history','history','8 history\ns2>')
    run('error','cat test6/d','error: not found',1)
    variable(True);w.wait('status',2,4096,'echo $?\n1\ns2>')
    w.tap(36);w.tap(33);w.tap(51);w.tap(68);w.tap(41);w.tap(28);w.tap(102);w.tap(50);w.tap(90)
    w.wait('edit',2,4096,'echo b\nb\ns2>')
    w.tap(118);w.wait('back',0,0x341)
    w.tap(30);c=w.wait('restore2',2,4096,'restored A g3')
    w.line('ls test6');w.wait('empty2',2,4097,'error: not found')
    w.line('exit');w.wait('back2',0,0x341);w.tap(28)
    end=w.wait('end',0,0x340)
    assert end['status']&8 and end['flags']==192 and end['reads']==c['reads'] and not w.bad
    print('PASS R2 extra real RAMFS, two and three stage pipeline, editor, history, discard')
with connect() as s:exercise(Watch(s,Path(sys.argv[1])))
