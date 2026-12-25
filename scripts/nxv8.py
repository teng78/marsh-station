"""Transport codec matching the pixel observer. Uses no artwork or FPGA globals."""
import binascii,struct
def packet_size(b):
    """Length including CRC of a single NXV packet, or None for a partial header."""
    if len(b)<20:return None
    if b[3]==51:
        if len(b)<108:return None
        return 110+16*sum(int(i).bit_count() for i in b[40:108])
    p=20
    while p<len(b) and b[p] and p<=38420:p+=2
    if p>38420:raise ValueError("RLE overflow")
    if p>=len(b):return None
    if b[3]==50:
        if p+5>len(b):return None
        count=int.from_bytes(b[p+1:p+5],"little")>>23
        if count>256:raise ValueError("Too many commands")
        p+=max(4,16*count)
    return p+3
def crc_ok(b):
    return binascii.crc_hqx(b[4:-2],65535)==int.from_bytes(b[-2:],"big")
def decode(b,seed=None):
    """Return the complete frame. A delta never consumes another delta."""
    if b[:4]!=b'NXV3' or len(b)<110 or len(b)!=packet_size(b) or not crc_ok(b):
        raise ValueError("NXV3 length or CRC")
    camera,env,control,stamp,base,is_key,check=struct.unpack_from('<IIIIBBH',b,20)
    grid=bool(control&1);wet=bool(control&2);epoch=(control>>12)&2047;n=control>>23
    if b[4]>1 or b[5]>16 or b[11]&0xe8!=40 or b[19]!=72:raise ValueError("graphics status")
    if stamp!=0x3856524e or control&4092 or n>256 or is_key>1 or (b[11]>>4^epoch)&1!=1:
        raise ValueError("NXV3 descriptor")
    if is_key:
        if base!=b[10] or check:raise ValueError("Invalid keyframe")
        seed=None
    elif not seed or seed['seq']!=base or seed['crc']!=check or not seed['key'] or seed['page']!=b[4]:
        raise LookupError("Waiting for keyframe")
    elif not 0<((b[10]-base)&255)<=7:
        raise ValueError("Invalid keyframe distance")
    mask=int.from_bytes(b[40:108],"little")
    valid=((1<<n)-1)|(((1<<288)-1)<<256 if grid else 0)
    if mask&~valid:raise ValueError("Map includes unused blocks")
    inherited=0 if seed is None else seed['valid']
    if valid & ~(mask|inherited):raise ValueError("Missing source block")
    data=bytearray(seed['body'] if seed else bytes(8704))
    p=108;bits=mask
    while bits:
        start=16*((bits&-bits).bit_length()-1);bits&=bits-1
        data[start:start+16]=b[p:p+16];p+=16
        if start<4096 and struct.unpack_from('<I',data,start)[0]>>12!=control>>12:
            raise ValueError("Invalid command generation")
    for pos in range(0,16*n,16):
        op=struct.unpack_from('<H',data,pos)[0]&4095
        struct.pack_into('<I',data,pos,(control&0xfffff000)|op)
    cmds=bytes(data[:16*n]);lattice=bytes(data[4096:]) if grid else b''
    # The manifest frame number changes even if the scene was submitted unchanged.
    visual=bytearray(cmds)
    for i in range(0,len(visual),16):
        visual[i+1]&=15;visual[i+2:i+4]=b'\0\0'
    return dict(camera=camera,env=env,commands=cmds,surface=lattice,wet=wet,epoch=epoch,
        seq=b[10],page=b[4],key=bool(is_key),crc=int.from_bytes(b[-2:],'big'),ops=n,
        valid=valid,body=bytes(data),wire=bytes(b),dirty=mask.bit_count(),
        visual=bytes([b[5],control&3])+b[20:28]+visual+lattice)
def replay(b):
    """A standalone .pkt file holds the actual key, then (optionally) one delta."""
    k=packet_size(b)
    if not k or k>len(b):raise ValueError("Incomplete standalone keyframe")
    seed=decode(b[:k])
    if k==len(b):return seed
    frame=decode(b[k:],seed)
    if frame['key']:raise ValueError("Unexpected second key")
    return frame
