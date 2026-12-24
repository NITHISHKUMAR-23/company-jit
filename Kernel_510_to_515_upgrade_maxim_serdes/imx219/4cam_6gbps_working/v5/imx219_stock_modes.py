#!/usr/bin/env python3
# Merge NVIDIA's stock IMX219 modes into the GMSL overlay, keeping each camera's link properties.
# Usage: python3 imx219_stock_modes.py <gmsl-overlay.dts> <stock-imx219.dts> <out.dts>
import re, sys
KEEP = ["tegra_sinterface", "vc_id", "lane_polarity", "num_lanes", "phy_mode",
        "discontinuous_clk", "cil_settletime", "serdes_pix_clk_hz", "serdes_link_freq"]

def block_end(t, o):
    d = 0
    for i in range(o, len(t)):
        if t[i] == '{': d += 1
        elif t[i] == '}':
            d -= 1
            if d == 0: return t.index(';', i) + 1
    raise ValueError("unbalanced braces")

def props(b):
    return [(m.group(1), m.group(2)) for m in re.finditer(r'^\s*([\w,.-]+)\s*=\s*"([^"]*)"\s*;', b, re.M)]

def stock_modes(path):
    t = open(path).read()
    m = re.search(r'imx219[\w-]*@10\s*\{', t)
    if not m: sys.exit("no imx219@10 node in " + path)
    o = t.index('{', m.start()); n = t[o:block_end(t, o)]
    out = []
    for mm in re.finditer(r'^\s*(mode\d+)\s*\{', n, re.M):
        oo = n.index('{', mm.start()); out.append((mm.group(1), props(n[oo:block_end(n, oo)])))
    if not out: sys.exit("no modes in " + path)
    return out

def render(name, p, ind):
    return "\n".join([f"{ind}{name} {{"] + [f'{ind}\t{k} = "{v}";' for k, v in p] + [f"{ind}}};"])

def main():
    if len(sys.argv) != 4: sys.exit("usage: imx219_stock_modes.py <overlay.dts> <stock.dts> <out.dts>")
    ov, st, outp = sys.argv[1:]
    modes = stock_modes(st); t = open(ov).read(); pos = 0; n = 0
    while True:
        m = re.search(r'imx219_\d+: imx219@10\s*\{', t[pos:])
        if not m: break
        so = t.index('{', pos + m.start()); se = block_end(t, so); node = t[so:se]
        spans = []
        for mm in re.finditer(r'^(\s*)(mode\d+)\s*\{', node, re.M):
            oo = node.index('{', mm.start()); spans.append((mm.start(), block_end(node, oo), mm.group(1).lstrip('\n')))
        if not spans: sys.exit("sensor without mode0 in overlay")
        fs, fe, ind = spans[0]
        link = {k: v for k, v in props(node[fs:fe]) if k in KEEP}
        new = []
        for name, p in modes:
            mp = [(k, link.get(k, v)) for k, v in p]
            have = {k for k, _ in mp}
            mp += [(k, link[k]) for k in KEEP if k in link and k not in have]
            new.append(render(name, mp, ind))
        nn = node[:fs] + "\n" + "\n".join(new) + node[spans[-1][1]:]
        t = t[:so] + nn + t[se:]; pos = so + len(nn); n += 1
    open(outp, "w").write(t)
    print(f"{n} sensor(s) updated with {len(modes)} stock modes: " +
          ", ".join(f"{a} {dict(p).get('active_w','?')}x{dict(p).get('active_h','?')}" for a, p in modes))

main()
