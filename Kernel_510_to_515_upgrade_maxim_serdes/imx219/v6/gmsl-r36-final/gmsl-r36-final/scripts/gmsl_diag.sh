#!/usr/bin/env bash
# Stream briefly and report status of every stage for one GMSL link:
# sensor -> serializer -> GMSL -> deserializer.
#   ./gmsl_diag.sh            # link A (0)
#   LINK=2 ./gmsl_diag.sh     # link C
LINK=${LINK:-0}
OUT=/tmp/gmsl_diag_link$LINK.txt
exec > >(tee "$OUT") 2>&1
CAMS=$LINK "$(dirname "$0")/triple.sh"

adapter() { for a in /sys/bus/i2c/devices/i2c-*; do [ "$(cat "$a/name" 2>/dev/null)" = "$1" ] && { basename "$a" | sed 's/i2c-//'; return; }; done; }
DES=""; for d in /sys/bus/i2c/devices/*-0027; do [ "$(cat "$d/name" 2>/dev/null)" = max96724 ] && DES=$(basename "$d"); done
DESBUS=${DES%-*}
SERBUS=$(adapter "i2c-${DESBUS}-atr-${LINK}")
SBUS=$(adapter "i2c-${SERBUS}-atr-0")
SER_SD=$(media-ctl -e "ser_${LINK}_ch_0" 2>/dev/null); DES_SD=$(media-ctl -e "des_ch_${LINK}" 2>/dev/null)
SENS=$(media-ctl -p | awk -v e="ser_${LINK}_ch_0 (" 'index($0,e){f=1} f&&/<- "/{sub(/.*<- "/,""); sub(/".*/,""); print; exit}')
VID=$(media-ctl -e "vi-output, $SENS" 2>/dev/null)
echo "link $LINK: deserializer $DES, serializer bus ${SERBUS:-?}, sensor '${SENS:-?}' on bus ${SBUS:-?}, video ${VID:-?}"
if [ -z "$SERBUS" ] || [ -z "$SBUS" ] || [ -z "$VID" ]; then
    echo "link $LINK incomplete (no camera, or not probed): run gmsl_check.sh"; exit 1
fi

sudo dmesg -C
v4l2-ctl -d "$VID" --set-fmt-video=width=1920,height=1080,pixelformat=RG10 \
  --set-ctrl bypass_mode=0 --stream-mmap --stream-count=300 > /dev/null 2>&1 &
sleep 4
echo "=== IMX219 registers (bus $SBUS) ==="
echo -n "chip id (02 19):          "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x00 0x00 r2
echo -n "mode_select (01=stream):  "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x01 0x00 r1
echo -n "frame count:              "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x00 0x18 r1
sleep 1
echo -n "frame count 1s later:     "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x00 0x18 r1
echo -n "x/y output size:          "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x01 0x6c r4
echo -n "csi lanes (0x0114, 01=2): "; sudo i2ctransfer -f -y "$SBUS" w2@0x10 0x01 0x14 r1
echo -n "ser MFP0 reset 0x2be:     "; sudo i2ctransfer -f -y "$SERBUS" w2@0x40 0x02 0xbe r1
[ -n "$SER_SD" ] && sudo v4l2-ctl -d "$SER_SD" --log-status > /dev/null
[ -n "$DES_SD" ] && sudo v4l2-ctl -d "$DES_SD" --log-status > /dev/null
kill %1 2>/dev/null; sleep 1
echo "=== kernel log (deserializer lists pipes 0-3 and PHYs 0-3 in order) ==="
sudo dmesg | grep -vE ": (read|write|update) [-0-9]+ 0x" \
  | grep -E "imx219|cam_|uncorr|corr_err|pclkdet|phy_pkt_cnt|csi_pkt_cnt|phy_clk_cnt|video_lock|csi2_pkt_cnt|tun_pkt_cnt"
echo "Saved to $OUT"
