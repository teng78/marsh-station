"""Check routed hardware, board mapping and simulations before JTAG."""
from pathlib import Path
import os
import hashlib,sys,re,json,xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
board=Path(os.environ["XILINX_VIVADO"]) / "data/boards/board_files/nexys-a7-100t/D.0/1.2"
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def get(p):return p.read_text(encoding='utf8',errors='replace')
def source_check():
    frozen=json.loads(get(root/'outputs/candidate12.json'))
    current={p.relative_to(root).as_posix():sha(p)
             for folder in 'app boot generated h12 h13 constraints rtl'.split()
             for p in (root/folder).rglob('*') if p.is_file() and '__pycache__' not in p.parts}
    assert frozen==current,sorted(set(frozen.items())^set(current.items()))[:5]

def sim_check(preflight):
    runs={
        'button12':'R12 physical BTNU pin through 20ms debounce',
        'tilt12':'tilt SPI, 32 stable',
        'probe12':'R6 RV32I heat step 1',
        'source12':'R9 34 SPI pages',
        'dual12':'R2 UART bit-level exclusivity',
        'bounds12':'R2 native VGA matched      480000 pixels',
        'shot12':'R1 30 complete shots, 21 chunks, 8400 identical samples/32 DMA bursts',
        'audio12':'R2 PCM bit comparison',
        'volume12':'5 master levels, 5400 PCM duty',
        'aperture12':'R2 aperture, 50 bands',
        'surface12':'R5 C bilinear heat',
        'concurrent12':'R2 concurrent 480000 px',
        'hid12':'R1-B open drain',
        'bad12':'R1 MIG/SPI timeout',
        'policy12':'R1 sealed permissions',
    }
    image=sha(root/'boot/image.bin')
    def log(run):
        d=root/'out'/('sim_'+run)
        assert sha(d/'boot/image.bin')==image,run
        s=get(d/'xsim.log')
        assert 'xsim {'+run+'}' in s and not any(k in s for k in ('Fatal:','Error:','ERROR:')),run
        return s
    for run,msg in runs.items():
        s=log(run)
        assert 'PASS '+msg in s and '$finish called at time' in s,run
        if run=='tilt12':
            for extra in ('ADXL362 cold=240 runtime=31 one-shot soft recovery','18 poses through SPI',
                          'all 65536 tilt projections','R12 BTNU desktop bounce'):
                assert 'PASS '+extra in s,extra
    full=log('full12')
    done=all(k in full for k in ('signature=03f711ac','R5 C returned all','PASS R5 game DDR panorama','$finish called at time'))
    # A pending long run is permitted for preflight. Never accept a stopped or failed run.
    assert done or (preflight and '$finish' not in full and 'Exiting xsim' not in full),'full12'
    return dict(r12=list(runs),system='full12',firmware_sha256=image),done

def tour_check():
    d=root/'outputs/tour12_rv'
    log=get(d/'run.log')
    assert 'PASS 18 stages, complete tour + loop rollover' in log
    assert 'PASS Files source and six labs, Terminal six labs + game' in log and 'no Flash during tour OK.' in log
    hashes={name:val for val,name in (line.split('  ',1) for line in get(d/'inputs.sha256').splitlines())}
    assert set(hashes)==set('boot/image.bin out/app/code.bin out/app/data.bin out/app/main.nm generated/stores.vh rtl/rv32_core.v sim/tour12_rv.cpp scripts/tour12_rv.sh'.split())
    assert all(sha(root/k)==v for k,v in hashes.items())

