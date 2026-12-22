"""Start before a user-operated test. Stop locally with Ctrl-C or create OUT/STOP."""
import argparse,ftplib,time,re,hashlib,json,io
from pathlib import Path
ROOT='ux0:data/BridgeCheck/'
def get(f,name,limit):
    out=io.BytesIO()
    def add(b):
        if out.tell()+len(b)>limit: raise ValueError('over limit')
        out.write(b)
    f.retrbinary('RETR '+ROOT+name,add,65536)
    return out.getvalue()
class Observer:
    def __init__(self,path):
        self.path=path
        path.mkdir(parents=True,exist_ok=False)
        self.prev={}
        self.photos=None
        self.requested=set()
        self.n=0
    def event(self,*args):
        with (self.path/'index.jsonl').open('a',encoding='utf8') as f:
            print(json.dumps([time.time(),*args]),file=f)
    def poll(self,f):
        self.n+=1
        for name in ['bridge.log','errors.log']:
            data=get(f,name,32<<20)
            old=self.prev.get(name)
            if data==old: continue
            reset=old is not None and not data.startswith(old)
            kind='initial' if old is None else 'reset' if reset else 'append'
            target=f'{self.n:06}-{kind}-{name}'
            (self.path/target).write_bytes(data)
            if old is not None:
                start=0 if reset else old.rfind(b'\n')+1
                with (self.path/'observed.log').open('ab') as out:
                    if reset:out.write(b'\n---reset '+name.encode()+b'---\n')
                    for line in data[start:].splitlines(True):
                        if line.endswith(b'\n') and line.startswith((b'[scene]',b'[lanes]',b'[memory]',b'[perf]',b'[split]',b'[gap',b'[game-render]',b'[pcm-',b'[capture',b'===',b'[boot]')):
                            out.write(line)
                            match=re.search(rb'captured .* to ux0:data/BridgeCheck/p2g/([A-Za-z0-9_.-]+[.]ppm)',line)
                            if match:self.requested.add(match[1].decode())
            self.event(target,len(data),hashlib.sha256(data).hexdigest())
            self.prev[name]=data
        rows=[]
        f.retrlines('LIST '+ROOT+'p2g/',rows.append)
        photos={s.split()[-1]:s for s in rows if s.split() and re.fullmatch(r'[a-zA-Z0-9_.-]+\.ppm',s.split()[-1],re.I)}
        if self.photos is None:
            self.event('initial ppm excluded',photos)
            self.photos=photos
        for name,row in photos.items():
            if self.photos.get(name)==row and name not in self.requested:continue
            data=get(f,'p2g/'+name,1600000)
            if not re.fullmatch(rb'P6\s+960\s+544\s+255\s.{1566720}',data,re.S):
                self.event('partial',name,len(data));continue
            target=f'{self.n:06}-{name}'
            (self.path/target).write_bytes(data)
            self.event(target,len(data),hashlib.sha256(data).hexdigest())
            self.photos[name]=row
            self.requested.discard(name)
        self.event('poll',self.n)
if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('out',type=Path)
    a.add_argument('--once',action='store_true')
    args=a.parse_args()
    o=Observer(args.out)
    f=None
    try:
        while not (args.out/'STOP').exists():
            try:
                if f is None:
                    f=ftplib.FTP(timeout=60)
                    f.connect('192.168.1.177',1337,timeout=60)
                    f.login()
                o.poll(f)
            except (ftplib.Error,OSError,EOFError,ValueError) as e:
                o.event('gap',str(e))
                if f:f.close()
                f=None
                if args.once:raise
            if args.once:break
            time.sleep(12)
    finally:
        if f:f.close()

