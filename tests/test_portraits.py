"""Probe, EXIF transform and actual decoder pairing tests (Pillow & NumPy)."""
import os,sys,subprocess,tempfile
from pathlib import Path
import numpy as np
from PIL import Image
probe,paired,single=map(lambda p:Path(p).resolve(),sys.argv[1:4])
env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
def run(args,**kw):
    p=subprocess.run(args,env=env,capture_output=True,**kw)
    assert p.returncode==0,(args,p.returncode,p.stdout[-1000:],p.stderr)
    assert not p.stderr,p.stderr
    return p.stdout
def read_probe(p):
    return tuple(map(int,run([probe,p]).split()))
def read_frame(p,w,h):
    b=np.fromfile(p,dtype=np.uint8).reshape(h,w)
    assert np.isin(b,[0,1,2,3,5,6]).all()
    return b
with tempfile.TemporaryDirectory() as d:
    d=Path(d);out=d/"frame.raw"
    # Exact same JPEG data and geometry except EXIF IFD0 orientation. Native
    # dither is done in stored order and then mapped to the visual orientation.
    a=np.zeros((360,600,3),dtype=np.uint8)
    a[:180,:300]=[255,0,0];a[:180,300:]=[0,255,0]
    a[180:,:300]=[0,0,255];a[180:,300:]=[255,255,0]
    im=Image.fromarray(a)
    refs=[]
    for o in range(1,9):
        f=d/f"exif{o}.jpg";ex=Image.Exif();ex[274]=o;im.save(f,quality=95,subsampling=0,exif=ex)
        assert read_probe(f)==(600,360,o,int(o>=5))
        run([single,"jpg","ink-vivid",f,out])
        w,h=(480,800) if o>=5 else (800,480)
        refs.append(read_frame(out,w,h).copy())
    ref=refs[0]
    transformations=[ref,np.fliplr(ref),np.flipud(np.fliplr(ref)),np.flipud(ref),ref.T,
                     np.rot90(ref,-1),np.flipud(np.fliplr(ref.T)),np.rot90(ref,1)]
    for o,(x,y) in enumerate(zip(refs,transformations),1):assert np.array_equal(x,y),o
    print("All 8 JPEG EXIF orientations: header detection + exact output mapping PASS",flush=True)
    # Test PNG/BMP classification with odd row pitch, square and landscape.
    for wh in [(480,800),(800,480),(400,400),(399,480)]:
        for ext in ("png","bmp","jpg"):
            f=d/f"sample.{ext}";Image.new("RGB",wh,(255,0,0)).save(f)
            assert read_probe(f)==(*wh,1,int(wh[1]>wh[0]))
    bad=d/"bad.jpg";bad.write_bytes(b"\xff\xd8\xff\xe1\xff\xff")
    p=subprocess.run([probe,bad],env=env,capture_output=True);assert p.returncode==2 and not p.stderr
    print("12 dimension probes + malformed JPEG rejection PASS",flush=True)
    # Create portrait sources with constant pure pigment colors. All formats
    # used in both slots; compare divider and region interior on every pixel.
    for color,rgb in (("red",(255,0,0)),("blue",(0,0,255))):
        for ext in ("png","jpg","bmp"):
            Image.new("RGB",(399,700),rgb).save(d/f"{color}.{ext}")
    checks=0
    for le in ("jpg","png","bmp"):
        for re in ("jpg","png","bmp"):
            for fit in ("cover","fit"):
                for divider in (1,2,16):
                    border=(divider%2)
                    run([paired,"ink-vivid",str(divider),str(border),fit,d/f"red.{le}",d/f"blue.{re}",out])
                    b=read_frame(out,800,480);w=(800-divider)//2
                    assert np.all(b[:,w:w+divider]==border)
                    assert np.mean(b[100:380,w//2-40:w//2+40]==3)>.98,(le,re,fit,divider)
                    assert np.mean(b[100:380,600-40:600+40]==5)>.98
                    checks+=1
    print(f"{checks} mixed JPG/PNG/BMP pair combinations, exact divider and ink placement PASS",flush=True)
    # Phone portrait encoded as horizontal via EXIF orientation 6; pair with
    # a real portrait. Also test zero divider and singleton centered fit.
    for mode in ("ink-vivid",):
        run([paired,mode,"0","0","cover",d/"exif6.jpg",d/"blue.png",out])
        b=read_frame(out,800,480)
        # o=6 clockwise: bottom-left blue moves to upper-left.
        if mode=="ink-vivid":assert np.mean(b[30:130,30:130]==5)>.9
        run([paired,mode,"2","0","cover",d/"red.png","-",out])
        b=read_frame(out,800,480)
        assert np.all(b[:,:200]==1) and np.all(b[:,600:]==1)
    print("EXIF phone picture pairs, zero divider, and odd singleton PASS",flush=True)
