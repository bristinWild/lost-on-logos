#!/usr/bin/env python3
"""build/art/*.svg -> src/qml/art/*.png at twice their size, and icon.js -> src/icons/icon.png. Needs playwright with Chrome, and pngquant."""
import glob, os, subprocess
from playwright.sync_api import sync_playwright

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
out = os.path.join(root, "src/qml/art")
for f in glob.glob(out + "/*.png"):
    os.remove(f)
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get("CHROME"))
    page = b.new_page(device_scale_factor=2)
    for f in sorted(glob.glob(root + "/build/art/*.svg")):
        s = open(f).read()
        w, h = (int(float(s.split(k + '="')[1].split('"')[0])) for k in (" width", " height"))
        page.set_viewport_size({"width": w, "height": h})
        page.set_content('<body style="margin:0">' + s)
        t = os.path.join(out, os.path.basename(f)[:-3] + "png")
        page.screenshot(path=t, omit_background=True)
        subprocess.run(["pngquant", "--force", "--speed", "1", "--quality", "70-95", "--output", t, t], check=True)
    page = b.new_page(viewport={"width": 512, "height": 512}, device_scale_factor=0.5)
    page.set_content('<body style="margin:0">' + subprocess.check_output(["node", root + "/scripts/art/icon.js"], text=True))
    page.screenshot(path=root + "/src/icons/icon.png", omit_background=True)
    b.close()
