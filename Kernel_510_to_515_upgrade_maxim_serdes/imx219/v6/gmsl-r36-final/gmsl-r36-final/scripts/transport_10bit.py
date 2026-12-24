#!/usr/bin/env python3
"""
Convert a GMSL overlay (.dts or .dtsi) to 10-bit RAW10 transport without
embedded data, so every link works at 3 Gbps as well as 6 Gbps.

  RAW10 in 16-bit containers + embedded data : ~2.9 Gbps per line burst -> 6 Gbps only
  plain 10-bit RAW10, no embedded data       : ~1.8 Gbps per line burst -> 3 and 6 Gbps

Changes:
  1. serializer pipe@N: drop maxim,dbl8 / maxim,soft-bpp / maxim,bpp
     (MAX96717 then derives the pipe width from RAW10 = 10 bit)
  2. drop every channel@N marked maxim,embedded-data
     (serializer channel@1 and deserializer channel@4..7, which point at each other)
  3. sensor modes: embedded_metadata_height = "0"

Usage: python3 transport_10bit.py <in.dts|.dtsi> <out.dts|.dtsi>
"""
import re
import sys


def block_end(t, o):
    d = 0
    for i in range(o, len(t)):
        if t[i] == '{':
            d += 1
        elif t[i] == '}':
            d -= 1
            if d == 0:
                return t.index(';', i) + 1
    raise ValueError("unbalanced braces")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1:]
    t = open(src).read()

    # 1. pipe width overrides
    t, n_pipe = re.subn(r'\n[ \t]*maxim,(?:dbl8|soft-bpp|bpp)\b[^;]*;', '', t)

    # 2. embedded-data channels (remove whole node incl. leading indentation/newline)
    n_emb = 0
    while True:
        m = None
        for mm in re.finditer(r'\n[ \t]*channel@\d+\s*\{', t):
            o = t.index('{', mm.start())
            body = t[o:block_end(t, o)]
            if 'maxim,embedded-data' in body:
                m = (mm.start(), block_end(t, o))
                break
        if not m:
            break
        t = t[:m[0]] + t[m[1]:]
        n_emb += 1

    # 3. no embedded lines expected by VI/Argus
    t, n_meta = re.subn(r'embedded_metadata_height = "\d+";', 'embedded_metadata_height = "0";', t)

    open(dst, "w").write(t)
    print(f"pipe overrides removed: {n_pipe}, embedded-data channels removed: {n_emb}, "
          f"modes set to embedded_metadata_height 0: {n_meta}")


if __name__ == "__main__":
    main()
