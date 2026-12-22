from observe import Observer
from pathlib import Path
import tempfile
class Sim:
    rows=['a x.ppm']
    data=b'old\n[perf] 99\n'
    def retrbinary(self,cmd,cb,bs):
        assert cmd.startswith('RETR ux0:data/BridgeCheck/')
        cb(self.data if cmd.endswith('errors.log') else b'P6\n960 544\n255\n'+bytes(1566720) if cmd.endswith('x.ppm') else b'bridge')
    def retrlines(self,cmd,cb):
        assert cmd=='LIST ux0:data/BridgeCheck/p2g/'
        for r in self.rows:cb(r)
with tempfile.TemporaryDirectory() as t:
    d=Path(t)/'out'
    o=Observer(d);f=Sim();o.poll(f);o.poll(f)
    assert not list(d.glob('*.ppm')) and not (d/'observed.log').exists()
    f.data+=b'[perf] 100';o.poll(f)
    f.data+=b'\n';f.rows=['b x.ppm'];o.poll(f)
    f.data=b'[perf] 1\n';o.poll(f)
    assert len(list(d.glob('*.ppm')))==1
    assert (d/'observed.log').read_bytes()==b'[perf] 100\n\n---reset errors.log---\n[perf] 1\n'
    f.data+=b'[game-render] captured 960x544 pitch=960 to ux0:data/BridgeCheck/p2g/x.ppm\n'
    o.poll(f);o.poll(f)
    assert len(list(d.glob('*.ppm')))==2
    print('PASS initial exclusion, partial line, change, dedupe, reset, PPM')
