"""Run scheduler + native-render USB precache tests with generated images.
Usage: python tests/test_bulk.py /path/to/bulk_host /path/to/bulk_render_host
Requires Pillow and NumPy. Host FAT/USB/panel behavior is simulated.
"""
import os,subprocess,sys,tempfile
from pathlib import Path
import numpy as np
from PIL import Image
env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",UBSAN_OPTIONS="halt_on_error=1")
scheduler,render=map(lambda p:Path(p).resolve(),sys.argv[1:3])
with tempfile.TemporaryDirectory() as d:
    subprocess.run([scheduler],cwd=d,env=env,check=True)
with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    rng=np.random.default_rng(42)
    def image(w,h):
        return Image.fromarray(rng.integers(0,256,(h,w,3),dtype=np.uint8))
    image(1200,900).save(p/"landscape.jpg",quality=90)
    image(720,900).save(p/"portrait.png")
    image(720,1000).save(p/"portrait2.jpg",quality=90)
    image(800,480).save(p/"landscape.bmp")
    (p/"bad.png").write_bytes(b"broken")
    subprocess.run([render],cwd=d,env=env,check=True)
