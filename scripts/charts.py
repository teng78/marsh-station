"""Render electrical stimulus / response traces, with physical capture kept separate."""
import numpy as np
import csv,json,sys
from pathlib import Path as P
import matplotlib
matplotlib.use('Agg')
from matplotlib import pyplot as plt
out=P('outputs')
def capture(p):
 f=out/'bench'/p
 a=np.loadtxt(f,dtype=str,delimiter=',',skiprows=1)
 # Saving tag 0..9 as one 5ms row does not make it simultaneous.
 x=np.array([[int(z,16) for z in row] for row in a[:,1:]],np.uint32)
 t=a[:,0].astype(float);n=x[:,3]>>16
 counts=int(np.sum(np.diff(n.astype(int))%65536))
 def axis(z):return (z&65535).astype(np.int16).astype(float)
 xyz=np.column_stack((axis(x[:,2]),axis(x[:,2]>>16),axis(x[:,3])))
 def rate(sh):return ((x[:,7]>>sh&1023).astype(int)+512)%1024-512
 def stats(v):return [round(float(i),3)for i in v]
 info=dict(records=len(x),seconds=round(len(x)*.005,3),id=sorted(set('%08x'%i for i in x[:,0])),
          config=sorted(set('%04x'%i for i in x[:,1]>>16)),faults=int(np.count_nonzero(x[:,1]&240)),
          online=int(sum(x[:,1]&1)),nominal_samples_Hz=round(counts*200/(len(n)-1),3),
          buttons=[int(i) for i in [x[-1,8]&255,x[-1,8]>>8&255,x[-1,8]>>16&255]],
          enabled=int(sum((x[:,1]>>1)&1)),calibrated=int(sum((x[:,1]>>2)&1)),
          raw_mean=stats(xyz.mean(0)),raw_std=stats(xyz.std(0)),raw_min=stats(xyz.min(0)),raw_max=stats(xyz.max(0)),
          norm_mean=round(float(np.linalg.norm(xyz.mean(0))),3),rates=[[int(rate(s).min()),int(rate(s).max())]for s in (10,20)])
 print(p,info)
 assert info['id']==['a5ad1df2'] and info['config']==['1412']
 if p.startswith('motion') and info['enabled']:
    use=np.flatnonzero(x[:,1]&2)
    k=slice(max(0,use[0]-400),use[-1]+2000)
    fig,ax=plt.subplots(3,1,figsize=(12,6),sharex=True)
    ax[0].plot(t[k],xyz[k]);ax[0].legend('XYZ',ncol=3)
    ax[1].plot(t[k],rate(10)[k]*8*30*360/262144,label='Yaw')
    ax[1].plot(t[k],rate(20)[k]*5*30*360/262144,label='Pitch')
    ax[1].legend(ncol=2);ax[1].set_ylabel('deg/s')
    for j,label in enumerate(['U','R','D','SW2']):ax[2].plot(t[k],2*j+((x[k,1]>>(8+j))&1),label=label)
    ax[2].legend(ncol=4)
    ax[2].set_xlabel('seconds / host receive time')
    ax[0].set_title('Physical board / ADXL362 / raw counts, camera rates and debounced levels')
    fig.tight_layout();fig.savefig(out/'physical.png');plt.close(fig)
 return info
def traces():
 plt.style.use('seaborn-v0_8-darkgrid')
 f=out/'sim';f.mkdir(exist_ok=True)
 for n in ['tilt','buttons']:(f/(n+'.csv')).write_bytes(P('out/sim_tilt3/'+n+'.csv').read_bytes())
 t=np.genfromtxt(f/'tilt.csv',names=True,delimiter=',')[:143]
 b=np.genfromtxt(f/'buttons.csv',names=True,delimiter=',')
 b=b[b['clk']>b['clk'].max()-55000]
 g=np.genfromtxt(out/'shots.csv',names=True,delimiter=',')
 g=g[g['source']==7]
 fig,a=plt.subplots(4,1,figsize=(12,8),sharex=True)
 for n,color in zip('URD',['#164570','#047b6f','#a45121']):
    j='URD'.index(n)
    for key,k,style in [(n,0,'-'),('held_'+n,1,'-'),('make_'+n,2,'--')]:
        a[k].step((b['clk']-b['clk'][0])/100,b[key]+j*1.3,style,where='post',label=n,color=color)
    a[3].step((b['clk']-b['clk'][0])/100,b['n'+n],where='post',label=n,color=color)
 for row,lab in zip(a,['Raw','Stable','Pending','Count']):
    row.set_ylabel(lab);row.legend(ncol=3,loc='upper left')
 a[0].set_title('XSIM / 20 ms debounce / scaled time / U fire, R reload, D pause')
 a[3].set_xlabel('Equivalent button time (ms)    |    100 clocks/ms in test, 50,000 clocks/ms on board')
 fig.tight_layout();fig.savefig(out/'buttons.png');plt.close(fig)
 fig,a=plt.subplots(3,1,figsize=(12,7))
 a[0].plot(t['x'],label='X');a[0].plot(t['fx'],label='filtered X');a[0].plot(t['y'],label='Y');a[0].plot(t['fy'],label='filtered Y')
 a[0].set_ylabel('mg');a[0].set_title('XSIM / isolated spike, dead zone, saturation, reversal, OFF and re-zero')
 a[1].plot(t['yaw']*8*30*360/262144,label='Yaw');a[1].plot(t['pitch']*5*30*360/262144,label='Pitch');a[1].set_xlabel('Valid sample');a[1].set_ylabel('deg/s')
 a[2].step(g['ms'],g['held']*0.7+1.2,label='Space / left')
 a[2].step(g['ms'],g['up']*.7+2.3,label='BTNU')
 a[2].vlines(g['ms'][g['shot']==1],0,1,label='Shot',color='#ab4130',lw=3)
 a[2].set_xlabel('Game time (ms)');a[2].set_title('C / 100 ms shot spacing, last source released at 1100 ms')
 for row in a:row.legend(ncol=4,loc='upper left')
 fig.tight_layout();fig.savefig(out/'tilt.png');plt.close(fig)
if __name__=='__main__':
 traces()
 vals={p:capture(p) for p in sys.argv[1:]}
 (out/'bench/summary.json').write_text(json.dumps(vals,indent=1))
