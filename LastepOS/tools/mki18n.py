#!/usr/bin/env python3
"""tools/translations.txt (ru¦en¦es¦de¦fr, одна строка = одна фраза) -> i18n.h"""
rows = [l.rstrip("\n").split("\u00a6") for l in open("tools/translations.txt", encoding="utf-8") if l.strip()]
out = ["/* Сгенерировано tools/mki18n.py. Не править руками. */",
       "typedef struct { const char *k; const char *v[4]; } I18n;",
       "static const I18n I18N[] = {"]
for r in rows:
    assert len(r) == 5, r
    out.append("    { " + ", ".join('"%s"' % x if i == 0 else '"%s"' % x for i, x in enumerate(r[:1])) + ", { " + ", ".join('"%s"' % x for x in r[1:]) + " } },")
out.append("};")
open("i18n.h", "w", encoding="utf-8").write("\n".join(out) + "\n")
print(len(rows), "phrases")
