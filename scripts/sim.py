from pathlib import Path
import os
import subprocess,sys
root=Path(__file__).resolve().parents[1]
viv=Path(os.environ["XILINX_VIVADO"])
import shutil
def run_test(target):
    out=root/'out'/('sim_'+target)
    out.mkdir(exist_ok=False)
    shutil.copytree(root/'rtl',out/'rtl')
    shutil.copytree(root/'boot',out/'boot')
    def run(name,*args):
        with (out/(name+'.stdout')).open('wb') as f:
            subprocess.run([str(viv/'bin'/(name+'.bat')),*args],cwd=out,check=True,stdout=f,stderr=subprocess.STDOUT)
    src=[p.as_posix() for name in ['boot/*.v','boot/*.sv','rtl/*.v','rtl/*.sv','h12/rtl/*.sv','h13/rtl/*.sv'] for p in sorted(root.glob(name)) if p.name not in ('top.sv','pins.v')]+['../../sim/pins_model.v','../../sim/nor.sv']
    bench=next((n for n in ('button','volume','tilt','probe','surface','bad','aperture','concurrent','audio','bounds','policy','hid','ring','shot','source','dual') if target.startswith(n)),'test')
    run('xvlog','--sv','-i','../../generated','-i','rtl',*src,f'../../sim/{bench}.sv')
    run('xvlog',(viv/'data/verilog/src/glbl.v').as_posix())
    run('xelab','test_tb','glbl','-L','xpm','-L','unisims_ver','-s',target,'-debug','typical')
    run('xsim',target,'-runall')
    log=(out/'xsim.log').read_text(errors='replace')
    if 'PASS ' not in log or 'ERROR:' in log or 'Error:' in log or 'Fatal:' in log:sys.exit(log[-700:])
    print(log[-470:])

if __name__=='__main__':
    for name in sys.argv[1:] or ['h3a']:
        run_test(name)
