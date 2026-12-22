"""Read-only small tail check during the 2.16R automatic session."""
from pre import *
import sys

def big(f, n, limit):
    a = bytearray()
    def add(b):
        if len(a) + len(b) > limit: raise ValueError(n)
        a.extend(b)
    f.retrbinary('RETR ux0:' + n, add, 65536)
    return bytes(a)

def tail(f, n, limit=12000):
    size = f.size('ux0:' + n)
    start = max(0, size - limit)
    a = bytearray()
    f.retrbinary('RETR ux0:' + n, a.extend, 65536, rest=start)
    return size, bytes(a)

with ftp() as f:
    for n in ('errors.log', 'bridge.log', 'startup.log'):
        try:
            size, b = tail(f, data + n, 12000 if n == 'errors.log' else 6000)
        except Exception as e:
            print('==', n, 'ERROR', e, flush=True)
            continue
        print('==', n, size, 'tail', len(b), flush=True)
        print(b.decode('utf-8', 'replace')[-12000 if n == 'errors.log' else -6000:], flush=True)
