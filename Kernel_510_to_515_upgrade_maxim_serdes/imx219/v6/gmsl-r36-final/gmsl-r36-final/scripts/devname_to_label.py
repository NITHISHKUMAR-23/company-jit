#!/usr/bin/env python3
"""
Point every tegra-camera-platform module at its sensor's label instead of its
I2C bus name: devname = "cam_<link>", where <link> is the deserializer ATR bus
(GMSL link A=0 .. D=3) in the module's proc-device-tree path. The sensor nodes
in these overlays are labelled cam_<link> to match.
Needs the tegracam label patch (patch_tegracam_label.py) on the Jetson.
Usage: python3 devname_to_label.py <overlay.dts or .dtsi>   (edits in place)
"""
import re, sys
p = sys.argv[1]; s = open(p).read()
n = 0
def fix(m):
    global n
    link = re.search(r'gmsl-deserializer@27/i2c-atr/i2c@(\d)/', m.group(3))
    if not link:
        return m.group(0)
    n += 1
    return f'devname = "cam_{link.group(1)}";{m.group(1)}{m.group(2)}proc-device-tree = "{m.group(3)}";'
s = re.sub(r'devname = "[^"]*";([^\n]*\n)(\s*)proc-device-tree = "([^"]*)";', fix, s)
# sensor labels must match: imx219 on link L gets label "cam_L"
open(p, "w").write(s)
labels = re.findall(r'label = "(cam_\d)";', s)
print(f"{n} devname(s) set; sensor labels in file: {labels}")
