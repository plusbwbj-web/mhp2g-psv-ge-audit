import trial as t
from trial import app,stage,bak,ret,base,trial
b=trial.read_bytes()
t.names=lambda f:set(f)
t.get=lambda f,n:f[n]
t.snap=lambda f:None
t.ended=lambda f:1
t.require_idle=lambda f:None
class Fake(dict):
    def rename(self,a,z):
        assert z[4:] not in self
        self[z[4:]]=self.pop(a[4:])
for init in ({bak:base,stage:b},{bak:base,app:b},{bak:base,ret:b},{app:base,ret:b}):
    f=Fake(init);t.restore(f);assert f[app]==base
for init in ({bak:b,app:b},{bak:base,app:base},{bak:base,app:b,ret:b}):
    f=Fake(init)
    try:t.restore(f)
    except AssertionError:assert f==init
    else:raise RuntimeError
print('PASS')
