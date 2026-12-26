"""Integration with V5 actual image decoders, fit and paired frame layout."""
import os,sys,subprocess,tempfile
from pathlib import Path
import numpy as np
from PIL import Image
render,paired=map(lambda p:Path(p).resolve(),sys.argv[1:3])
env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
modes=("ink-vivid",)
def run(args):
    p=subprocess.run(args,env=env,capture_output=True,check=True)
    assert not p.stderr,p.stderr
def frame(f,w=800,h=480):
    a=np.fromfile(f,dtype=np.uint8).reshape(h,w)
    assert np.isin(a,[0,1,2,3,5,6]).all()
    return a
with tempfile.TemporaryDirectory() as d:
    d=Path(d);out=d/"frame.raw"
    for rgb,code,name in [((230,200,18),2,"yellow"),((32,32,32),0,"gray"),((255,0,0),3,"red"),((0,0,255),5,"blue")]:
        for ext in ("jpg","png"):
            for sw,sh in ((800,480),(480,800)):
                f=d/f"{name}-{sw}.{ext}";Image.new("RGB",(sw,sh),rgb).save(f)
                for mode in modes:
                    for fit in ("cover","white"):
                        args=[render,ext,mode,f,out]+(["white"] if fit=="white" else [])
                        run(args)
                        b=frame(out,sw,sh)
                        assert np.mean(b[10:-10,10:-10]==code)>.995,(mode,ext,rgb,sw,fit)
    print("32 full decoder variants (2 formats, 2 orientations, 4 colors, fit/cover) PASS",flush=True)
    for mode in modes:
        for fit in ("fit","cover"):
            for ext in ("jpg","png"):
                run([paired,mode,"2","0",fit,d/f"red-480.{ext}",d/f"blue-480.{ext}",out])
                b=frame(out)
                assert np.all(b[:,399:401]==0)
                assert np.mean(b[130:350,125:275]==3)>.99
                assert np.mean(b[130:350,525:675]==5)>.99
    print("4 portrait pair variants (fit/cover, JPEG/PNG), exact divider PASS",flush=True)
