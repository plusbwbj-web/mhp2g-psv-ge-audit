"""Read only. No device mutations, even on failures."""
import ftplib,hashlib,time,json
from pathlib import Path
def get(f,n,limit=6500000):
    a=bytearray()
    def add(b):
        if len(a)+len(b)>limit:raise ValueError(n)
        a.extend(b)
    f.retrbinary('RETR ux0:'+n,add,65536)
    return bytes(a)
def ftp():
    f=ftplib.FTP(timeout=150);f.connect('192.168.1.177',1337);f.login();return f
def ls(f,n):
    rows=[];f.retrlines('LIST ux0:'+n,rows.append)
    return {r.split()[-1] for r in rows}
app='app/BRCG00001/eboot.bin'
data='data/BridgeCheck/'
save='pspemu/PSP/SAVEDATA/ULJM05500/'
old=Path('work/mem191-20261221-121813')
def snap(f):
    assert not Path('E:/data/BridgeCheck').exists()
    assert not {'auto-test','safe-close','capture.trigger','pad-peek'}&ls(f,data)
    for n in ('bridge','errors','startup'):
        assert get(f,data+n+'.log')==(old/('post191-'+n+'.log')).read_bytes(),n
if __name__=='__main__':
    out=Path(__file__).parent/('check'+str(int(time.time())));out.mkdir()
    with ftp() as f:
        snap(f)
        for n,v in [(app,'191'),(app+'.verified189','189')]:
            b=get(f,n);assert b==Path('work/b'+v+'/eboot.bin').read_bytes()
            print(v,len(b),hashlib.sha256(b).hexdigest(),flush=True)
            (out/v).write_bytes(b)
        hashes=json.loads((old/'ULJM05500/hashes.json').read_text())
        for i in range(2):
            assert set(hashes)==ls(f,save)
            for n,h in hashes.items():
                b=get(f,save+n,2000000)
                assert hashlib.sha256(b).hexdigest()==h
                if i:assert b==(out/n).read_bytes()
                else:(out/n).write_bytes(b)
        snap(f)
        (out/'pass').write_text(str(time.time()))
        print(out,'PASS')
