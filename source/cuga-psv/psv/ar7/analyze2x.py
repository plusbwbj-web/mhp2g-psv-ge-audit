import re, math, statistics as s, json, sys
from pathlib import Path
d = Path(sys.argv[1])
lines = (d / 'errors.log').read_text(errors='replace').splitlines()
scene = []
for l in lines:
    m = re.match(r'\[scene\] frame=(\d+) wall_us=(\d+) ge_us=(\d+) present_us=(\d+) audio_us=(\d+) detail=(\d+) calls=(\d+) tris=(\d+) submits=(\d+)', l)
    if m: scene.append(list(map(int, m.groups())))
perf = []
for l in lines:
    if l.startswith('[perf] '): perf.append(list(map(int, l.split()[1:])))
lanes = []
for l in lines:
    m = re.match(r'\[lanes\] frame=(\d+) calls=(\d+) tris=(\d+) submits=(\d+) pages=(\d+),(\d+) work_us=(\d+),(\d+) wait_us=(\d+) issue_us=(\d+) indexed=(\d+) bytes=(\d+) inline=(\d+) clock_us=(\d+)', l)
    if m: lanes.append(list(map(int, m.groups())))
mem = []
for l in lines:
    m = re.match(r'\[memory\] f(\d+)-\S+ user=(\d+) cdram=(\d+) phycont=(\d+)', l)
    if m: mem.append(list(map(int, m.groups())))
def p95(v):
    return sorted(v)[math.ceil(.95 * len(v)) - 1]
def summ(rows, lo, hi):
    r = [x for x in rows if lo <= x[0] <= hi]
    if not r: return None
    w = [x[1] / 1000 for x in r]
    return dict(n=len(r), ms=round(s.mean(w), 3), p95=round(p95(w), 3), max=round(max(w), 3),
                fps=round(1000 / s.mean(w), 3), ge=round(s.mean(x[2] for x in r) / 1000, 3),
                present=round(s.mean(x[3] for x in r) / 1000, 3), audio=round(s.mean(x[4] for x in r) / 1000, 3),
                calls=round(s.mean(x[6] for x in r), 1), tris=round(s.mean(x[7] for x in r), 1),
                submits=round(s.mean(x[8] for x in r), 1))
print('dir', d)
print('selection scene rows', len(scene), 'range', (scene[0][0], scene[-1][0]) if scene else None)
for lo, hi in [(1, 1651), (1077, 1651), (1200, 1250), (1200, 1400), (1350, 1400), (1616, 1651)]:
    print('SELECT', lo, hi, json.dumps(summ(scene, lo, hi)))
print('perf rows', len(perf), 'range', (perf[0][0], perf[-1][0]) if perf else None)
for lo, hi in [(1662, 1661), (1662, 1984), (1701, 1899), (1701, 1984)]:
    r = [x for x in perf if lo <= x[0] <= hi]
    if not r: continue
    w = [x[3] / 1000 for x in r]
    light = [x[3] / 1000 for x in r if x[2] == 0]
    det = [x[3] / 1000 for x in r if x[2] == 1]
    print('PERF', lo, hi, dict(n=len(r), ms=round(s.mean(w), 3), p95=round(p95(w), 3), max=round(max(w), 3),
          fps=round(1000 / s.mean(w), 3), light=round(s.mean(light), 3) if light else None, light_n=len(light),
          detail=round(s.mean(det), 3) if det else None, detail_n=len(det), ge=round(s.mean(x[4] for x in r) / 1000, 3),
          draw=round(s.mean(x[5] for x in r) / 1000, 3), tex=round(s.mean(x[6] for x in r) / 1000, 3),
          proj=round(s.mean(x[7] for x in r) / 1000, 3), present=round(s.mean(x[8] for x in r) / 1000, 3),
          audio=round(s.mean(x[10] for x in r) / 1000, 3)))
for lo, hi in [(1701, 1899), (1662, 1984)]:
    r = [x for x in lanes if lo <= x[0] <= hi]
    if not r: continue
    print('LANES', lo, hi, dict(n=len(r), frame0=r[0][0], frame1=r[-1][0], calls=round(s.mean(x[1] for x in r), 1),
          tris=round(s.mean(x[2] for x in r), 1), submits=round(s.mean(x[3] for x in r), 1),
          pages0=round(s.mean(x[4] for x in r), 1), pages1=round(s.mean(x[5] for x in r), 1),
          work0ms=round(s.mean(x[6] for x in r) / 1000, 3), work1ms=round(s.mean(x[7] for x in r) / 1000, 3),
          waitms=round(s.mean(x[8] for x in r) / 1000, 3), issuems=round(s.mean(x[9] for x in r) / 1000, 3),
          indexed=round(s.mean(x[10] for x in r), 1), bytes=round(s.mean(x[11] for x in r), 0)))
print('memory samples', mem[:3], mem[-3:])
print('scene at 1200', [x for x in scene if x[0] in (1200, 1203, 1380, 1383)])
