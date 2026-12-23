#!/usr/bin/env python3
"""Every NilPy test compiled with --no-type-inference against its .expected.

The switch makes each proof of a static type fail, so its fallback runs; a
difference is a bug in one of the two paths. Usage, on a machine that may be
kept busy (some 1000 compiles):

    tools/nilpy_two_ways.py [--jobs N] [NAME-PART ...]
"""
import argparse, concurrent.futures as cf, glob, os, subprocess, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.path.join(ROOT, "compiler", "pascal26")


def one(src, tmp):
    name = os.path.splitext(os.path.basename(src))[0]
    out = os.path.join(tmp, name)
    want = open(os.path.splitext(src)[0] + ".expected", "rb").read()
    try:
        c = subprocess.run([CC, "--no-type-inference", src, out], cwd=ROOT,
                           capture_output=True, timeout=120)
        if c.returncode:
            why = [l for l in (c.stdout + c.stderr).decode(errors="replace").splitlines() if "error" in l]
            return "CFAIL", name, (why or ["rc %d" % c.returncode])[0]
        r = subprocess.run([out], cwd=ROOT, capture_output=True, timeout=60, stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        return "TIME", name, ""
    if r.stdout == want or r.stdout + r.stderr == want:
        return "ok", name, ""
    a, b = r.stdout.decode(errors="replace").splitlines(), want.decode(errors="replace").splitlines()
    for i in range(max(len(a), len(b))):
        x, y = (a[i] if i < len(a) else "<end>"), (b[i] if i < len(b) else "<end>")
        if x != y:
            err = r.stderr.decode(errors="replace").strip().splitlines()
            return "DIFF", name, "line %d: %r, want %r%s" % (i + 1, x[:90], y[:90], "; " + err[-1][:140] if err else "")
    return "DIFF", name, "newline"


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("parts", nargs="*")
    o = p.parse_args()
    srcs = [f for e in ("npy", "py") for f in sorted(glob.glob(os.path.join(ROOT, "test", "test_nilpy_*." + e)))
            if os.path.exists(os.path.splitext(f)[0] + ".expected")
            and (not o.parts or any(x in f for x in o.parts))]
    count = {}
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(o.jobs) as ex:
        for kind, name, why in ex.map(lambda f: one(f, tmp), srcs):
            count[kind] = count.get(kind, 0) + 1
            if kind != "ok":
                print(kind, name, why, flush=True)
    print("two ways:", " ".join("%s=%d" % kv for kv in sorted(count.items())))
    return 0 if set(count) <= {"ok"} else 1


if __name__ == "__main__":
    raise SystemExit(main())
