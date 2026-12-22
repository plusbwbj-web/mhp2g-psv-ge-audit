from pathlib import Path
from hashlib import sha256
from struct import unpack_from
here=Path(__file__).parent
exec((here.parent/'perf/size.py').read_text(encoding='utf-8-sig').split("for id in")[0])
s=(here/'probe.self').read_bytes()
v=(here/'probe.velf').read_bytes()
a=unpack(s)
assert len(s)<=5911968
for j,(h,_,b) in enumerate(a):
    start=h[1]
    y=v[start:start+len(b)]
    if j==0:
        ptr=unpack_from('<I',v,24)[0]+0x34
        assert b[:ptr]==y[:ptr] and b[ptr+4:]==y[ptr+4:]
    else:assert y==b
assert a[0][0][5]>=57598440+32219672 and a[2][0][4]>=37308072
print('entry fixture verified',len(s),sha256(s).hexdigest())
