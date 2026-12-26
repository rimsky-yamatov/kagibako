#!/usr/bin/env python3
"""src/ と vendor/ から単体で動く HTML を docs/ (GitHub Pages の公開元) に作る。"""
import os
def read(p): return open(p, encoding="utf-8").read()
os.makedirs("docs", exist_ok=True)
for src, out in [("kagibako.html", "kagibako.html"), ("flash.html", "kagibako-flash.html")]:
    page = read("src/" + src)
    page = page.replace("__LIB__", read("vendor/argon2.umd.min.js"))
    page = page.replace("__NOBLE__", read("vendor/noble-chacha.js"))
    open("docs/" + out, "w", encoding="utf-8").write(page)
