"""Validate the new warm area coverage, six-ink anchors, setting limits,
and reference-model accuracy on synthetic wood/skin colour patches.

Reference-model accuracy is not a measurement of a physical panel.
"""
import os
import sys
import runpy
from pathlib import Path
import numpy as np

base=runpy.run_path(str(Path(__file__).with_name("test_ink_baseline.py")))
render=base["render"]
model=runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools/generate_warm_lut.py"))
P=model["palette"]()
pal7=P[[0,1,2,3,0,0,0]]
exe=Path(sys.argv[1]).resolve()

# v8.0.0 mean-patch model errors, recorded with the original host renderer.
# These intentionally moderate warm tones are representative of wood/skin.
samples=[
    ((190,115,53),.342), ((154,92,55),.113), ((212,140,83),.356),
    ((193,134,102),.489), ((115,68,31),.135), ((200,140,110),.445),
    ((245,210,165),.723),
]
def flat(rgb,config=None):
    data=np.tile(np.array(rgb,np.uint8),(128*128,1)).tobytes()
    return render(exe,128,128,data,config)

errs=[]
for rgb,old in samples:
    out=flat(rgb)
    assert set(out)<={0,1,2,3},rgb
    frac=np.bincount(out,minlength=7)/len(out)
    err=np.linalg.norm(frac@pal7-model["linear_rgb"](rgb))
    assert err<old*.65,(rgb,err,old)
    assert err<.10,(rgb,err)
    errs.append(err)
    print(f"PASS: warm mix {rgb}: model error {err:.4f}, v8.0.0 {old:.3f}")

# Bright graphics must retain exact pigment colours, even though a
# physical red pigment has a more limited gamut than an ideal RGB red.
for rgb,ink in [((0,0,0),0),((255,255,255),1),((255,255,0),2),
                ((230,200,18),2),((255,0,0),3),((0,0,255),5),((0,255,0),6)]:
    assert np.all(flat(rgb)==ink),rgb
print("PASS: native pigment and bright yellow anchors")

# Probe the former hard chroma gates at 115 and 125 in otherwise smooth
# warm gradients. Local area-average differences must stay bounded.
for threshold in (115,125):
    colors=[(205,145,205-c) for c in range(threshold-3,threshold+4)]
    means=[]
    for rgb in colors:
        a=flat(rgb)
        frac=np.bincount(a,minlength=7)/len(a)
        means.append(frac@pal7)
    diff=np.linalg.norm(np.diff(means,axis=0),axis=1)
    assert diff.max()<.04,(threshold,diff)
print("PASS: former saturation and yellow-gate transitions are continuous in area average")

# Settings still work, including no diffusion and monochrome.
inp=np.tile(np.array([195,133,81],np.uint8),(128*128,1)).tobytes()
zero=render(exe,128,128,inp,"168,100,100,0,0,0,1")
assert len(set(zero))==1
mono=render(exe,128,128,inp,"0,100,100,72,0,0,1")
assert set(mono)<={0,1}
for config in ("0,50,50,0,100,1,1","250,160,150,100,100,1,0",
               "90,110,105,35,10,1,1"):
    data=base["rgb_bytes"](399,480)
    a=render(exe,399,480,data,config)
    b=render(exe,399,480,data,config)
    assert np.array_equal(a,b),config
print("PASS: zero diffusion, monochrome and bounded extreme settings")
