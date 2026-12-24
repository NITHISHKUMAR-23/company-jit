#!/usr/bin/env python3
"""
Give every IMX219 in the GMSL overlay the same sensor modes as NVIDIA's stock
(direct-connect) IMX219 device tree, so Argus behaves exactly like a directly
connected camera (full-resolution readout + downscaling, same mode list).

Optical/timing properties come from NVIDIA's stock file, per mode.
GMSL link properties are kept from each camera's current mode0:
  tegra_sinterface, vc_id, lane_polarity, num_lanes, phy_mode,
  discontinuous_clk, cil_settletime, serdes_pix_clk_hz, serdes_link_freq

Usage:
  python3 imx219_stock_modes.py <gmsl-overlay.dts> <nvidia-imx219.dtsi> <out.dts>
"""
import re
import sys

KEEP = ["tegra_sinterface", "vc_id", "lane_polarity", "num_lanes", "phy_mode",
        "discontinuous_clk", "cil_settletime", "serdes_pix_clk_hz", "serdes_link_freq"]


def block_end(text, open_idx):
    """Index just past the '};' that closes the '{' at open_idx."""
    depth = 0
    i = open_idx
    while i < len(text):
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
            if depth == 0:
                j = text.index(';', i)
                return j + 1
        i += 1
    raise ValueError("unbalanced braces")


def parse_props(body):
    """'name = "value";' lines -> ordered list of (name, value)."""
    props = []
    for m in re.finditer(r'^\s*([\w,.-]+)\s*=\s*"([^"]*)"\s*;', body, re.M):
        props.append((m.group(1), m.group(2)))
    return props


def stock_modes(dtsi):
    """Modes of the first IMX219 node in NVIDIA's file: [(name, props), ...]."""
    text = open(dtsi).read()
    m = re.search(r'imx219[\w-]*@10\s*\{', text)
    if not m:
        sys.exit(f"no imx219@10 node found in {dtsi}")
    node_open = text.index('{', m.start())
    node = text[node_open:block_end(text, node_open)]
    modes = []
    for mm in re.finditer(r'^\s*(mode\d+)\s*\{', node, re.M):
        o = node.index('{', mm.start())
        modes.append((mm.group(1), parse_props(node[o:block_end(node, o)])))
    if not modes:
        sys.exit(f"no modeN nodes found under imx219 in {dtsi}")
    return modes


def render_mode(name, props, indent):
    lines = [f"{indent}{name} {{"]
    lines += [f'{indent}\t{k} = "{v}";' for k, v in props]
    lines.append(f"{indent}}};")
    return "\n".join(lines)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    overlay, dtsi, out = sys.argv[1:]
    modes = stock_modes(dtsi)
    text = open(overlay).read()

    sensors = 0
    pos = 0
    while True:
        m = re.search(r'imx219_\d+: imx219@10\s*\{', text[pos:])
        if not m:
            break
        s_open = text.index('{', pos + m.start())
        s_end = block_end(text, s_open)
        node = text[s_open:s_end]

        # all existing modeN blocks of this sensor
        mode_spans = []
        for mm in re.finditer(r'^(\s*)(mode\d+)\s*\{', node, re.M):
            o = node.index('{', mm.start())
            mode_spans.append((mm.start(), block_end(node, o), mm.group(1).lstrip('\n')))
        if not mode_spans:
            sys.exit("sensor without mode0 in overlay")

        first_start, _, indent = mode_spans[0]
        first_body = node[first_start:mode_spans[0][1]]
        link = dict((k, v) for k, v in parse_props(first_body) if k in KEEP)

        new_modes = []
        for name, props in modes:
            merged = [(k, link.get(k, v)) for k, v in props]
            present = {k for k, _ in merged}
            merged += [(k, link[k]) for k in KEEP if k in link and k not in present]
            new_modes.append(render_mode(name, merged, indent))

        last_end = mode_spans[-1][1]
        new_node = node[:first_start] + "\n" + "\n".join(new_modes) + node[last_end:]
        text = text[:s_open] + new_node + text[s_end:]
        pos = s_open + len(new_node)
        sensors += 1

    open(out, "w").write(text)
    print(f"{sensors} sensor(s) updated with {len(modes)} stock modes: "
          + ", ".join(f"{n} {dict(p).get('active_w', '?')}x{dict(p).get('active_h', '?')}"
                      for n, p in modes))


if __name__ == "__main__":
    main()
