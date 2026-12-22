# PC-only harness helper: add the per-frame stage line to the generated
# lane_media.hpp / stress_media.hpp. The stage counters live in the PC
# perf/raw.hpp copy and are written by RawStream/IndexBatch/Page.
import pathlib, re

ROOT = pathlib.Path(__file__).resolve().parents[1]
LANE = ROOT / "lane_media.hpp"
STRESS = ROOT / "stress_media.hpp"

# (name, counter) in output order. raw_other/append_other are derived below.
parts = [
    ("raw_init", "raw_init"), ("raw_decode", "raw_decode"),
    ("raw_skin", "raw_skin"), ("raw_index", "raw_index"),
    ("raw_mismatch", "raw_mismatch"), ("raw_validate", "raw_validate"),
    ("raw_total", "raw_total"), ("prepare", "prepare"), ("safe", "safe"),
    ("boundary", "boundary"), ("pack", "pack"), ("flush", "flush"),
    ("append_total", "append_total"), ("page", "page"), ("pages", "pages"),
]

def expr_stage(with_rep: bool):
    vals = ",".join(f"(unsigned long long)cugapsv::stage.{n}.load()" for n, _ in parts)
    raw_other = ("(unsigned long long)(cugapsv::stage.raw_total.load() - "
                 "cugapsv::stage.raw_init.load() - cugapsv::stage.raw_decode.load() - "
                 "cugapsv::stage.raw_skin.load() - cugapsv::stage.raw_index.load() - "
                 "cugapsv::stage.raw_mismatch.load() - cugapsv::stage.raw_validate.load())")
    app_other = ("(unsigned long long)(cugapsv::stage.append_total.load() - "
                 "cugapsv::stage.raw_total.load() - cugapsv::stage.prepare.load() - "
                 "cugapsv::stage.safe.load() - cugapsv::stage.boundary.load() - "
                 "cugapsv::stage.pack.load() - cugapsv::stage.flush.load())")
    if with_rep:
        fmt = 'stage %u %u %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu'
        args = f"baseline::frame,rep,{vals},{raw_other},{app_other}"
    else:
        fmt = 'stage %u %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu'
        args = f"baseline::frame,{vals},{raw_other},{app_other}"
    return (f' fprintf(stderr,"{fmt}\\n",{args});')

def insert_after_line(text: str, needle: str, insertion: str) -> str:
    idx = text.find(needle)
    if idx < 0:
        raise SystemExit(f"pattern not found: {needle!r}")
    end = text.find("\n", idx)
    if end < 0:
        end = len(text)
    return text[: end + 1] + insertion + "\n" + text[end + 1 :]

def patch_lane():
    t = LANE.read_text(encoding="utf-8")
    if 'fprintf(stderr,"stage ' in t:
        print("lane already has stage")
        return
    t = insert_after_line(t, 'if(measure())fprintf(stderr,"pages ', expr_stage(False))
    LANE.write_text(t, encoding="utf-8", newline="\n")
    print("lane stage inserted")

def patch_stress():
    t = STRESS.read_text(encoding="utf-8")
    if 'fprintf(stderr,"stage ' in t:
        print("stress already has stage")
        return
    # Find the cost fprintf statement and insert after its terminating ');'.
    start = t.find('fprintf(stderr,"cost ')
    if start < 0:
        raise SystemExit("cost line not found")
    end = t.find(");", start)
    if end < 0:
        raise SystemExit("cost line end not found")
    end += 2
    t = t[:end] + "\n" + expr_stage(True) + t[end:]
    STRESS.write_text(t, encoding="utf-8", newline="\n")
    print("stress stage inserted")

if __name__ == "__main__":
    patch_lane()
    patch_stress()
