"""Agent-run temporary BridgeCheck-eboot test for shacc / shaccgxm VPK payloads.
Reads current 1.93 app, backs it up, launches the test self, reads the log,
restores the exact 1.93 eboot, and verifies the hash. No game/save/ISO/card writes.
"""
import sys, io, time, subprocess
from pathlib import Path
ROOT = Path(r'C:\Users\24879\Documents\Codex\2026-12-18\psv-psv')
sys.path.insert(0, str(ROOT / 'work' / 'cuga-psv' / 'psv' / 'ar7'))
import pre

app = 'app/BRCG00001/eboot.bin'
bak = app + '.shaccbak'
stage = app + '.shaccstage'
ret = app + '.shaccret'
def getf(f, n, limit=7000000):
    return pre.get(f, n, limit)

def run(test_self, log_name, label):
    f = pre.ftp()
    try:
        cur = getf(f, app)
        base = cur
        print('current app sha256=' + __import__('hashlib').sha256(base).hexdigest())
        print('current app size=' + str(len(base)))
        files = pre.ls(f, 'app/BRCG00001')
        assert 'eboot.bin.shaccbak' not in files
        assert 'eboot.bin.shaccstage' not in files
        assert 'eboot.bin.shaccret' not in files
        f.storbinary('STOR ux0:' + stage, io.BytesIO(test_self.read_bytes()), 65536)
        f.rename('ux0:' + app, 'ux0:' + bak)
        f.rename('ux0:' + stage, 'ux0:' + app)
        msg = subprocess.check_output(
            ['node', str(ROOT / 'outputs' / 'BridgeCheck' / 'remote.cjs'),
             'send', '192.168.1.177', 'launch BRCG00001'], timeout=30)
        print(label, 'launch:', msg.decode('utf-8', 'replace').strip())
        time.sleep(15)
        log = getf(f, 'data/BridgeCheck/' + log_name, 500000)
        print('=== ' + log_name + ' ===')
        print(log.decode('utf-8', 'replace'))
        try:
            f.rename('ux0:' + app, 'ux0:' + ret)
            f.rename('ux0:' + bak, 'ux0:' + app)
            f.delete('ux0:' + ret)
            assert getf(f, app) == base
            print('restored original eboot, sha256=' + str(__import__('hashlib').sha256(base).hexdigest()))
        except Exception as e:
            print('RESTORE BLOCKED (test app still running/locked):', repr(e))
            print('app now', __import__('hashlib').sha256(getf(f, app)).hexdigest())
            print('backup', __import__('hashlib').sha256(getf(f, bak)).hexdigest())
            print('close the test app, then run: python work/cuga-psv/psv/shacc/restore.py')
    finally:
        f.close()

if __name__ == '__main__':
    which = sys.argv[1] if len(sys.argv) > 1 else 'shaccgxm'
    if which == 'shaccgxm':
        run(ROOT / 'work' / 'cuga-psv' / 'psv' / 'shaccgxm' / 'eboot.bin',
            'shaccgxm.log', 'shaccgxm')
    else:
        run(ROOT / 'work' / 'cuga-psv' / 'psv' / 'shacc' / 'eboot.bin',
            'shacc.log', 'shacc')
