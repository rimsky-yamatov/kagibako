#!/usr/bin/env python3
"""src/ と vendor/ から単体で動く HTML を dist/ に作る。"""
import os
def read(p): return open(p, encoding="utf-8").read()
os.makedirs("dist", exist_ok=True)
for src, out in [("kagibako.html", "kagibako.html"), ("flash.html", "kagibako-flash.html")]:
