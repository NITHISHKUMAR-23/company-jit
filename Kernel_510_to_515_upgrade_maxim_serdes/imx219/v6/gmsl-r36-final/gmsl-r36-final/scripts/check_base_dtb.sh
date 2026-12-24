#!/bin/sh
# Verify that an R36 base DTB has everything the GMSL overlay expects,
# then test-apply the overlay. Run on the Jetson or on the host.
#   sh check_base_dtb.sh [base.dtb] [overlay.dtbo]
BASE=${1:-/boot/dtb/kernel_tegra234-p3768-0000+p3767-0005-nv-super.dtb}
DTBO=${2:-tegra234-p3767-camera-p3768-gmsl-max96724-imx219-quad.dtbo}
ok=1

echo "== base: $BASE"
echo "compatible: $(fdtget "$BASE" / compatible)"

echo "== labels the overlay references (__symbols__)"
for s in cam_i2c gpio_aon; do
	p=$(fdtget "$BASE" /__symbols__ "$s" 2>/dev/null)
	if [ -n "$p" ]; then echo "  OK  $s -> $p"; else echo "  !!  $s missing"; ok=0; fi
done

echo "== nodes the overlay extends"
for p in /bus@0/host1x@13e00000/nvcsi@15a00000 /tegra-capture-vi; do
	if fdtget -l "$BASE" "$p" >/dev/null 2>&1; then echo "  OK  $p"; else echo "  !!  $p missing"; ok=0; fi
done

echo "== existing i2c-mux-gpio nodes (overlay adds/merges /cam_i2cmux)"
dtc -q -I dtb -O dts "$BASE" | grep -n -B2 'i2c-mux-gpio' || echo "  none (overlay will create /cam_i2cmux)"
if fdtget -l "$BASE" /cam_i2cmux >/dev/null 2>&1; then
	echo "  /cam_i2cmux exists at root: overlay merges into it (expected)"
fi

echo "== test-apply"
if fdtoverlay -i "$BASE" -o /tmp/gmsl-merged.dtb "$DTBO"; then
	echo "  OK  applied -> /tmp/gmsl-merged.dtb"
	for b in 0 1; do
		c=$(fdtget /tmp/gmsl-merged.dtb /cam_i2cmux/i2c@$b/gmsl-deserializer@27 compatible 2>/dev/null) &&
			echo "  deserializer: $c on cam_i2cmux/i2c@$b ($( [ $b = 0 ] && echo CAM0 || echo CAM1 ))"
	done
else
	echo "  !!  fdtoverlay failed"; ok=0
fi

[ $ok = 1 ] && echo "RESULT: base DTB is compatible with the overlay" || echo "RESULT: fix the items marked !! (send this output)"
