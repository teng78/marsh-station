from pathlib import Path as P
import subprocess,shutil
exe=P('viewer/NexysView.exe').resolve()
def do(*args):
    subprocess.run([str(exe),*args],timeout=300,creationflags=0x8000000,check=True)
if __name__=='__main__':
    P('outputs/window').mkdir(exist_ok=True)
    do('--selftest','outputs/window')
    do('--decode','outputs/wire');do('--assist','outputs/wire')
    do('--sweep','out/sweep6')
    for f in ['comparison.csv','result.txt']:
        shutil.copy('out/sweep6/'+f,'outputs/')
    print(P('outputs/result.txt').read_text())
    for folder in ['outputs/board5pause','outputs/board5final']:
        if P(folder).exists():
            for op in ['--decode','--assist']:
                subprocess.run(['r5/viewer/NexysView.exe',op,folder],timeout=30,creationflags=0x8000000,check=True)
