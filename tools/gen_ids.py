#!/usr/bin/env python3
"""Writes src/mpc_ids.inc: the LINK pages of drum programs and keygroups, in groups. Only ids that paramBridge found safe for that kind of track.
Usage: tools/gen_ids.py <biomassa/mpc-plugins checkout>"""
import re, sys
P = sys.argv[1] + "/paramBridge/"
T = [(int(a), n, int(f)) for a, n, f in re.findall(r'\{ (\d+), "([^"]*)", -?\d+, -?\d+, (\d+) \}', open(P + "src/param_table.h").read())]
hid = dict(tuple(map(int, l.split("#")[0].split())) for l in open(P + "data/kg_hidden.txt") if re.match(r"\d+ \d+", l))
OSC = {1: "Osc Decay", 2: "Osc Start Phase", 3: "Osc Precision", 4: "Osc Fuzz"}   # the MPC's own menu; 5-7 are "Unused"
OWN = {522: "Send 1", 523: "Send 2", 524: "Send 3", 525: "Send 4", 517: "Pan", 518: "Level", 998: "Vel Scaling"}
def short(i, n):
    if i in OWN: return OWN[i]
    m = re.match(r"(Layer \d) Osc Param (\d)$", n)
    if m: return m.group(1) + " " + OSC[int(m.group(2))] if int(m.group(2)) in OSC else None
    for a, b in (("Velocity", "Vel"), ("Resonance", "Reso"), ("Articulation", "Art"), ("Time Scaling", "Time Scale"), (" to ", " To ")): n = n.replace(a, b)
    return n
def layer(n): m = re.match(r"Layer (\d) ", n); return int(m.group(1)) if m else 0
E = [519, 528, 520, 529, 521, 531, 532, 533, 534, 535, 543, 544, 545, 546, 547, 552]
LAY = [1039, 1047, 1055, 1063, 1043, 1051, 1059, 1067, 1044, 1052, 1060, 1068, 1142, 1143, 1144, 1145]
# (page, group, the ids of its Q-Links); a group goes on with what the rule after it matches
KINDS = {
 "PAD": (4, [
    ("MAIN", "MAIN", [513, 514, 515, 516, 519, 528, 520, 521, 518, 517, 522, 523, 524, 525, 1082, 998], r"Pad |Insert Enable"),
    ("ENV", "ENVELOPES", E, r".*Env |Ramp"),
    ("LFO", "LFO", [1088, 1089, 1084, 1085, 1086, 1087, 1219, 1220, 1221, 1234, 1235, 1222, 1223, 1224], r"LFO"),
    (None, "VELOCITY", [], r"Vel "), (None, "RANDOM", [], r"(?!Layer).*(Random|Drift|Note Counter)"), (None, "ARTICULATION", [], r"Art "),
    ("DRUM FX", "DRUM FX", [1009, 1000, 1010, 1001, 1011, 1002, 1012, 1003, 1013, 1004, 1014, 1005, 1015, 1006, 1016, 1007], r"DrumFX"),
    ("LAYERS", "LAYERS", LAY, r"Layer Cross")] + [(None, "LAYER %d" % k, [], r"Layer %d " % k) for k in range(1, 9)]),
 "KIT": (16, [("KIT", "KIT", [7, 10, 91, 92, 93, 94, 1110, 1111, 256, 257], r"")]),
 "KGP": (32, [   # the first two pages make the signature of a saved link: leave them there
    ("MAIN", "MAIN", [514, 515, 516, 1082, 519, 528, 520, 529, 521, 7, 10, 91, 92, 93, 94, 1110], None),
    ("FILTER 2", "FILTER 2", [605, 606, 607, 1214, 1207, 1208, 1209, 1210, 1211, 1212, 1213, 1215, 1079, 1080, 1081], r"(Cutoff|Reso) 2|(?!Aux).*Filter 2"),
    ("ENV", "ENVELOPES", E, r"(Amp|Filter|Pitch) Env|Ramp"), (None, "AUX ENVELOPE", [], r"Aux Env"),
    ("LFO", "LFO", [1088, 1089, 1084, 1085, 1086, 1215, 1219, 1220, 1221, 1234, 1235, 1229, 1230, 1231, 1232, 1222], r"LFO"),
    (None, "VELOCITY", [], r"Vel "), (None, "NOTES 1-4", [], r"Note \d|Unison Mode"),
    ("GLOBAL", "GLOBAL", [1163, 1164, 1165, 1225, 1226, 1227, 1175, 1244, 1245, 1246, 1111, 1112], r"")]),
 "KEY": (8, [("LAYERS", "", LAY, None), ("MIX", "", [518, 517, 522, 523, 524, 525, 526, 527, 1146, 1147, 1148, 1149], None)] + [("LAYER %d" % k, "", [], r"Layer %d " % k) for k in range(1, 9)]),
}
names, out = {}, ""
for kind, (bit, groups) in KINDS.items():
    ok, seen = {}, set()
    for i, n, f in T:
        n = short(i, n)
        if f & bit and i < 10000 and n and n not in seen: ok[i] = n; seen.add(n)
    q = {i for g in groups for i in g[2]}; left = {i: n for i, n in ok.items() if i not in q}; rows = []
    for name, group, ids, rule in groups:
        for i in ids: names[i] = ok[i]
        if ids: rows.append((name, group, ids))
        if rule is None: continue
        more = [i for i, n in left.items() if re.match(rule, n)]
        for i in more: names[i] = left.pop(i)
        base = name or group; n0 = 1 if ids else 0; pages = [more[k:k + 16] for k in range(0, len(more), 16)]
        for k, p in enumerate(pages): rows.append((base if k + n0 == 0 else "%s %s" % (base, k + n0 + 1) if not base[-1].isdigit() else "%s %s" % (base, "ABCD"[k + n0]), group, p))
    assert not left, (kind, left)
    out += "static const Page %s[] = {\n" % kind + "".join('    {"%s", "%s", {%s}},\n' % (a, b, ", ".join(map(str, c + [0] * (16 - len(c))))) for a, b, c in rows) + "};\n"
    print(kind, len(rows), "pages:", ", ".join("%s(%d)" % (r[0], len(r[2])) for r in rows))
s = """// Written by tools/gen_ids.py from paramBridge's table (biomassa/mpc-plugins, MIT): only ids it found safe to read and write for that
// kind of track. The registry is the same in 3.10.1.12 and 3.11.0.12. hidden: a keygroup program keeps this one under another id, at 258.
struct Page { const char *name, *group; short id[16]; };
struct Id { short id, hidden; const char *name; };
static const Id IDS[] = {
""" + ", ".join('{%d, %d, "%s"}' % (i, hid.get(i, -1), n) for i, n in sorted(names.items())) + "};\n" + out
open("src/mpc_ids.inc", "w").write(s); print(len(names), "ids")
