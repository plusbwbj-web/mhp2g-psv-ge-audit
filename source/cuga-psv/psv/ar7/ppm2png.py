from PIL import Image
from pathlib import Path
d=Path('work/cuga-psv/psv/ar7/auto216-20261221-1652')
out=d/'png'; out.mkdir(exist_ok=True)
for n in (1200,1380,1662,1800,1989):
    im=Image.open(d/f'run216_{n}.ppm'); print(n,im.size,im.mode)
    im.save(out/f'run216_{n}.png')
