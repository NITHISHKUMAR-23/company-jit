#!/usr/bin/env bash
# GMSL camera health check (no streaming). Run on the Jetson after boot:
#   sudo ./gmsl_check.sh
# Each line: PASS / WARN / FAIL + what it means. Fix the first FAIL first.

KREL=$(uname -r)
pass() { printf "  \e[32mPASS\e[0m %s\n" "$*"; }
warn() { printf "  \e[33mWARN\e[0m %s\n" "$*"; }
fail() { printf "  \e[31mFAIL\e[0m %s\n" "$*"; FAILED=1; }
FAILED=0

echo "== 1. System"
mount | grep -q " / .*(rw" && pass "root filesystem is read-write" \
    || fail "root filesystem is read-only: repair the SD card (e2fsck) before anything else"
dmesg | grep -q "EXT4-fs error" && warn "EXT4 errors in dmesg: check the SD card" || pass "no EXT4 errors"
echo "       kernel: $KREL"

echo "== 2. Modules (version + loaded)"
for m in i2c-atr max_serdes_all max96724 max96717 nv_imx219; do
    f=$(modinfo -n "$m" 2>/dev/null)
    if [ -z "$f" ]; then fail "$m: not installed (Step 1/2 of the guide)"; continue; fi
    vm=$(modinfo -F vermagic "$m" | awk '{print $1}')
    [ "$vm" = "$KREL" ] && pass "$m: vermagic $vm ($f)" \
        || fail "$m: built for $vm, kernel is $KREL -> rebuild against this kernel"
done
for m in i2c_atr max_serdes_all max96724 max96717 nv_imx219; do
    lsmod | grep -q "^$m " && pass "$m loaded" || fail "$m not loaded (dmesg | grep -i $m)"
done
strings "$(modinfo -n max96717 2>/dev/null)" 2>/dev/null | grep -q "No serializer mapped" \
    && pass "max96717 has fail-fast for empty links" || warn "old max96717.ko (slow boot with empty links)"

echo "== 3. Device tree (overlay)"
DES=$(ls -d /proc/device-tree/cam_i2cmux/i2c@*/gmsl-deserializer@27 2>/dev/null | head -1)
if [ -z "$DES" ]; then
    fail "no gmsl-deserializer@27 in the live device tree: OVERLAYS line in /boot/extlinux/extlinux.conf?"
else
    pass "deserializer node: ${DES#/proc/device-tree}"
    for s in $(find "$DES" -type d -name "imx219@10"); do
        sz=$(stat -c %s "$(dirname "$s")/reg" 2>/dev/null)
        [ "$sz" = "8" ] && pass "sensor bus reg has 2 cells (${s#$DES/})" \
            || fail "sensor bus reg is ${sz:-?} bytes, need 8 (two-cell reg fix) -> old overlay"
        n=$(ls -d "$s"/mode* 2>/dev/null | wc -l)
        nsp=$(ls "$s"/mode*/serdes_pix_clk_hz 2>/dev/null | wc -l)
        [ "$n" = "$nsp" ] && pass "$n mode(s), all with serdes_pix_clk_hz" \
            || fail "$nsp of $n modes have serdes_pix_clk_hz -> frames start but never end"
    done
    [ -e "$DES/channel@0/ports/port@1/endpoint/link-frequencies" ] \
        && pass "deserializer CSI output is port@1 (sink-first pad order)" \
        || fail "deserializer CSI output not on port@1 -> overlay and drivers from different versions"
fi

echo "== 4. I2C devices and driver binding"
for d in /sys/bus/i2c/devices/*; do
    [ -e "$d/name" ] || continue
    n=$(cat "$d/name"); b=$(basename "$(readlink "$d/driver" 2>/dev/null)" 2>/dev/null)
    case "$n" in
        max96724|max96717|imx219)
            [ -n "$b" ] && pass "$(basename "$d") $n bound to $b" \
                || { [ "$n" = "max96717" ] && warn "$(basename "$d") max96717 unbound (no camera on that link?)" \
                     || fail "$(basename "$d") $n has no driver (dmesg | grep $(basename "$d"))"; } ;;
    esac
done
i2cdetect -l 2>/dev/null | grep -q -- "-atr-" && pass "I2C ATR buses: $(i2cdetect -l | grep -c -- '-atr-')" \
    || fail "no ATR buses: deserializer not probed"

echo "== 5. Media graph"
if ! command -v media-ctl >/dev/null; then warn "media-ctl missing: sudo apt install v4l-utils"; else
    MC=$(media-ctl -p 2>/dev/null)
    vids=$(echo "$MC" | grep -o '"vi-output, [^"]*"' | sort -u)
    [ -z "$vids" ] && fail "no vi-output entity: VI graph not complete (sensor missing?)"
    echo "$vids" | grep -q "des_ch" && fail "video node named after des_ch_N: VI walk stops at the deserializer (pad order)"
    [ -n "$vids" ] && ! echo "$vids" | grep -q "des_ch" && pass "video nodes: $(echo $vids | tr -d '"')"
    # sensor entities (subtype Sensor), whatever their naming scheme
    SENS=$(echo "$MC" | awk '/^- entity/{n=$0; sub(/^- entity [0-9]+: /,"",n); sub(/ \([0-9]+ pads?.*$/,"",n)} /subtype Sensor/{print n}')
    echo "       sensors: $(echo $SENS)"
    echo "$SENS" | grep -q "^cam_" && pass "sensors named by DT label (tegracam label patch active)" \
        || warn "sensors named by I2C bus: devname must match bus numbers (install the label patch)"
    for dn in /proc/device-tree/tegra-camera-platform/modules/module*/drivernode0/devname; do
        [ -e "$dn" ] || continue
        v=$(tr -d '\0' < "$dn"); m=$(basename "$(dirname "$(dirname "$dn")")")
        if echo "$SENS" | grep -qx "$v"; then pass "$m devname '$v' matches a sensor (Argus can find it)"
        else warn "$m devname '$v' has no sensor (not connected, or bus number differs)"; fi
    done
    for b in /proc/device-tree/tegra-camera-platform/modules/module*/badge; do
        [ -e "$b" ] || continue
        v=$(tr -d '\0' < "$b")
        case "$v" in *_RBP194) pass "badge $v (IMX219 ISP tuning)";;
                     *) warn "badge $v: no known ISP tuning -> poor image quality";; esac
    done
fi

echo "== 6. Argus"
systemctl is-active --quiet nvargus-daemon && pass "nvargus-daemon running" \
    || fail "nvargus-daemon not running: sudo systemctl restart nvargus-daemon"

echo
[ "$FAILED" = 0 ] && echo "No FAIL. Next: triple.sh, then gmsl_diag.sh or an Argus test." \
                  || echo "Fix the first FAIL above, then run this again."
