"""Pack the user's US TMNT-R and World Simpsons-J and Asterix AAD ROMs. Filenames may differ."""
from pathlib import Path
from zipfile import ZipFile
import sys,struct
dest=Path('build/konami')
dest.mkdir(exist_ok=True,parents=True)
def interleave(b,unit):
    a=bytearray(len(b))
    mid=len(b)//2
    for i in range(unit):
        a[i::2*unit]=b[i:mid:unit]
        a[unit+i::2*unit]=b[mid+i::unit]
    return bytes(a)
def get(s):
    return b''.join(rom[i] for i in s.split())
def sprites(b):
    # Address decoder from MAME's TMNT driver. The input 32-bit words
    # already contain 8 packed pixels after joining the two ROM halves.
    rows=['33333333','00555555','11000777','22111009','44222110',
          '56444221','65666442','77778664','88887886','99999998']
    lut=[[4*sum(((j>>int(row[k]))&1)<<i for i,row in enumerate(rows))
          for j in range(1024)] for k in range(8)]
    prom=get('abd82680')
    out=bytearray()
    for base in range(0,len(b),4096):
        for offset in lut[prom[base>>13]&7]:
            out.extend(b[base+offset:base+offset+4][::-1])
    return out
def tiles(b):
    # K052109 four bitplanes into adjacent nibbles, MSB first.
    tab=[sum(((x>>(7-i))&1)<<(28-i*4) for i in range(8)) for x in range(256)]
    return b''.join(struct.pack('>I',tab[a]|tab[b]<<1|tab[c]<<2|tab[d]<<3)
                    for a,b,c,d in struct.iter_unpack('4B',b))
for game,archive in [('TMNT','tmntu'),('SIMPSONS','simpsons4pa'),('ASTERIX','asterixaad')]:
    if len(sys.argv)>2 and game!=sys.argv[2].upper():continue
    with ZipFile(Path(sys.argv[1])/(archive+'.zip')) as z:
        rom={f'{e.CRC:08x}':z.read(e) for e in z.infolist()}
    if game=='ASTERIX':
        main=interleave(get('3fae5f1f 171f0ba0'),1)+interleave(get('8223ebdc 9f351828'),1)
        tile=interleave(get('b9da8e9c 7eb07a81'),2)
        spr=interleave(get('c41278fe 32efdbc4'),2)
        z80=get('d3d0d77b')
        pcm=get('6df9ec0e')
        assert [len(x) for x in (main,z80,tile,spr,pcm)]==[524288,65536,1048576,4194304,2097152]
    elif game=='TMNT':
        main=interleave(get('a7f61195 661e056a'),1)+interleave(get('de047bb6 d86a0888'),1)
        tile=interleave(get('db4769a8 8069cd2e'),2)
        tile=b''.join(tile[i:i+4][::-1] for i in range(0,len(tile),4))
        spr=sprites(interleave(get('b5239a44 dd51adef 1f324eed d4bd9984'),2))
        z80=get('1692a6d6')
        pcm=get('e2ac3063 2dfd674b fca078c7')
        assert [len(x) for x in (main,z80,tile,spr,pcm)]==[393216,32768,1048576,2097152,786432]
    else:
        main=get('580ce1d6 9f843def aade2abd 479e12f2')
        tile=tiles(interleave(get('ba1ec910 cf2bbcab'),2))
        spr=interleave(interleave(get('7de500ad aa085093 577dbd53 55fab05d'),2),2)
        z80=get('866b7a35')
        pcm=get('1397a73b 78778013')
        assert [len(x) for x in (main,z80,tile,spr,pcm)]==[524288,131072,1048576,4194304,1310720]
    path=dest/(game+'.KON')
    path.write_bytes(main+z80+tile+spr+pcm)
    print(path,path.stat().st_size)
