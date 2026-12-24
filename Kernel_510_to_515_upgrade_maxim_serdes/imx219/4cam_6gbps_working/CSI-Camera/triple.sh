#!/usr/bin/env bash
# Set RAW10 on the serializer/deserializer pads of every connected camera.
# Connected links are detected from the media graph (a serializer channel only
# exists when its camera probed). Override with CAMS="0 2" if needed.
# Only the media-bus code programs the chips; the size is informational.
FMT="${FMT:-SRGGB10_1X10/1920x1080}"
LINKS="${CAMS:-$(media-ctl -p | sed -n 's/^- entity [0-9]*: ser_\([0-3]\)_ch_0 .*/\1/p' | sort -u | tr '\n' ' ')}"
if [ -z "$LINKS" ]; then echo "triple.sh: no cameras found in the media graph"; exit 1; fi
for i in $LINKS; do
    media-ctl -d /dev/media0 -V "\"ser_${i}_ch_0\":0[fmt:$FMT]" || echo "triple.sh: link $i serializer failed"
    media-ctl -d /dev/media0 -V "\"des_ch_${i}\":1[fmt:$FMT]"   || echo "triple.sh: link $i deserializer failed"
done
echo "triple.sh: formats set for link(s): $LINKS"
