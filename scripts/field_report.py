"""Verify diagnostic probes directly against their saved NXV1 packets before plotting."""
import json,csv,sys,struct,binascii,itertools
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
from matplotlib import pyplot as plt
import numpy as np
def read(path,label):
    with (path/label).open()as fd:rows=list(csv.reader(fd))[1:]
    rates=[]
    for j,row in enumerate(rows):
        ms,seq,led,state,x,y,held,edge,*rest=(int(x,0) for x in row)
        packet=(path/('%04d.pkt'%j)).read_bytes()
        assert packet[:5]==b'NXV1\x01'
        assert binascii.crc_hqx(packet[4:-2],65535)==int.from_bytes(packet[-2:],'big')
        led2,seq2,sts,pc=struct.unpack_from('<HBBI',packet,8)
        assert seq%4==3 and led2==led and seq2==seq
        assert pc==((y&1023)<<20)|((x&1023)<<10)|(state<<8)|(edge<<3)|held
        if state!=2:assert x==y==0
        rates.append([ms,led,state,x,y,held,edge,*rest])
    return np.array(rates)
root=Path('out/r5b')
out=Path('outputs')
a=read(root/'field1','live.csv')
s=json.loads((root/'field1/summary.json').read_bytes())
assert not s['crc'] and s['observations']==len(a)
def intervals(col):
    return [[int(key),int(group[0][0]),int(group[-1][0])] for key,g in itertools.groupby(a,key=lambda r:r[col])for group in [list(g)]]
info=dict(sensor_states=intervals(2),game_states=intervals(1),observed_holds=intervals(5),button_counts_urd=s['count_urd'],
          error_samples=int(sum(a[:,2]==3)),off_nonzero=int(np.count_nonzero(a[a[:,2]==0,3:5])),observations=len(a))
assert list(k[0] for k in info['game_states'])[:7]==[4096,4384,4512,4384,4640,4384,5408]
assert s['bounds']==[[-384,384],[-384,384]] and s['peak_shots']==s['peak_audio']==30
assert min(s['count_urd'])>=1 and a[-1,2]==0
plt.style.use('seaborn-v0_8-whitegrid')
fig,axs=plt.subplots(4,1,figsize=(12,8),height_ratios=[1,2,1,1.4])
t=a[:,0]*.001
axs[0].step(t,a[:,2],where='post',color='#007468')
axs[0].set_yticks([0,1,2,3],['OFF','CAL','ON','ERR'])
axs[0].set_title('R5b  /  On-board controls  /  NXV1 slot 3  /  Host receive time in seconds',loc='left',weight='bold')
axs[1].plot(t,a[:,3]*8*30*360/262144,label='Yaw command',color='#1565aa')
axs[1].plot(t,a[:,4]*5*30*360/262144,label='Pitch command',color='#c85417')
axs[1].legend(ncol=2,loc='upper center',bbox_to_anchor=(.62,.97));axs[1].set_ylabel('Rate (deg/s)')
for row in axs[:2]:row.set_xlim(28,130)
stage={4096:0,4384:1,4512:2,4640:3,5408:4}
axs[2].step(t,[stage.get(int(x),0)for x in a[:,1]],where='post',color='#007468')
axs[2].set_yticks(range(5),['READY','PLAY','RELOAD','PAUSE','OVER'])
for j,label,c in [(7,'Shots','#1565aa'),(8,'Audio events','#cb4f14')]:
    axs[3].step(t,a[:,j],label=label,where='post',color=c,ls='-' if j==7 else '--',lw=2)
axs[3].fill_between(t,0,30,where=(a[:,5]&1)>0,alpha=.15,label='BTNU held, sampled',step='post')
axs[3].legend(ncol=3,loc='lower right');axs[3].set_ylabel('Count')
for row in axs[2:]:row.set_xlim(68,94)
axs[3].set_xlabel('Time (s)   /   Shot and sound counts use separate diagnostic slots')
fig.tight_layout();fig.savefig(out/'field.png');plt.close(fig)
if len(sys.argv)>1:
    d=root/sys.argv[1]
    b=read(d,'snapshot.csv')
    st=json.loads((d/'result.json').read_bytes())
    assert st['records']==len(b) and not st['crc']
    info['cpu_snapshots']=st
    u=b[:,0]*.001
    play=(b[:,1]>>8)==17
    if st['nonzero']:
        fig,ax=plt.subplots(3,1,figsize=(12,6),sharex=True)
        ax[0].step(u,b[:,2],where='post',color='#007468')
        ax[0].set_yticks([0,1,2,3],['OFF','CAL','ON','ERR'])
        ax[0].set_title('R5b  /  RV32I control snapshots  /  Green shading marks PLAY',loc='left',weight='bold')
        ax[1].plot(u,b[:,3],label='Yaw');ax[1].plot(u,b[:,4],label='Pitch');ax[1].legend(ncol=2)
        ax[1].set_ylabel('Rate code')
        ax[2].bar(u,b[:,7],width=.15,color='#1565aa')
        ax[2].set_ylabel('Mouse dx');ax[2].set_xlabel('Host receive time (s)')
        for row in ax:
            row.axvspan(u[play].min(),u[play].max(),color='#13b592',alpha=.08)
            row.set_xlim(u[play].min()-3,u[play].max()+1)
        fig.tight_layout();fig.savefig(out/'mix.png');plt.close(fig)
(out/'field.json').write_text(json.dumps(info,indent=1))
print('PASS real input observation, game transitions and diagnostic packet checks',info['button_counts_urd'],info.get('cpu_snapshots'))
