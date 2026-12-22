from pathlib import Path
import sys,subprocess,hashlib
here=Path(__file__).resolve().parent
exec((here.parent/'perf/size.py').read_text(encoding='utf-8-sig').split("for id in")[0])
for id in sys.argv[1:]:
    out=here/('b'+id)
    subprocess.run([sys.executable,here.parent/'verify.py',out],check=True)
    assert len(list(out.glob('*.o')))==53
    old=Path('D:/psv-AR-fp')/('fp'+str(min(int(id),215)))
    diff={f.name for f in out.glob('*.o') if f.read_bytes()!=(old/f.name).read_bytes()}
    assert diff=={'main.o','boot_media.o','boot_probe.o'},diff
    v=(out/'bridge.velf').read_bytes()
    data=(out/'eboot.bin').read_bytes()
    a=unpack(data)
    for j,(h,_,b) in enumerate(a):
        start=h[1]
        y=v[start:start+len(b)]
        if j==0:
            ptr=unpack_from('<I',v,24)[0]+0x34
            assert b[:ptr]==y[:ptr] and b[ptr+4:]==y[ptr+4:]
        else:assert y==b
    assert a[0][0][5]+len(data)+a[1][0][5]<96405508 and a[2][0][4]<=37455612
    assert b'gxm-finalized' in a[0][2] and b'[scene]' in a[0][2]
    print(id,'PASS comparable footprint, changed objects',diff)
