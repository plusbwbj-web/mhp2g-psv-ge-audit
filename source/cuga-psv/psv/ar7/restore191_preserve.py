"""Preserve the user's 1.93 (currently .verified191) and 2.15R, restore 1.91 from local."""
from pre import *
import io, hashlib, time, json
here = Path(__file__).parent
work = here / 'check1797845989'
base = (work / '191').read_bytes()
assert len(base) == 5910768
appdir = app.rsplit('/', 1)[0] + '/'
with ftp() as f:
    names = set(ls(f, appdir))
    assert 'eboot.bin' in names and 'eboot.bin.verified191' in names
    assert 'eboot.bin.verified189' in names
    assert 'eboot.bin.retired215' not in names and 'eboot.bin.retired193user' not in names
    app_size = f.size('ux0:' + app)
    bak_size = f.size('ux0:' + app + '.verified191')
    print('before app', app_size, 'verified191', bak_size, flush=True)
    # Preserve the current app (2.15R) and the user's 1.93 backup under explicit names.
    f.rename('ux0:' + app, 'ux0:' + app + '.retired215' if app_size == 32418521 else 'ux0:' + app + '.retired-user')
    f.rename('ux0:' + app + '.verified191', 'ux0:' + app + '.retired193user')
    with io.BytesIO(base) as src:
        f.storbinary('STOR ux0:' + app, src)
    assert get(f, app, 10000000) == base
    assert get(f, app + '.verified189') == Path('work/b189/eboot.bin').read_bytes()
    hashes = json.loads((work / 'save-hashes.json').read_text())
    current = {n: hashlib.sha256(get(f, save + n, 2000000)).hexdigest() for n in sorted(ls(f, save))}
    print('save_unchanged', current == hashes, flush=True)
    assert not {'auto-test', 'safe-close', 'capture.trigger'} & set(ls(f, data))
    print('RESTORED 1.91; preserved 1.93 as .retired193user and 2.15R as .retired215', flush=True)
