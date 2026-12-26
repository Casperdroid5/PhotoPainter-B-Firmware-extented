"""Regression hashes of the unchanged non-warm pixels in mixed RGB frames.

The reference masked hashes come from the v8.0.0 ink-vivid implementation;
warm colours deliberately change in v8.0.1. Random frames are generated with
a fixed 32-bit LCG; no personal images or old executable are needed.
"""
import hashlib
import os
import subprocess
import sys
from pathlib import Path
import numpy as np

CASES=((1,1),(11,27),(399,480),(800,480),(480,800))
def rgb_bytes(width,height):
    state=0xC0FFEE
    data=bytearray(width*height*3)
    for i in range(len(data)):
        state=(1664525*state+1013904223)&0xFFFFFFFF
        data[i]=state>>24
    return data

def render(executable,width,height,data,config=None):
    env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",
             UBSAN_OPTIONS="halt_on_error=1")
    env.pop("PP_TEST_CONFIG",None)
    if config:env["PP_TEST_CONFIG"]=config
    p=subprocess.run([str(executable),str(width),str(height),"ink-vivid"],
                     input=data,env=env,capture_output=True,check=True)
    assert not p.stderr,p.stderr
    assert len(p.stdout)==width*height
    result=np.frombuffer(p.stdout,np.uint8)
    assert set(result)<={0,1,2,3,5,6}
    return result

def frame_hash(executable,width,height):
    data=rgb_bytes(width,height)
    rgb=np.frombuffer(data,np.uint8).reshape(-1,3).astype(np.int16)
    warm=(rgb[:,0]>=rgb[:,1])&(rgb[:,1]>=rgb[:,2])&(rgb[:,0]-rgb[:,2]>18)
    frame=render(executable,width,height,data)
    return hashlib.sha256(frame[~warm].tobytes()).hexdigest(),hashlib.sha256(frame.tobytes()).hexdigest()

GOLDEN = {
    (1, 1): ("67586e98fad27da0b9968bc039a1ef34c939b9b8e523a8bef89d478608c5ecf6", "67586e98fad27da0b9968bc039a1ef34c939b9b8e523a8bef89d478608c5ecf6"),
    (11, 27): ("fa642f6f66754fa46e43f7f784aaaf163509cadc4202787a530a6ebb4f1c187e", "65b83c303988cc8d354407391e324e0f1aedc1298269e9550cb43b5588a56181"),
    (399, 480): ("c8fa83cb2689d4d48a9887056c12568b2cf2dcd69a6e611b6317614602276c0b", "618ab598f2b3dc13ff958cf72c69d34c36f765a4e93eb668092010b66c89e3fd"),
    (800, 480): ("ef25d568d729977a165884b9670a2d54c40fac4acd36165b27494f61f7e34c26", "27321eb7465f30a28bf2bb4d62e85bec43a9429c02f336ecd833a530114549bf"),
    (480, 800): ("1deea618d82c5947bd5c213d9ce68f74ebae0c88adb590b8383d7ea04732849e", "b7f90044db23e76612206feb4b5153d2048fd312d673fe5784ff45fed8db1f1a"),
}

if __name__=="__main__":
    executable=Path(sys.argv[1]).resolve()
    for dims,expected in GOLDEN.items():
        actual=frame_hash(executable,*dims)
        assert actual==expected,(dims,expected,actual)
        print(f"PASS: {dims[0]}x{dims[1]} original non-warm and v8.0.1 full-frame hashes")
