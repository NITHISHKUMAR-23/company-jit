#!/usr/bin/env python3
import sys
p = 'max_des.c'; s = open(p).read()
if 'max_link_rate' in s: sys.exit("max_des.c: already patched")
a1 = '''MODULE_PARM_DESC(ser_rate_upgrade,
		 "Switch serializers found at a lower GMSL2 rate to the highest rate (default: on)");
'''
a2 = '''		if (i < max) {
			dev_info(priv->dev, "Link %u: serializer found at %s\\n", link->index,
				 i == MAX_SERDES_GMSL_2_6GBPS ? "6 Gbps" : "3 Gbps");
			if (ser_rate_upgrade &&
			    !max_des_upgrade_link_rate(priv, link, alias, i, max))
				i = max;
		}
'''
for a in (a1, a2):
    if s.count(a) != 1: sys.exit("max_des.c: anchor not found - apply patch_rate_upgrade.py first")
s = s.replace(a1, '''MODULE_PARM_DESC(ser_rate_upgrade,
		 "Switch each link to the target GMSL2 rate after discovery (default: on)");

static unsigned int max_link_rate = 6;
module_param(max_link_rate, uint, 0644);
MODULE_PARM_DESC(max_link_rate, "Target GMSL2 link rate in Gbps: 6 (default) or 3");
''')
s = s.replace(a2, '''		/* Target: the highest rate, or 3 Gbps when max_link_rate=3. */
		target = max;
		if (max_link_rate == 3 &&
		    (priv->ops->versions & BIT(MAX_SERDES_GMSL_2_3GBPS)))
			target = MAX_SERDES_GMSL_2_3GBPS;

		if (i != target) {
			dev_info(priv->dev, "Link %u: serializer found at %s\\n", link->index,
				 i == MAX_SERDES_GMSL_2_6GBPS ? "6 Gbps" : "3 Gbps");
			if (ser_rate_upgrade &&
			    !max_des_upgrade_link_rate(priv, link, alias, i, target))
				i = target;
		}
''')
d = "\tint min, max, i;\n"
if s.count(d) != 1: sys.exit("max_des.c: declaration anchor not found")
s = s.replace(d, "\tint min, max, i, target;\n")
open(p, 'w').write(s); print("max_des.c: patched")
