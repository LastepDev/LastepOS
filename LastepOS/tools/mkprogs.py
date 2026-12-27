#!/usr/bin/env python3
"""Склеивает build/prog_*.bin в build/progs.h (каждый: 'LEXE' + код)."""
import sys, glob, os
out = ["/* Сгенерировано tools/mkprogs.py */", "typedef struct { const char *name; unsigned len; const unsigned char *data; } BuiltinExe;"]
names = []
for p in sorted(glob.glob("build/prog_*.bin")):
    n = os.path.basename(p)[5:-4]
    d = b"LEXE" + open(p, "rb").read()
    assert len(d) <= 1900, (n, len(d))
    out.append(f"static const unsigned char exe_{n}[] = {{" + ",".join(map(str, d)) + "};")
    names.append(n)
out.append("static const BuiltinExe builtin_exes[] = {" + ",".join(f'{{"{n}.exe",sizeof(exe_{n}),exe_{n}}}' for n in names) + "};")
out.append(f"#define NBUILTIN {len(names)}")
open("build/progs.h", "w").write("\n".join(out) + "\n")
print("exe:", names)
