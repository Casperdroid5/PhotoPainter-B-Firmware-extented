"""Fit/cover resizer and true decoded PNG/JPEG framebuffer test.
Run with resize_host and render_host executables, Python Pillow/numpy."""
import numpy as np
from PIL import Image
from pathlib import Path
import tempfile,subprocess,sys,os
resize=Path(sys.argv[1]).resolve();render=Path(sys.argv[2]).resolve()
env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
rng=np.random.default_rng(42)
def run(args,**kw):
    p=subprocess.run(args,env=env,check=True,capture_output=True,**kw)
    assert not p.stderr,p.stderr
    return p.stdout
def layout(sw,sh,tw,th):
    if tw*sh<=th*sw:w,h=tw,max(1,sh*tw//sw)
    else:w,h=max(1,sw*th//sh),th
    x,y=(tw-w)//2,(th-h)//2
    return x,y,w,h
for sw,sh,tw,th in [(904,839,800,480),(1920,1080,800,480),(1080,1920,480,800),
                    (1,1,800,480),(2,2,480,800),(800,480,800,480),(480,800,480,800),
                    (800,2,800,480),(2,800,480,800),(4032,3024,800,480),
                    (317,213,800,480),(213,317,480,800),(640,480,800,480),
                    (3,1,480,800),(1,3,480,800)]:
    a=rng.integers(0,256,(sh,sw,3),dtype=np.uint8)
    x,y,w,h=layout(sw,sh,tw,th)
    mask=np.ones((th,tw),bool);mask[y:y+h,x:x+w]=False
    expected=np.array(Image.fromarray(a).resize((w,h),Image.Resampling.BICUBIC))
    for color in ("black","white"):
        result=np.frombuffer(run([resize,str(sw),str(sh),str(tw),str(th),color],input=a.tobytes()),dtype=np.uint8).reshape(th,tw,3)
        assert np.all(result[mask]==(0 if color=="black" else 255))
        d=np.abs(result[y:y+h,x:x+w].astype(int)-expected)
        assert d.max()<=2 and d.mean()<0.1,(sw,sh,d.max(),d.mean())
    print(f"fit geometry {sw}x{sh}->{tw}x{th}: {w}x{h} at {x},{y}, both borders PASS",flush=True)

# Full decoder/render integration: exact ink codes in fit border, no writes
# outside framebuffer, every pixel once (render_host C asserts).
with tempfile.TemporaryDirectory() as d:
    d=Path(d)
    for sw,sh in [(904,839),(839,904),(1920,1080),(1080,1920),(101,100),(800,480)]:
        a=rng.integers(0,256,(sh,sw,3),dtype=np.uint8)
        img=Image.fromarray(a)
        tw,th=(800,480) if sw>sh else (480,800)
        x,y,w,h=layout(sw,sh,tw,th)
        mask=np.ones((th,tw),bool);mask[y:y+h,x:x+w]=False
        for ext in ("png","jpg"):
            f=d/f"input.{ext}";img.save(f)
            for color in ("black","white"):
                for mode in ("ink-vivid",):
                    path=d/"frame.raw"
                    run([render,ext,mode,f,path,color])
                    b=np.fromfile(path,dtype=np.uint8).reshape(th,tw)
                    assert np.isin(b,[0,1,2,3,5,6]).all()
                    # JPEG IDCT descale can truncate odd dimensions, giving
                    # at most a one-pixel difference in fit boundary.
                    interior=mask.copy()
                    interior[max(0,y-1):min(th,y+h+1),max(0,x-1):min(tw,x+w+1)]=False
                    assert np.all(b[interior]==(0 if color=="black" else 1))
        print(f"native PNG/JPEG fit {sw}x{sh}: 4 combinations PASS",flush=True)
print("All fit tests passed",flush=True)
