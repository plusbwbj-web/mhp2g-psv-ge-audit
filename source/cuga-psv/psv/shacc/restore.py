"""Restore the original BridgeCheck eboot from the shacc backup after an agent test."""
import sys
from pathlib import Path
ROOT = Path(r'C:\Users\24879\Documents\Codex\2026-12-18\psv-psv')
sys.path.insert(0, str(ROOT / 'work' / 'cuga-psv' / 'psv' / 'ar7'))
import pre

app = 'app/BRCG00001/eboot.bin'
bak = app + '.shaccbak'
ret = app + '.shaccret'
base = (ROOT / 'work' / 'b191' / 'eboot.bin').read_bytes()

with pre.ftp() as f:
    files = pre.ls(f, 'app/BRCG00001')
    if 'eboot.bin.shaccbak' not in files:
        print('no shaccbak; nothing to restore; app=', __import__('hashlib').sha256(pre.get(f, app)).hexdigest())
        raise SystemExit(0)
    if 'eboot.bin.shaccret' in files:
        f.delete('ux0:' + ret)
    f.rename('ux0:' + app, 'ux0:' + ret)
    f.rename('ux0:' + bak, 'ux0:' + app)
    f.delete('ux0:' + ret)
    cur = pre.get(f, app)
    print('restored 1.91=', cur == base, 'len=', len(cur), 'sha256=', __import__('hashlib').sha256(cur).hexdigest())
    assert cur == base
