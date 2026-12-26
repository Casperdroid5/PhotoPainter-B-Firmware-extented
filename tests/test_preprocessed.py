"""Direct native/calibrated PNG and late-mismatch fallback, including portrait fit."""
import os,sys,subprocess,tempfile
from pathlib import Path
import numpy as np
from PIL import Image
render=Path(sys.argv[1]).resolve();pair=Path(sys.argv[2]).resolve()
env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
rng=np.random.default_rng(8)
codes=np.array([0,1,2,3,5,6],dtype=np.uint8)
native=np.array([[0,0,0],[255,255,255],[255,255,0],[255,0,0],[0,0,255],[0,255,0]],np.uint8)
cal=np.array([[2,2,2],[190,200,200],[205,202,0],[135,19,0],[5,64,158],[39,102,60]],np.uint8)
def run(args,cfg=None):
    e=env.copy()
    if cfg:e["PP_TEST_CONFIG"]=cfg
    p=subprocess.run(args,env=e,capture_output=True,check=True)
    assert not p.stderr,p.stderr
    return p.stdout
with tempfile.TemporaryDirectory() as d:
    d=Path(d);f=d/"input.png";out=d/"out.raw"
    for pal in (native,cal):
        for w,h in ((800,480),(480,800)):
            idx=rng.integers(0,6,(h,w))
            rgb=pal[idx]
            for kind in ("RGB","RGBA","P"):
                if kind=="P":
                    im=Image.fromarray(idx.astype(np.uint8),"P");im.putpalette(pal.ravel().tolist()+[0]*(768-18))
                else:im=Image.fromarray(rgb).convert(kind)
                im.save(f)
                msg=run([render,"png","ink-vivid",f,out])
                assert b"direct rendering" in msg
                assert np.array_equal(np.fromfile(out,np.uint8).reshape(h,w),codes[idx])
    rgb=native[idx].copy();rgb[-1,-1]=[123,45,67];Image.fromarray(rgb).save(f)
    run([render,"png","ink-vivid",f,out]);a=out.read_bytes()
    run([render,"png","ink-vivid",f,out],"168,100,100,72,0,0,0")
    assert a==out.read_bytes()
    print("Both palettes, RGB/RGBA/indexed, two orientations and late miss fallback PASS",flush=True)
    left=d/"left.png";right=d/"right.png"
    Image.new("RGB",(200,400),(135,19,0)).save(left)
    Image.new("RGB",(300,400),(5,64,158)).save(right)
    run([pair,"ink-vivid","2","0","fit",left,right,out])
    a=np.fromfile(out,np.uint8).reshape(480,800)
    assert np.all(a[:,399:401]==0) and np.all(a[:,100:250]==3) and np.all(a[:,500:700]==5)
    print("Direct prepared portrait pair and divider PASS",flush=True)
