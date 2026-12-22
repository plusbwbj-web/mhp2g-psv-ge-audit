"""2.14R/2.15R/2.16R measurement auto run, with verified 1.91 restore.
Usage (project root): python -X utf8 work/cuga-psv/psv/ar7/trial216.py stage|run|resume|restore check<time> [214|215|216]
The automatic path uses the private p2g memory stick and private ISO only.
It never enters a quest and never modifies the real save.  The pre2.py check
records the live real-save hashes; no old log snapshot is required.
"""
from pre import *
import sys, io, subprocess, time, re, json
here = Path(__file__).parent
TARGET = sys.argv[3] if len(sys.argv) > 3 else '216'
CONFIG = {
    '214': ('2.14R', 'b214', 32215420, '839e32e3117cd41845c66ae96280e1140cd0fca5623636ccd23e36a19f24e89f', 'run214'),
    '215': ('2.15R', 'b215', 32215492, '95a8fdae8786136fc466385d5d9569adfaf5a8148359dad3d99c811d927c0a0a', 'run215'),
    '216': ('2.16R', 'b216', 32216892, 'a078a062ff88bab508c9afa26221149e5a72f3cfd7cd5ae4aa60068d8c49ce55', 'run216'),
}
assert TARGET in CONFIG, TARGET
VERSION, BUILDDIR, SIZE, SHA, RUNNAME = CONFIG[TARGET]
MAIN_MARK = VERSION + ' main'
HEADER = '=== Bridge Check ' + VERSION + ' ==='
trial = here / BUILDDIR / 'eboot.bin'
assert __debug__
assert len(trial.read_bytes()) == SIZE
digest = lambda b: hashlib.sha256(b).hexdigest()
assert digest(trial.read_bytes()) == SHA
work = here / sys.argv[2]
assert (work / 'pass').exists()
base = (work / '191').read_bytes()
assert len(base) == 5910768
assert digest(base) == '02df9a0f43a6601c59dfeb838060f7e1ac1a56c2281262695410d5eb83ea92f0'
assert (work / '189').read_bytes() == Path('work/b189/eboot.bin').read_bytes()
folder = app.rsplit('/', 1)[0] + '/'
stage = app + '.r' + TARGET + 'stage'
bak = app + '.verified191'
ret = app + '.retired' + TARGET
auto = data + 'auto-test'
safe = data + 'safe-close'
auto_name = 'auto-test'
safe_name = 'safe-close'
auto_tmp = auto + '.tmp'
bridge = data + 'bridge.log'
startup = data + 'startup.log'

def get_big(f, n, limit=45000000):
    a = bytearray()
    def add(b):
        if len(a) + len(b) > limit: raise ValueError(n)
        a.extend(b)
    f.retrbinary('RETR ux0:' + n, add, 65536)
    return bytes(a)

def names(f):
    return {folder + x for x in ls(f, folder)}

def match(f, n, b):
    assert get_big(f, n) == b, n
    print('verified', n, len(b), time.time(), flush=True)

def mv(f, a, b):
    assert (a, b) in ((app, bak), (stage, app), (app, ret), (bak, app))
    s = names(f)
    assert a in s and b not in s
    f.rename('ux0:' + a, 'ux0:' + b)
    print(a, '->', b, flush=True)

def state(f):
    return tuple(n in names(f) for n in (app, stage, bak, ret))

def stale_flags(f):
    return {'auto-test', 'safe-close', 'capture.trigger'} & ls(f, data)

def small_write(f, prefix):
    path = folder + prefix + '-' + str(time.time_ns())
    assert path not in names(f)
    f.storbinary('STOR ux0:' + path, io.BytesIO(b'1'))
    f.delete('ux0:' + path)

def require_idle(f):
    small_write(f, 'r' + TARGET + '-idle')

def write_auto(f):
    if auto_tmp in ls(f, data):
        f.delete('ux0:' + auto_tmp)
    f.storbinary('STOR ux0:' + auto_tmp, io.BytesIO(b'1'))
    f.rename('ux0:' + auto_tmp, 'ux0:' + auto)
    assert auto_name in ls(f, data)
    assert get_big(f, auto, 16) == b'1'

def launch_auto(f):
    for args in ('screen on; nosleep on', 'launch BRCG00001'):
        msg = subprocess.check_output(['node', 'outputs/BridgeCheck/remote.cjs', 'send', '192.168.1.177', args], timeout=20)
        print(msg, flush=True)

