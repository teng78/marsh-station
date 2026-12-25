"""Check the actual load image, linked symbols, ROM dictionary and native row DMA bounds."""
from pathlib import Path
import json,re,struct,zlib,csv
root=Path(__file__).resolve().parents[1]
def text(name):return (root/name).read_text(encoding='utf-8-sig')
def validate(ranges,lo,hi):
 end=lo
 for a,b,name in sorted(ranges):
    if not (end<=a<b<=hi):raise ValueError('overlap or out of range '+name)
    end=b
def budget():
 if not __debug__:raise RuntimeError('assertions required')
 M={k:int(n,16) for k,n in re.findall(r"H1_(\w+)\s+32'h([0-9a-f]+)",text('generated/h1_map.vh'))}
 N={t[2]:int(t[0],16) for t in (s.split() for s in text('out/app/main.nm').splitlines()) if len(t)==3}
 defs={k:int(n) for k,n in re.findall(r'define (\w+) (\d+)',text('generated/image.vh'))}
 manifest=json.loads(text('boot/manifest.json'))
 raw=(root/'boot/image.bin').read_bytes()
 ranges=[];segments={}
 def reserve(a,b,k):
    ranges.append((a,b,k));segments[k]=dict(start=hex(a),last=hex(b-1),size=b-a)
 assert M['DDR_SIZE']==128<<20 and M['DDR_END']-M['DDR_BASE']==M['DDR_SIZE']
 assert M['ASSETS_END']==0x81000000 and M['ASSETS_BASE']==0x80a00000
 expected=[0x80000000,0x80200000,0x80ab0000,0x80a80000,0x80a00000]
 assert [s['addr']for s in manifest['segments']]==expected
 for k,s in zip(('code','rodata','reload','score','sprites'),manifest['segments']):
    a,b=s['addr'],s['addr']+s['mem'];p,n=s['offset'],s['file']
    assert n==s['mem'] and p+n<=len(raw) and zlib.crc32(raw[p:p+n])==s['crc']
    if k in ('reload','score','sprites'):assert s['flags']==4 and M['ASSETS_BASE']<=a and b<=M['ASSETS_END']
    reserve(a,b,k)
 assert segments['code']['size']<=0x200000 and segments['rodata']['size']<=16384
 assert segments['score']['size']==0x27b00 and segments['sprites']['size']==47*8192
 lengths={k:N['__'+k+'_end']-N['__app_start']for k in ('desktop','demo','shell')}
 reserve(N['__app_start'],N['__app_start']+max(lengths.values()),'overlay')
 for k,l,r in [('demo_stack','demo_floor','demo_top'),('guard','guard','stack_base'),('stack','stack_base','stack_top'),('pool','pool_start','pool_end')]:
    reserve(N['__'+l],N['__'+r],k)
 assert N['__viz_start']==0x100000 and N['__viz_end']<=0x108000 and N['__viz_end']%64==0
 reserve(N['__game_start'],N['__game_end'],'game_state')
 assert lengths['demo']==0 and segments['game_state']['size']==3312
 assert N['__game_start']==0x80218000 and N['__game_start']>=N['__vfs_end']
 assert segments['reload']['size']==8192
 reserve(N['__vfs_start'],N['__vfs_end'],'vfs')
 reserve(0x80210000,N['__classic_end'],'classic')
 assert N['__stack_top']-N['__stack_base']==16384 and segments['pool']['size']==65536
 for k in ['FB0','FB1']:
    a=M[k+'_BASE'];b=M[k+'_END']
    assert a%4096==0 and b-a==1048576 and a+960000<=b
    reserve(a,b,k)
    cmds=0
    for row in range(600):
        p=a+1600*row;last=p+1600
        while p<last:
            q=min(last,(p&~255)+256)
            assert not p%16 and 1<=(q-p)//16<=16 and p>>12==(q-1)>>12 and q<=b
            cmds+=1;p=q
    assert cmds==4200
 validate(ranges,M['DDR_BASE'],M['ASSETS_END'])
 # The SPI emulator has independent address limits. DDR headroom cannot pay for a larger bitstream ROM.
 assert M['USER_SIZE']==112<<20 and M['USER_BASE']==M['ASSETS_END'] and M['USER_END']==M['DDR_END']
 for a,b,k in [(0x81000000,0x81001000,'prefs'),(0x81001000,0x81002000,'nodes'),(0x81002000,0x81003000,'scratch'),(0x81010000,0x81050000,'workspace'),(0x81060000,0x81060004,'ddr_probe')]:
    reserve(a,b,k)
 validate(ranges,M['DDR_BASE'],M['DDR_END'])
 assert defs['MUSIC_OFFSET']<=2**17 and defs['PREFIX']==defs['MUSIC_OFFSET']+162560 and defs['IMAGE_SIZE']==(len(raw)+255)&~255
 assert defs['WORDS']<=4096 and defs['MAP64']<=8192 and defs['MAP16']<=16384 and defs['MAP4']<=16384
 for k in (64,16,4):assert max(int(x,16)for x in text('boot/r%d.hex'%k).split())<=4095
 rows=[list(map(int,a[1:])) for a in csv.reader(text('outputs/raster.csv').splitlines())]
 rows.extend(list(map(int,a[1:])) for a in csv.reader(text('outputs/viz.csv').splitlines()))
 assert all(k<=256 and n==960000 for k,_,n,_ in rows)
 # Deliberate collisions and boundary overshoots must all fail.
 for a,b in [(0x80a00000,0x80a00010),(0x809fffe0,0x80a00030),(0x81000000,0x81000001)]:
    try:validate(ranges+[(a,b,'injected')],M['DDR_BASE'],M['DDR_END'])
    except ValueError:continue
    raise AssertionError('allocation not rejected')
 return dict(tcm_used=N["__viz_end"]-N["__viz_start"],segments=segments,overlay_bytes=lengths,physical=M['DDR_SIZE'],mapped=M['DDR_END']-M['DDR_BASE'],user_bytes=M['USER_SIZE'],user_free_tail=M['DDR_END']-0x81061000,
     outside_aperture=0,asset_free=M['ASSETS_SIZE']-segments['reload']['size']-segments['score']['size']-segments['sprites']['size'],
     asset_contiguous_tail=M['ASSETS_END']-(0x80ab0000+segments['reload']['size']),per_page_slack=M['FB0_SIZE']-960000,
     rom_prefix_address_headroom=2**17-defs['MUSIC_OFFSET'],max_list=max(r[0] for r in rows),max_texture_bytes=max(r[1] for r in rows),
     page_bytes=960000,stride=1600,format="aux+RGB little endian, R:G:B=4:4:4",pixel_Hz=40000000,vga_read_Bs=960000*40000000/(1056*628),
     frame_write_Bs_30=28800000,overruns_rejected=3)
if __name__=='__main__':
 summary=budget()
 (root/'outputs/memory.json').write_text(json.dumps(summary,indent=2))
 print('PASS allocations, 8400 legal bursts, asset free',summary['asset_free'],'unmapped',summary['outside_aperture'])
