#!/usr/bin/env python3
"""OFFCUT DS -- by Synth Centric.  Manual PDF and the release zip.
Needs `pip install markdown` and Node.js with Playwright."""
import os, subprocess, zipfile
import markdown
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R = lambda *p: os.path.join(ROOT, *p)
CSS = """@page{size:A4;margin:16mm 17mm}body{font:10.5pt/1.5 'DejaVu Sans',Arial,sans-serif;color:#111}
h1{font-size:30pt;margin:0}h2{margin:26px 0 6px;border-top:1px solid #bbb;padding-top:12px;break-after:avoid}h3{break-after:avoid}
table{border-collapse:collapse;width:100%;margin:10px 0;font-size:9.5pt}tr{break-inside:avoid}td,th{border-bottom:1px solid #ccc;padding:5px 8px 5px 0;text-align:left;vertical-align:top}
pre,code{font-family:'DejaVu Sans Mono',monospace;font-size:9pt}pre{background:#f1f1ec;padding:10px;break-inside:avoid}
blockquote{border-left:4px solid #f45423;margin:12px 0;padding:2px 12px;background:#f8f5ef;break-inside:avoid}a{color:#111}
img{width:58mm;image-rendering:pixelated;display:block;margin:10px 0}hr{border:0;border-top:1px solid #bbb;margin-top:24px}"""
html = markdown.markdown(open(R("docs/MANUAL.md"), encoding="utf-8").read(), extensions=["tables", "fenced_code", "sane_lists"])
tmp = R("docs", "_manual.html")
open(tmp, "w", encoding="utf-8").write("<meta charset=utf-8><title>Offcut DS manual</title><style>%s</style>%s" % (CSS, html))
pdf = R("release", "Offcut_DS_Manual.pdf")
os.makedirs(R("release"), exist_ok=True)
subprocess.check_call(["node", "-e", "const{chromium}=require('playwright');(async()=>{const b=await chromium.launch(),p=await b.newPage();"
    "await p.goto('file://%s');await p.pdf({path:'%s',preferCSSPageSize:true});await b.close()})()" % (tmp, pdf)])
os.remove(tmp)
with zipfile.ZipFile(R("release", "Offcut_DS_Test_0.1.zip"), "w", zipfile.ZIP_DEFLATED) as z:
    z.write(R("offcut_test.nds"), "offcut_test.nds")
    z.write(pdf, "Offcut_DS_Manual.pdf")
    z.write(R("THIRD_PARTY_NOTICES.md"), "THIRD_PARTY_NOTICES.md")
    for f in sorted(os.listdir(R("card", "offcut"))): z.write(R("card", "offcut", f), "offcut/" + f)
