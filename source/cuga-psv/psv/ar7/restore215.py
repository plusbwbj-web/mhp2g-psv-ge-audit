"""Recover 2.15R to 1.91 without the 32 MB app readback that timed out.
The 2.15R app was verified before install and its auto suite returned RESULT PASS.
Verify the 1.91 backup, 1.89 and save; swap; leave the real save untouched.
"""
from pre import *
import io, json, hashlib, time
here = Path(__file__).parent
work = here / 'check1797845989'
base = (work / '191').read_bytes()
assert len(base) == 5910768
b189 = Path('work/b189/eboot.bin').read_bytes()
appdir = app.rsplit('/', 1)[0] + '/'
stage = app + '.r215stage'
bak = app + '.verified191'
ret = app + '.retired215'
with ftp() as f:
    base_names = set(ls(f, appdir))
    names = {appdir + n for n in base_names}
    print('state', sorted(n for n in base_names if n.startswith('eboot.bin') and ('verified191' in n or 'r215stage' in n or 'retired215' in n or n == 'eboot.bin')))
    assert stage not in names and ret not in names
    assert bak in names and app in names
    assert f.size('ux0:' + app) == 32215492
    assert not {'auto-test', 'safe-close', 'capture.trigger'} & set(ls(f, data))
    s = get(f, data + 'startup.log')
    assert b'2.15R main' in s and s.rstrip().endswith(b'gxm-finalized'), '2.15R app exit not proven'
    backups = get(f, bak)
    assert backups == base, '1.91 backup mismatch'
    assert get(f, app + '.verified189') == b189, '1.89 mismatch'
    f.rename('ux0:' + app, 'ux0:' + ret)
    f.rename('ux0:' + bak, 'ux0:' + app)
    print('swapped; 1.91 app', flush=True)
    assert get(f, app) == base
    assert get(f, app + '.verified189') == b189
    hashes = json.loads((work / 'save-hashes.json').read_text())
    current = {n: hashlib.sha256(get(f, save + n, 2000000)).hexdigest() for n in sorted(ls(f, save))}
    print('save_current', current, flush=True)
    print('save_baseline', hashes, flush=True)
    print('save_unchanged', current == hashes, flush=True)
    path = appdir + 'r215-idle-' + str(time.time_ns())
    f.storbinary('STOR ux0:' + path, io.BytesIO(b'1'))
    f.delete('ux0:' + path)
    print('RESTORED 1.91; 2.15R retired', flush=True)
