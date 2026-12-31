#!/usr/bin/env python3
"""Writes <plugin folder>/Presets/*.xpl: make.py <sdk> <built plugin folder>. Not the SDK's presets.py: StepRunner-8 keeps its patterns in a chunk of
its own, so the chunk is written here (the format: "project chunk" in src/steprunner8.cpp). tests/preset_test.cpp loads every file into the plugin."""
import os, re, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sdk, out = sys.argv[1:3]; sys.path.insert(0, os.path.join(sdk, "tools"))
import presets as sp, genres as gn
AB0 = 9; CC_BASE = (20, 25, 85, 102, 107, 112, 14, 80); COND = {"fill": 1, "nofill": 2, "pre": 3, "nopre": 4, "nei": 5, "nonei": 6, "1st": 7, "no1st": 8}
def cond(t):
    if t in COND: return COND[t]
    a, b = map(int, t.split(":")); assert 2 <= b <= 8 and 1 <= a <= b, t; return AB0 + sum(range(2, b)) + a - 1
def fresh(): return dict(on=0, cond=0, prob=100, vel=0, len=0, cc=[0] * 8, pan=0, micro=0, ratch=0)
def track(row):
    pat, mods = row if isinstance(row, tuple) else (row, ""); assert 1 <= len(pat) <= 64, pat; st = [fresh() for _ in range(64)]
    for k, c in enumerate(pat):
        if c != ".": st[k].update(on=1, vel=int(c) * 14)
    at = None
    for t in mods.split():
        m = re.match(r"^(\d+):((?:r|p|m|L|R|fill|nofill|pre|nopre|1st|no1st|\d+:\d+).*)$", t)
        if m: at, t = int(m[1]), m[2]
        s = st[at - 1]; assert at <= len(pat) and s["on"], (pat, mods, at)
        if re.match(r"^r\d$", t): s["ratch"] = int(t[1]) - 1
        elif re.match(r"^p\d+$", t): s["prob"] = int(t[1:])
        elif re.match(r"^m[+-]\d+$", t): s["micro"] = int(t[1:])
        elif re.match(r"^[LR]\d+$", t): s["pan"] = 65 + int(t[1:]) * (1 if t[0] == "R" else -1)
        else: s["cond"] = cond(t)
    return len(pat), st
def lcm_len(n, per): return n
def lines(pat, locks, lanes, sw):
    T = [track(pat.get(i, "." * 16)) for i in range(1, 9)]
    for (ti, lane), v in locks.items():
        n, st = T[ti - 1]; j = lanes[lane] - 1
        if callable(v):   # a slow movement: the row is written out as often as it fits into 64 steps
            if not any(s["on"] for s in st): continue
            reps = 64 // n
            if n * reps > n and not any(s["cond"] for s in st): 
                for k in range(n, n * reps): st[k] = dict(st[k % n], cc=list(st[k % n]["cc"]))
                n *= reps; T[ti - 1] = (n, st)
            for k in range(n):
                if st[k]["on"]: st[k]["cc"][j] = min(127, max(0, v(k + 1))) + 1
        else:
            for k, x in v.items():
                for q in range(k - 1, n, len(pat.get(ti, ("." * 16,))[0]) if isinstance(pat.get(ti), tuple) else len(pat.get(ti, "." * 16))):
                    if st[q]["on"]: st[q]["cc"][j] = x + 1
    s = ["G %d 255%s" % (sw, "")]
    for i, (n, st) in enumerate(T):
        s.append("t %d %d 4 0 %d 100 4 0 %d" % (i, n, 36 + i, CC_BASE[i])); s.append("s %d " % i + "".join("%02x" % x for q in st for x in [q["on"], q["cond"], q["prob"], q["vel"], q["len"]] + q["cc"][:5] + [q["pan"]]))
        s.append("e %d 0 4 0 0 0 0 0 0 0 0 0 0 0 0" % i)
        if any(q["cc"][5] or q["cc"][6] for q in st): s.append("X %d " % i + "".join("%02x%02x" % (q["cc"][5], q["cc"][6]) for q in st))
        if any(q["cc"][7] for q in st): s.append("H %d " % i + "".join("%02x" % q["cc"][7] for q in st))
        if any(q["micro"] or q["ratch"] for q in st): s.append("M %d " % i + "".join("%02x%02x" % (q["micro"] & 255, q["ratch"]) for q in st))
    return s
def chunk(kind, pats, locks, lanes, sw):   # kind: 0 none, 1 drum program, 2 DrumSynth
    s = ["TSq3", "F %d" % kind] + lines(pats[0], locks, lanes, sw) + ["W 0"]
    for k, p in enumerate(pats[1:], 1): s += ["Z%d %s" % (k, x) for x in lines(p, locks, lanes, sw)]
    return ("\n".join(s) + "\n").encode() + b"\0"
def main():
    man = sp.load_manifest(out); uid = sp.plugin_uid(man); ver = int(re.search(r"PLUG_VERSION\s*=?\s*(\d+)", open(os.path.join(os.path.dirname(__file__), "../src/params.h")).read())[1]); L = gn.LANES
    P = [(None, "Init", chunk(0, [{}], {}, L["dp"], 50)), ("Default Maps", "Default Drum Program", chunk(1, [{}], {}, L["dp"], 50)), ("Default Maps", "Default Drum Synth", chunk(2, [{}], {}, L["ds"], 50))]
    for folder, kind, v in (("Drum Program", 1, "dp"), ("Drum Synth", 2, "ds")): P += [(folder, x["name"], chunk(kind, x["pats"], x[v], L[v], x["sw"])) for x in gn.GENRES]
    d = os.path.join(out, "Presets"); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    for i, (f, n, c) in enumerate(P): open(os.path.join(d, "%03d-%s%s.xpl" % (i, f + "-" if f else "", n)), "w").write(sp.xpl_text(man, uid, "steprunner8", n, sp.fxb_wrap(c, uid, ver, 0)))
    print("  %d presets, the largest %d bytes" % (len(P), max(len(c) for _, _, c in P)))
main()
