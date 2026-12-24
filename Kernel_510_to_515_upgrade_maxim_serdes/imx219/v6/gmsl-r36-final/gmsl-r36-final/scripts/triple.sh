#!/usr/bin/env bash
# Set the media-bus format on the GMSL serializer/deserializer channels.
# Only the code (RAW10) programs the chips; the size is informational.
# Pads: serializer sink = pad 0, deserializer source = pad 1.
FMT="${FMT:-SRGGB10_1X10/1920x1080}"
CAMS="${CAMS:-0}"          # e.g. CAMS="0 1 2 3" when four cameras are connected
for i in $CAMS; do
    media-ctl -d /dev/media0 -V "\"ser_${i}_ch_0\":0[fmt:$FMT]"
    media-ctl -d /dev/media0 -V "\"des_ch_${i}\":1[fmt:$FMT]"
done
