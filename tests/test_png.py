"""Portable PNG decoder tests: no display needed, Python stdlib only."""
import struct,zlib,random,subprocess,tempfile,sys
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
SIG=b'\x89PNG\r\n\x1a\n'
def chunk(kind,data):
    return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
def make(w,h,typ,depth,raw,extras=(),split=4096,interlace=0,more=b''):
    hd=struct.pack('>IIBBBBB',w,h,depth,typ,0,0,interlace)
    stream=zlib.compress(raw)+more
    return SIG+chunk(b'IHDR',hd)+b''.join(chunk(k,v) for k,v in extras)+b''.join(chunk(b'IDAT',stream[i:i+split]) for i in range(0,len(stream),split))+chunk(b'IEND',b'')
def paeth(a,b,c):
    p=a+b-c
    return min((a,b,c), key=lambda x:abs(p-x))
def filtered(rows,bpp):
    raw=bytearray();prev=bytes(len(rows[0]))
    for y,row in enumerate(rows):
        f=y%5;raw.append(f)
        for k,x in enumerate(row):
            a=row[k-bpp] if k>=bpp else 0;b=prev[k];c=prev[k-bpp] if k>=bpp else 0
            raw.append((x-[0,a,b,(a+b)//2,paeth(a,b,c)][f])&255)
        prev=row
    return bytes(raw)
def rgb_white(r,g,b,a):
    return bytes((x*a+255*(255-a)+127)//255 for x in (r,g,b))
rng=random.Random(123)
count=0
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'test.png'
    def check(name,data,expected=None,error=None):
        global count
        path.write_bytes(data)
        p=subprocess.run([exe,path],capture_output=True,timeout=20)
        assert b'runtime error' not in p.stderr, (name,p.stderr)
        if expected is not None:
            assert p.returncode==0 and p.stdout==expected,(name,p.returncode,p.stderr,len(p.stdout),len(expected))
        else:
            assert p.returncode!=0 and (error is None or p.returncode==error),(name,p.returncode,p.stderr)
        count+=1
        print(name, 'PASS', p.stderr.decode().strip())
    w,h=129,101
    rows=[rng.randbytes(w*3) for y in range(h)]
    raw=filtered(rows,3); data=make(w,h,2,8,raw)
    check('RGB all five filters, dictionary wrap',data,b''.join(rows))
    check('RGB one-byte IDAT fragmentation',make(w,h,2,8,raw,split=1),b''.join(rows))
    rows=[rng.randbytes(87*4) for y in range(29)]
    expected=b''.join(rgb_white(*row[i:i+4]) for row in rows for i in range(0,len(row),4))
    check('RGBA blend',make(87,29,6,8,filtered(rows,4)),expected)
    rows=[bytes([0,2,17,255,255,0,43,127])]
    expected=b''.join(rgb_white(g,g,g,a) for g,a in zip(rows[0][::2],rows[0][1::2]))
    check('gray alpha',make(4,1,4,8,filtered(rows,2)),expected)
    for depth in (1,2,4,8):
        levels=1<<depth;w=levels+1
        vals=[x%levels for x in range(w)]
        packed=bytearray((w*depth+7)//8)
        for x,v in enumerate(vals): packed[x*depth//8]|=v<<(8-depth-(x*depth%8))
        check(f'grayscale {depth}-bit odd width',make(w,1,0,depth,b'\0'+packed),b''.join(bytes([v*255//(levels-1)])*3 for v in vals))
        palette=bytes(c for v in range(levels) for c in (v*255//(levels-1),0,255-v*255//(levels-1)))
        alphas=bytes(v*255//(levels-1) for v in range(levels))
        check(f'indexed {depth}-bit with tRNS',make(w,1,3,depth,b'\0'+packed,[(b'PLTE',palette),(b'tRNS',alphas)]),
              b''.join(rgb_white(*palette[v*3:v*3+3],alphas[v]) for v in vals))
    check('truecolor tRNS',make(2,1,2,8,b'\0\xff\0\0\0\xff\0',[(b'tRNS',struct.pack('>HHH',255,0,0))]),b'\xff\xff\xff\0\xff\0')
    # Synthetic 4K screenshot; verify every decoded sample.
    w,h=3840,2160
    row=bytes(v for x in range(w) for v in (x%256,64,200))
    check('4K screenshot',make(w,h,2,8,(b'\0'+row)*h),row*h)
    check('bad signature',b'x'+data[1:],error=2)
    bad=bytearray(data); bad[-1]^=1
    check('bad IEND CRC',bad,error=6)
    check('truncated file',data[:-12])
    check('unsupported Adam7',make(1,1,2,8,b'\0\0\0\0',interlace=1),error=3)
    check('unsupported 16bit',make(1,1,0,16,b'\0\0\0'),error=3)
    check('oversize header',make(99999,1,2,8,b'\0'),error=4)
    check('illegal filter',make(1,1,2,8,b'\x05\0\0\0'),error=2)
    check('overlong decompressed stream',make(1,1,2,8,b'\0\0\0\0\0'),error=2)
    check('trailing zlib bytes',make(1,1,2,8,b'\0\0\0\0',more=b'bad'),error=7)
    badz=bytearray(zlib.compress(b'\0\0\0\0'));badz[-1]^=1
    check('failed Adler32',SIG+chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,2,0,0,0))+chunk(b'IDAT',badz)+chunk(b'IEND',b''),error=7)
    check('invalid palette index',make(1,1,3,8,b'\0\x01',[(b'PLTE',b'\0\0\0')]),error=9)
print(f'{count} tests passed')