def upload(f, mode):
    assert (work / 'pass').exists()
    assert time.time() - float((work / 'pass').read_text()) < 7200
    assert not stale_flags(f)
    if mode == 'stage':
        assert state(f) == (True, False, False, False)
        match(f, app, base)
        require_idle(f)
        with trial.open('rb') as src:
            f.storbinary('STOR ux0:' + stage, src, 65536)
        match(f, stage, trial.read_bytes())
        require_idle(f)
        (work / 'staged').touch()
        print('STAGED', VERSION, flush=True)
        return
    assert mode == 'run'
    assert state(f) == (True, True, False, False) and (work / 'staged').exists()
    match(f, app, base)
    match(f, stage, trial.read_bytes())
    require_idle(f)
    mv(f, app, bak)
    try:
        mv(f, stage, app)
    except Exception:
        with ftp() as fresh:
            if state(fresh) == (False, True, True, False):
                mv(fresh, bak, app)
        raise
    match(f, app, trial.read_bytes())
    assert state(f) == (True, False, True, False)
    write_auto(f)
    launch_auto(f)

def started(text):
    if MAIN_MARK not in text:
        return False
    return 'automatic=1' in text.rsplit(MAIN_MARK, 1)[-1]

def finalized(text):
    if MAIN_MARK not in text:
        return False
    return 'gxm-finalized' in text.rsplit(MAIN_MARK, 1)[-1]

def result(f):
    b = get_big(f, bridge, 8000000)
    header = HEADER.encode()
    if header not in b:
        return None
    s = b.rsplit(header, 1)[-1]
    m = re.search(rb'RESULT (PASS|FAIL) failures=(\d+)', s)
    return m.group(0).decode() if m else None

def last_startup(f):
    return get_big(f, startup, 4000000).decode('utf-8', 'replace')

def verify_save(f):
    hashes = json.loads((work / 'save-hashes.json').read_text())
    assert set(hashes) == ls(f, save)
    for n, h in hashes.items():
        b = get_big(f, save + n, 2000000)
        assert hashlib.sha256(b).hexdigest() == h
        assert b == (work / n).read_bytes()
    print('save verified', flush=True)

def restore(f, prove_exit):
    assert state(f) == (True, False, True, False), state(f)
    match(f, app, trial.read_bytes())
    match(f, bak, base)
    if prove_exit:
        s = last_startup(f)
        assert MAIN_MARK in s and finalized(s), 'app exit not proven'
    assert safe_name not in ls(f, data), 'safe-close still present'
    assert auto_name not in ls(f, data), 'auto-test still present'
    require_idle(f)
    mv(f, app, ret)
    mv(f, bak, app)
    assert state(f) == (True, True, False, True) or state(f) == (True, False, False, True)
    match(f, app, base)
    match(f, app + '.verified189', Path('work/b189/eboot.bin').read_bytes())
    verify_save(f)
    assert not stale_flags(f)
    print('RESTORED 1.91', flush=True)

def wait_for_start(f, deadline):
    last = ''
    retried = False
    while time.time() < deadline:
        s = last_startup(f)
        if started(s):
            print(VERSION, 'automatic started', flush=True)
            return
        if MAIN_MARK in s:
            raise SystemExit(VERSION + ' started but automatic=1 not observed; leaving it for safe recovery')
        if not retried and deadline - time.time() < 270 and auto_name in ls(f, data):
            subprocess.check_output(['node', 'outputs/BridgeCheck/remote.cjs', 'send', '192.168.1.177',
                'launch BRCG00001'], timeout=20)
            retried = True
            print('launch retried once', flush=True)
        if s != last:
            last = s
            print('startup changed', len(s), flush=True)
        time.sleep(3)
    raise SystemExit(VERSION + ' automatic start not observed')

def wait_for_end(f, deadline):
    last = ''
    while time.time() < deadline:
        s = last_startup(f)
        r = result(f)
        if r and finalized(s):
            print('RESULT', r, flush=True)
            return r
        if r and r != last:
            last = r
            print(r, 'waiting for gxm-finalized', flush=True)
        time.sleep(10)
    raise SystemExit('timeout waiting for automatic RESULT and gxm-finalized')

def main():
    mode = sys.argv[1]
    with ftp() as f:
        if mode == 'stage':
            upload(f, 'stage')
            return
        if mode == 'run':
            upload(f, 'run')
            wait_for_start(f, time.time() + 300)
            wait_for_end(f, time.time() + 2400)
            time.sleep(6)
            restore(f, prove_exit=True)
            return
        if mode == 'resume':
            assert state(f) == (True, False, True, False), state(f)
            match(f, app, trial.read_bytes())
            match(f, bak, base)
            assert safe_name not in ls(f, data)
            assert 'capture.trigger' not in ls(f, data)
            if MAIN_MARK not in last_startup(f):
                if auto_name not in ls(f, data):
                    write_auto(f)
                else:
                    assert get_big(f, auto, 16) == b'1'
                launch_auto(f)
            wait_for_start(f, time.time() + 300)
            wait_for_end(f, time.time() + 2400)
            time.sleep(6)
            restore(f, prove_exit=True)
            return
        if mode == 'restore':
            restore(f, prove_exit=True)
            return
        raise SystemExit('unknown mode')

if __name__ == '__main__':
    main()
