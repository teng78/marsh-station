from pathlib import Path
src=bytes.fromhex(Path('rtl/pcm.hex').read_text())
assert len(src)==18120
shot=bytes(128+round((v-128)*min(1,i/22,(1079-i)/369)) for i,v in enumerate(src[276:1356]))
assert len(shot)==1080 and shot[0]==shot[-1]==128
Path('rtl/r1pcm.hex').write_text(''.join('%02x\n'%b for b in shot+src[9720:]))
Path('rtl/tail.hex').write_text(''.join('%02x\n'%b for b in shot))