def check(tag,preflight=False):
    if not __debug__:raise SystemExit('Do not run optimized')
    assert re.fullmatch('r12[a-z0-9]+',tag)
    out=root/'out'/tag
    assert sha(root/'rollback/r9f.bit')=='8ce92bf86fda3513188f5ff7bd7a9a079bb8a5fd1cd1eb26f1bfe07a688c1aca'
    assert sha(root/'rollback/r4a.bit')=='cfaf7ac853c5dea6b9c0d706097963670da4e2e78378f23a98c5c507ccb2a2ce'
    assert sha(root/'rollback/r3a.bit')=='39ec8edfbc2648688eb4a3809e6da7b0ec94ac722936fd9d556b872063d50e6f'
    assert sha(root/'rollback/r2d.bit')=='c1d97aecef8c3e2f96ca1ab6f5b40b2005639663ec1ac6b2d2964154258d88a0'
    assert sha(root/'rollback/r1a.bit')=='6f66239952b10276c0b96193075e478f602b05be591333f19c2ea61bb28b3192'
    assert sha(root/'rollback/h6a.bit')=='abb0798178f624255fba5dae8e41fabc8abb62d2b2d96db242c33b7fdbae3f87'
    assert sha(root/'rollback/s3_release.bit')=='6c78c9b28e5a4c73e83f2c1089a855927e6ee22de17063fc0bbfe77e4b6827da'
    assert sha(board/'mig.prj')=='b3bd26e09a9dfcb47de33fe70343c42b5ef7600849ac759c41ca3c1578707770'
    assert sha(board/'part0_pins.xml')=='adf875dc538e1397461a5c43c9d18c0134d9ed6b9a76e8aea555b190bcd12fe1'
    assert sha(root/'out/ip/h1.srcs/sources_1/ip/mig_h1/mig.prj')==sha(board/'mig.prj')
    ddr={p.get('name'):(p.get('PADName'),p.get('IOSTANDARD')) for p in ET.parse(board/'mig.prj').iter('Pin') if p.get('name','').startswith('ddr2')}
    b={p.get('name'):(p.get('loc'),p.get('iostandard')) for p in ET.parse(board/'part0_pins.xml').iter('pin')}
    ip=json.loads(get(root/'outputs/R1_mig.json'))
    assert len(ip)==9 and all(sha(root/k)==v for k,v in ip.items())
    assert 'Reading design checkpoint' in get(root/'out'/(tag+'.log'))
    assert len(ddr)==46
    pins={**ddr,'sys_clk_i':b['clk'],'uart_tx':b['usb_uart_txd'],'reset_n':b['reset']}
    pins.update({f'led[{i}]':b[f'led_16bits_tri_o_{i}'] for i in range(16)})
    pins.update({f'HID_SW[{i}]':b[f'dip_switches_16bits_tri_i_{i}'] for i in range(2)})
    actual={n:(loc,io) for n,loc,io in [l.split() for l in get(out/'pins.tsv').splitlines()]}
    for loc,name in re.findall(r'PACKAGE_PIN\s+(\w+).*?get_ports\s+\{\s*(VGA_\S+?)\s*\}',get(root/'constraints/video.xdc')):
        pins[name]=(loc,'LVCMOS33')
    pins.update({k:(v,'LVCMOS33') for k,v in dict(BTNC='N17',PS2_CLK='F4',PS2_DATA='B2',AUD_PWM='A11',AUD_SD='D12',UART_TXD_IN='C4').items()})
    pins.update({k:(v,'LVCMOS33') for k,v in zip(['QSPI_CSN']+['QSPI_DQ[%d]'%i for i in range(4)],['L13','K17','K18','L14','M14'])})
    pins.update(dict(ACL_MISO=b['acl_miso_i'],ACL_MOSI=b['acl_mosi_i'],ACL_SCLK=b['acl_sclk_i'],ACL_CSN=b['acl_ss_i'],
          SW2=b['dip_switches_16bits_tri_i_2'],BTNU=b['push_buttons_5bits_tri_i_1'],
          BTNR=b['push_buttons_5bits_tri_i_3'],BTND=b['push_buttons_5bits_tri_i_4']))
    assert len(actual)==100 and len(set(x[0] for x in actual.values()))==100
    assert actual==pins,set(actual.items())^set(pins.items())
    clocks={k:float(t) for k,t in re.findall(r'^\s*(\S+)\s+([\d.]+)\s+\{',get(out/'clocks.rpt'),re.M)}
    for k,t in dict(sys_clk_i=10,clk_pll_i=12.308,mem_refclk=3.077,ref_unbuf=5).items():assert clocks[k]==t,(k,clocks[k])
    t=get(out/'timing.rpt')
    assert 'All user specified timing constraints are met.' in t
    fields=next(l.split() for l in t.splitlines() if re.match(r'^\s*-?\d+\.\d+\s+-?\d+\.\d+\s+\d+\s+\d+\s+',l))
    stats=dict(zip('WNS TNS WHS THS WPWS TPWS'.split(),(float(fields[i]) for i in (0,1,4,5,8,9))))
    assert all(x>=0 for x in stats.values())
    assert re.search(r'nets with routing errors\.*\s*:\s+0\s+:',get(out/'route.rpt'))
    drc=get(out/'drc.rpt')
    assert re.search(r'Violations found: 42\b',drc) and 'REQP-1709#1 Warning' in drc and 'dram/u_mig_h1_mig/u_ddr2_infrastructure/' in drc
    # The thirteen DSP48s have 38 advisory pipeline findings. Match each family,
    # DSP instance and pin. Any extra/missing finding or severity change fails.
    expected_dsp={'DPIP-1':{'display/y0':'A','gfx/landscape/r1':'AB',
       'gfx/landscape/radius_reg':'AB','gfx/ty_reg':'AB','sound/track/scaled':'B'},
       'DPOP-1':{'display/y0':'P','gfx/landscape/final_bg2':'P','sound/track/scaled':'P'},
       'DPOP-2':{'display/y0':'P','gfx/landscape/final_bg2':'P','gfx/landscape/radius_reg':'P',
                 'gfx/ty_reg':'P','sound/track/scaled':'P'}}
    for i,ports in enumerate(('AC','AC','AC','','','')):
        key='gfx/shade/blend_return'+('0' if i<3 else '2')+('', '__0','__1')[i%3]
        if ports:expected_dsp['DPIP-1'][key]=ports
        for r in ('DPOP-1','DPOP-2'):expected_dsp[r][key]='P'
    expected_dsp['DPIP-1']['image_source/model/product0']='AC'
    for r in ('DPOP-1','DPOP-2'):expected_dsp[r]['image_source/model/product0']='P'
    dsp=re.findall(r'^(DPIP-1|DPOP-[12])#\d+ Warning\s+[^\n]+\nDSP system_under_test/(\S+) (?:input|output|multiplier stage) system_under_test/\2/([ABCP])\[\d+:0\] is not pipelined',drc,re.M)
    assert sorted(dsp)==sorted((r,k,p) for r,parts in expected_dsp.items() for k,pins_dsp in parts.items() for p in pins_dsp),dsp
    # Only the deliberately unused sense outputs on MOSI, WP and HOLD.
    assert sha(root/'rtl/pins.v')=='2ae32019a876ea3cb2b19b8c23e6f6c7d3fd1f68455e5254467e8e544f0b1fbd'
    assert sorted(re.findall(r'BUFC-1#\d+ Warning\s+Input Buffer Connections\s+Input buffer system_under_test/flash_pads/d(\d)/IBUF .*? has no loads\.',drc))==['0','2','3']
    cdc=get(out/'cdc.rpt')
    assert not re.search(r'CDC-\d+\s+Critical',cdc)
    warnings=[l for l in cdc.splitlines() if re.match(r'^\s*\d+\s+CDC-\d+\s+Warning',l)]
    mig=[l for l in warnings if 'CDC-8' in l and 'dram/u_mig_h1_mig/' in l]
    # Match every bit of just the remaining short XPM asynchronous FIFO output paths.
    assert sha(root/'h12/rtl/crossing.sv')=='1eabc4e5492e7eee13467579dada4afaf6e9c2c051f135b5c047f4be5971b1e4'
    widths={'requests':181,'results':131,'uploads':181,'receipts':131,'flips':6,
        'vblanks':96,'lines':36,'pixels':131,'characters':50,'details':208}
    seen=set()
    for line in warnings:
        if line in mig:continue
        a,b=line.split()[-2:]
        assert 'CDC-15' in line and 'False Path' in line,line
        name=a.split('/')[1]
        assert name in widths,name
        prefix='system_under_test/'+name+'/fifo/gnuram_async_fifo.xpm_fifo_base_inst/gen_sdpram.xpm_memory_base_inst/'
        m=re.fullmatch(re.escape(prefix)+r'gen_wr_a\.gen_word_narrow\.mem_reg_0_15_(\d+)_(\d+)/RAM[ABC](?:_D1)?/CLK',a)
        assert m and b.startswith(prefix+'gen_rd_b.doutb_reg_reg[') and b.endswith(']/D'),(a,b)
        bit=int(b.split('[')[-1].split(']')[0])
        assert int(m[1])<=bit<=int(m[2]) and int(m[2])-int(m[1])<=5
        seen.add((name,bit))
    assert len(mig)==2 and len(warnings)==2+len(seen)
    # Vblank synthesis prunes fields not used by the SoC. The surviving
    # bits are ticket_pop, error, 16 underflow bits and the 16 frame bits.
    live={0,3,*range(16,32),*range(80,96)}
    assert seen=={(name,i) for name,n in widths.items() for i in range(n) if name!='vblanks' or i in live},len(seen)
    assert 'CRITICAL WARNING:' not in get(root/'out'/(tag+'.log'))
    assert abs(clocks['sys_raw']-20)<0.001
    assert abs(clocks['px_raw']-25)<.001
    assert 'VIOLATED' not in get(out/'skew.rpt')
    assert 'Bitgen Completed Successfully' in get(root/'out'/(tag+'.log'))
    source_check()
    origin,full_done=sim_check(preflight)
    if not preflight:tour_check()
    assert sha(root/'rtl/tilt.sv')=='5d3f3bdbcf0051b14fc1a201212dbebb50f65afcf3f38b1e42912d039e1624b1'
    assert sha(root/'rollback/r5d.bit')=='3934e087705615b2bc8b890fd2ca0406625de29a76834ccd3cae2fc763a20d1e'
    assert sha(root/'rollback/r6b.bit')=='023d28e418bbbfafbec2f218cc1283b08cbf2fe837c560a6fc199da2576bb640'
    final=(root/'boot/image.bin').read_bytes()
    assert 's2_mmio #(.AUTH(0))' in get(root/'h13/rtl/system.sv')
    from boot9_verify import inspect
    inspect()
    assert 'PASS bit-clocked SPI reader, all %d bytes'%len(final) in get(root/'outputs/spi9.log')
    assert 'PASS MEM9 independent cache and AXI' in get(root/'outputs/mem9.log')
    assert 'PASS exact RV32I desktop firmware' in get(root/'outputs/desk9/rv.txt')
    assert 'PASS R12 tour gameplay' in get(root/'outputs/game12.log')
    assert 'PASS 3 gains x 3 controls, 12 rounds' in get(root/'outputs/difficulty12.log')
    shell=(root/'outputs/shell12.log').read_bytes()
    assert 'PASS 69 commands, 13 launches, 6 exact sources, 4 exits' in shell.decode('utf-16' if shell.startswith(b'\xff\xfe') else 'utf-8-sig')
    assert 'PASS 18 SPI snapshots' in get(root/'outputs/camera_edges.log')
    wire=json.loads(get(root/'outputs/wire8/evidence.json'))
    assert wire['rgb444']>=9120000 and wire['wrong']==0 and wire['uart']['packets']>=42
    assert 'mismatched_frames=0 bad_rgb332_samples=0' in get(root/'outputs/raster9.txt')
    stats.update(simulation_origin=origin)
    from memory import budget
    assert len(json.loads(get(root/'outputs/reference.json')))==27
    assert budget()==json.loads(get(root/'outputs/memory.json'))
    assert 'PASS projection' in get(root/'outputs/host.log')
    assert sha(root/'boot/image.bin')==json.loads(get(root/'boot/manifest.json'))['sha256']
    assert (out/'candidate.bit').stat().st_size>3000000
    assert 'VIOLATED' not in get(out/'timing.rpt')
    ut=get(out/'util.rpt')
    for label,k in [('Block RAM Tile','bram'),('Slice LUTs','lut'),('Slice Registers','ff'),('DSPs','dsp')]:
        stats[k]=float(re.search(r'\| '+label+r'\s*\|\s*([.0-9]+)',ut).group(1))
    assert stats['bram']<132.5
    stats.update(full_sim_pass=full_done,sha256=sha(out/'candidate.bit'),clocks=clocks,pins=len(actual),MIG_CDC=mig,XPM_CDC=[l for l in warnings if l not in mig],unused_sense=[0,2,3],dsp_pipeline_warnings=dsp)
    print(json.dumps({k:v for k,v in stats.items() if k not in ("XPM_CDC","clocks","dsp_pipeline_warnings")}))
    (out/('preflight.json' if preflight else 'audit.json')).write_text(json.dumps(stats,indent=2))
if __name__=='__main__': check(sys.argv[1],sys.argv[2:]==['--preflight'])
