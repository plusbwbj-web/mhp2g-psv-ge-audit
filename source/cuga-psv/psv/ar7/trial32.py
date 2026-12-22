"""AR7 p32: 33.2 MB compressed-input load probe only, with 1.91 restore and 45 MB readback limit."""
from pre import *
import sys,io,subprocess,re,time,hashlib
here=Path(__file__).parent
work=here/'check1797836744'
trial=here/'p32'/'probe.self'
digest=lambda b:hashlib.sha256(b).hexdigest()
assert __debug__
base=(work/'191').read_bytes()
assert digest(base)=='02df9a0f43a6601c59dfeb838060f7e1ac1a56c2281262695410d5eb83ea92f0'
assert (work/'189').read_bytes()==Path('work/b189/eboot.bin').read_bytes()
assert digest(trial.read_bytes())=='fa56d1101c7b4342d035b80a41dc941fdb9114acc14eb997811b995c0fb91a36'
assert len(trial.read_bytes())==33237312
folder=app.rsplit('/',1)[0]+'/'
stage=app+'.ar7stage'
bak=app+'.verified191'
ret=app+'.retiredP32'
log=data+'ar7-load.log'
def get_big(f,n,limit=45000000):
    a=bytearray()
    def add(b):
        if len(a)+len(b)>limit:raise ValueError(n)
        a.extend(b)
    f.retrbinary('RETR ux0:'+n,add,65536)
    return bytes(a)
def names(f):return {folder+x for x in ls(f,folder)}
def match(f,n,b):
    assert get_big(f,n)==b,n
    print('verified',n,len(b),time.time(),flush=True)
def mv(f,a,b):
    assert (a,b) in ((app,bak),(stage,app),(app,ret),(bak,app))
    s=names(f)
    assert a in s and b not in s
    f.rename('ux0:'+a,'ux0:'+b)
    print(a,'->',b,flush=True)
def require_idle(f):
    snap(f)
    path=folder+'ar7-idle-'+str(time.time_ns())
    assert path not in names(f)
    f.storbinary('STOR ux0:'+path,io.BytesIO(b'1'))
    f.delete('ux0:'+path)
    snap(f)
def state(f):
    return tuple(n in names(f) for n in (app,stage,bak,ret))
def ended(f):
    b=get_big(f,log,256)
    m=re.fullmatch(rb'ar7 rc=0 user=(\d+) cdram=(\d+) phycont=(\d+) bad=0 end\s*',b)
    print(b,flush=True)
    (work/'device32.log').write_bytes(b)
    assert m
    return int(m[1])
def restore(f):
    s=state(f)
    if s==(True,False,True,False):
        ended(f)
        match(f,bak,base)
        match(f,app,trial.read_bytes())
        require_idle(f)
        mv(f,app,ret)
    if state(f) in ((False,False,True,True),(False,True,True,False)):
        require_idle(f)
        match(f,bak,base)
        mv(f,bak,app)
    assert state(f) in ((True,False,False,True),(True,True,False,False))
    match(f,app,base)
    snap(f)
    print('restored',flush=True)
def run(f,mode):
    assert (work/'pass').exists()
    if mode=='restore':return restore(f)
    assert 0<time.time()-float((work/'pass').read_text())<7200
    snap(f)
    assert 'ar7-load.log' not in ls(f,data)
    if mode=='stage':
        assert state(f)==(True,False,False,False)
        require_idle(f)
        with trial.open('rb') as src:f.storbinary('STOR ux0:'+stage,src,65536)
        match(f,stage,trial.read_bytes())
        snap(f)
        (work/'staged').touch()
    if mode=='probe':
        assert state(f)==(True,True,False,False) and (work/'staged').exists()
        match(f,app,base)
        match(f,stage,trial.read_bytes())
        require_idle(f)
        mv(f,app,bak)
        try:mv(f,stage,app)
        except Exception:
            with ftp() as fresh:
                if state(fresh)==(False,True,True,False):restore(fresh)
            raise
        match(f,app,trial.read_bytes())
        require_idle(f)
        assert 'ar7-load.log' not in ls(f,data)
        msg=subprocess.check_output(['node','outputs/BridgeCheck/remote.cjs','send','192.168.1.177','launch BRCG00001'],timeout=20)
        print(msg,flush=True)
        assert b'Launched.' in msg
        time.sleep(30)
        restore(f)
if __name__=='__main__':
    with ftp() as f:run(f,sys.argv[1])
