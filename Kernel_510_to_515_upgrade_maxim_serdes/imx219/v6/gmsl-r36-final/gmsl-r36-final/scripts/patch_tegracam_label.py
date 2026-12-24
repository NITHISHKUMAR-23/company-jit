#!/usr/bin/env python3
"""
Name tegracam sensor subdevices after their DT "label" (e.g. cam_0) instead of
"<driver> <bus>-<addr>". Same behaviour as ADI's R35 commit 9d5f63d9b.
Usage: python3 patch_tegracam_label.py <nvidia-oot>/drivers/media/platform/tegra/camera/tegracam_v4l2.c
"""
import sys
p = sys.argv[1]
s = open(p).read()
if "Name the subdev after the DT" in s:
    sys.exit("already patched")
anchor = "\tv4l2_i2c_subdev_init(sd, tc_dev->client, &v4l2sd_ops);\n"
if s.count(anchor) != 1:
    sys.exit("anchor line not found exactly once - file differs, patch by hand")
s = s.replace(anchor, anchor +
    "\n\t/* Name the subdev after the DT \"label\" (e.g. cam_0), as on R35 (ADI 9d5f63d9b).\n"
    "\t * Keeps names fixed per GMSL link, independent of I2C bus numbering. */\n"
    "\t{\n"
    "\t\tconst char *label;\n\n"
    "\t\tif (!device_property_read_string(dev, \"label\", &label))\n"
    "\t\t\tstrscpy(sd->name, label, sizeof(sd->name));\n"
    "\t}\n")
if "#include <linux/property.h>" not in s:
    i = s.index("#include <")
    s = s[:i] + "#include <linux/property.h>\n" + s[i:]
open(p, "w").write(s)
print("patched", p)
