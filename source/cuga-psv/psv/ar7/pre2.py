"""Read-only baseline for 2.14R/2.15R: current 1.91, 1.89 and live real save.
Unlike pre.py this does not require the device logs to match an old snapshot.
"""
from pre import ftp, get, ls, app, data, save
from pathlib import Path
import json, hashlib, time

if __name__ == '__main__':
    out = Path(__file__).parent / ('check' + str(int(time.time())))
    out.mkdir()
    with ftp() as f:
        assert not Path('E:/data/BridgeCheck').exists()
        assert not {'auto-test', 'safe-close', 'capture.trigger'} & ls(f, data)
        st = get(f, data + 'startup.log')
        assert st.rstrip().endswith(b'gxm-finalized'), 'last BridgeCheck session not proven idle'
        for n, v in [(app, '191'), (app + '.verified189', '189')]:
            b = get(f, n)
            assert b == Path('work/b' + v + '/eboot.bin').read_bytes(), v
            print(v, len(b), hashlib.sha256(b).hexdigest(), flush=True)
            (out / v).write_bytes(b)
        hashes = {}
        for n in ls(f, save):
            b = get(f, save + n, 2000000)
            hashes[n] = hashlib.sha256(b).hexdigest()
            (out / n).write_bytes(b)
        (out / 'save-hashes.json').write_text(json.dumps(hashes, sort_keys=True))
        for n, h in hashes.items():
            b = get(f, save + n, 2000000)
            assert hashlib.sha256(b).hexdigest() == h
            assert b == (out / n).read_bytes()
        (out / 'pass').write_text(str(time.time()))
        print(out, 'PASS')
