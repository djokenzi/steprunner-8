#!/usr/bin/env python3
"""Makes dist/SR-8-Theme-Editor-<version>-launcher.zip from launcher/, app/ and bin/ (run build.sh first).

The zip holds exactly one folder, sr-8-theme-editor, which goes into Launchers/ on the MPC's drive."""
import os, sys, zipfile
VERSION = "1.0.0"; NAME = "sr-8-theme-editor"
here = os.path.dirname(os.path.abspath(__file__)); os.makedirs(os.path.join(here, "dist"), exist_ok=True)
files = {}
for top, into in (("launcher", ""), ("app", ""), ("bin", "bin/")):
    base = os.path.join(here, top)
    if not os.path.isdir(base): sys.exit("missing %s/: run build.sh first" % top)
    for r, _, fs in os.walk(base):
        for f in fs: p = os.path.join(r, f); files[into + os.path.relpath(p, base).replace(os.sep, "/")] = p
files["README.txt"] = os.path.join(here, "README.txt"); files["LICENSE"] = os.path.join(here, "../LICENSE")
out = os.path.join(here, "dist", "SR-8-Theme-Editor-%s-launcher.zip" % VERSION)
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for n in sorted(files):
        i = zipfile.ZipInfo(NAME + "/" + n, (2026, 12, 31, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED
        i.external_attr = (0o755 if n.endswith(".sh") or n.startswith("bin/") else 0o644) << 16
        z.writestr(i, open(files[n], "rb").read())
print(out, len(files), "files")
