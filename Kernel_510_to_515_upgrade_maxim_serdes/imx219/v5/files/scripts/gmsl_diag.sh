#!/usr/bin/env bash
OUT=/tmp/gmsl_diag.txt
exec > >(tee $OUT) 2>&1
cd ~/CSI-Camera && ./triple.sh
sudo dmesg -C

v4l2-ctl -d /dev/video0 --set-fmt-video=width=1920,height=1080,pixelformat=RG10 \
  --set-ctrl bypass_mode=0 --stream-mmap --stream-count=300 > /dev/null 2>&1 &
sleep 4

echo "=== IMX219 registers (bus 15) ==="
echo -n "chip id (02 19):          "; sudo i2ctransfer -f -y 15 w2@0x10 0x00 0x00 r2
echo -n "mode_select (01=stream):  "; sudo i2ctransfer -f -y 15 w2@0x10 0x01 0x00 r1
echo -n "frame count:              "; sudo i2ctransfer -f -y 15 w2@0x10 0x00 0x18 r1
sleep 1
echo -n "frame count 1s later:     "; sudo i2ctransfer -f -y 15 w2@0x10 0x00 0x18 r1
echo -n "x/y output size:          "; sudo i2ctransfer -f -y 15 w2@0x10 0x01 0x6c r4
echo -n "csi lanes (0x0114, 01=2): "; sudo i2ctransfer -f -y 15 w2@0x10 0x01 0x14 r1
echo -n "ser MFP0 reset 0x2be:     "; sudo i2ctransfer -f -y 11 w2@0x40 0x02 0xbe r1

sudo v4l2-ctl -d /dev/v4l-subdev8 --log-status > /dev/null
sudo v4l2-ctl -d /dev/v4l-subdev7 --log-status > /dev/null
kill %1 2>/dev/null; sleep 1

echo "=== kernel log ==="
sudo dmesg | grep -vE ": (read|write|update) [-0-9]+ 0x" \
  | grep -E "imx219|uncorr|corr_err|pclkdet|phy_pkt_cnt|csi_pkt_cnt|phy_clk_cnt|video_lock|csi2_pkt_cnt|tun_pkt_cnt|s_stream|tegracam"
echo "Saved to $OUT"
