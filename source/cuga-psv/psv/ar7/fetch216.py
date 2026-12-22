"""Read-only fetch of 2.14R/2.15R/2.16R logs and automatic replay captures.
Usage (project root): python -X utf8 fetch216.py OUT_DIR [214|215|216]
"""
from pre import *
import sys, hashlib, time
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=False)
TARGET = sys.argv[2] if len(sys.argv) > 2 else '216'
PREFIX = 'run' + TARGET

def get_big(f, n, limit):
    a = bytearray()
    def add(b):
        if len(a) + len(b) > limit: raise ValueError(n)
        a.extend(b)
    f.retrbinary('RETR ux0:' + n, add, 65536)
    return bytes(a)

with ftp() as f:
    for n, limit in [('bridge.log', 45_000_000), ('errors.log', 45_000_000),
                     ('startup.log', 8_000_000), ('tests.log', 8_000_000)]:
        try:
            b = get_big(f, data + n, limit)
        except Exception as e:
            print('skip', n, e, flush=True)
            continue
        (out / n).write_bytes(b)
        print(n, len(b), hashlib.sha256(b).hexdigest(), time.time(), flush=True)
    for frame in (1200, 1380, 1662, 1800, 1989):
        n = data + 'p2g/' + PREFIX + '_%d.ppm' % frame
        try:
            b = get_big(f, n, 10_000_000)
        except Exception as e:
            print('skip', n, e, flush=True)
            continue
        (out / (PREFIX + '_%d.ppm' % frame)).write_bytes(b)
        print('ppm', frame, len(b), hashlib.sha256(b).hexdigest(), flush=True)
