# GMSL2 Camera Bring-up on Jetson Orin Nano: Porting from L4T R35.3.1 to R36.5.0

Oct 13, 2026 · @JIAI05

## Overview

The Analog Devices GMSL2 camera stack from L4T R35.3.1 now runs on Jetson Linux R36.5.0 (kernel 5.15.185-tegra) on a Jetson Orin Nano developer kit. Argus streams 1080p30 from an IMX219 over GMSL, with the same sensor modes as a directly connected IMX219.

The video path, from camera to application:

1. **IMX219 sensor** (I2C 0x10, RAW10, 2 CSI lanes) on the camera module.
2. **MAX96717 serializer** (power-up address 0x40) packs the CSI stream onto the GMSL2 link.
3. **MAX96724 deserializer** (I2C 0x27 on CAM I2C mux channel 1) receives up to 4 links and outputs one CSI stream on its PHY1: 2 lanes at 2.5 Gbps each, virtual channels 0–3.
4. **NVCSI** on the Jetson's second camera connector (CAM1 / J21): `serial_c`, port-index 2.
5. **VI**, then **Argus/ISP** or raw V4L2 on `/dev/video0` and up.

I2C to the sensor passes through two address translators: the deserializer maps each serializer to an alias (0x41–0x44), and each serializer maps its sensor to its own alias (0x37–0x3A).

Work through the steps in order. Steps marked **PC** run on the build machine (`jasminpoc@linuxserver`), steps marked **Jetson** on the board (`ji@ji-desktop`). The final files are listed in [Final files](#final-files).

## What changed from R35.3.1, and why

R35 used kernel 5.10 plus Analog Devices patches inside NVIDIA's camera framework. R36 uses kernel 5.15, builds third-party drivers out of tree, and has NVIDIA's stock camera framework. Each row below was a separate failure found during bring-up.

| # | Symptom on R36 | Root cause | Fix |
| --- | --- | --- | --- |
| 1 | Drivers don't compile | `#define v4l2_subdev_state v4l2_subdev_pad_config` shim is wrong on 5.15 | Kernel-version guards in `max_serdes.h` |
| 2 | No `i2c-atr` in kernel | I2C ATR is mainline only from Linux 6.6 | Backport of the v6.6 `i2c-atr` built as its own module |
| 3 | Modules rejected (`disagrees about version of symbol`) | Built against a 5.15.199 tree, board runs 5.15.185 | Build natively on the Jetson against its own headers |
| 4 | MAX9296A never finds a serializer | Rate-retry loop skipped all attempts when `.versions` is unset | Direct single attempt for chips without rate switching |
| 5 | Memory corruption on unbind | `max_ser` detach wrote one entry past the translation table | Bounds fix |
| 6 | IMX219 probe fails, error -75 | Stock `sensor_common.c` reads the parent bus `reg` cell 1; ATR child bus has 1 cell | Overlay: `reg = <0x00 0x3180000>` + `clock-frequency` on each serializer sensor bus |
| 7 | IMX219 I2C fails, `client 0x37 not mapped` | Deserializer ATR rejects the serializer's downstream alias | `I2C_ATR_F_PASSTHROUGH`, enabled on the deserializer ATR |
| 8 | \~10 s boot delay with cameras missing | Serializer probes retried unmapped links | Fail fast on `-ENXIO` behind an ATR |
| 9 | Sensor stays at 3280x2464, no stream | R36 driver had 5 modes, DT had 1 | Driver and DT mode lists aligned (now 5 + 5, see Step 2) |
| 10 | Sensor never started, `vi-output, des_ch_0` | NVIDIA VI walk assumes sink pad first; SerDes drivers were source first (ADI patched `channel.c` on R35 instead) | Sink = pad 0, source = pad 1 in drivers; DT `port@0`/`port@1` swapped to match |
| 11 | Argus `No cameras available` | `devname = "cam_0"`, sensor registers as `imx219 15-0010` | `devname` set to the real subdevice names |
| 12 | Frame starts, never ends | NVCSI timed for sensor rate (912 Mbps), deserializer sends 2.5 Gbps | `serdes_pix_clk_hz = "500000000"` (stock equivalent of ADI's `serdes_link_freq`) |
| 13 | Poor image quality | Badge `..._camera0` has no ISP tuning | Badge `..._RBP194` = NVIDIA's IMX219 tuning |
| 14 | Softer than direct connect | Only a 1080p crop mode available | NVIDIA's 5 stock modes, full-sensor readout possible |

Two smaller driver changes: `media-ctl` now shows real sizes on SerDes pads instead of `0x0`, and a TRY format no longer changes hardware state.

## Final files

Everything ships in one archive, `gmsl-r36-final.tar.gz`. Unpack it on the Jetson with `tar xzf gmsl-r36-final.tar.gz`; it creates `gmsl-r36-final/`.

| Path in archive | Purpose | Goes to |
| --- | --- | --- |
| `drivers/maxim-gmsl-r36/` | Maxim SerDes drivers + `i2c-atr` backport (source) | Built on the Jetson → `/lib/modules/5.15.185-tegra/updates/maxim-gmsl/` |
| `overlay/...-quad-cam1.dts` / `.dtbo` | Overlay for the **CAM1 / J21** connector, 4 links (in use) | `/boot/` + `OVERLAYS` line in `extlinux.conf` |
| `overlay/...-quad.dts` / `.dtbo` | Same overlay for the CAM0 connector | Only if you move to CAM0 |
| `overlay/gmsl-max96724-imx219-1cam-cam1.dtsi` | Commented single-camera device tree (link A); the reference for [Creating the device tree](#creating-the-device-tree-dtsi) | Included by the `-1cam-cam1.dts` |
| `overlay/...-1cam-cam1.dts` / `.dtbo` | Wrapper for the `.dtsi`; one camera, faster boot | `/boot/`, instead of the 4-link overlay |
| `scripts/triple.sh` | Sets RAW10 on the SerDes pads before streaming | `~/CSI-Camera/` |
| `scripts/imx219_stock_modes.py` | Merges NVIDIA's 5 stock IMX219 modes into an overlay or `.dtsi` | Run once on the Jetson (Step 3) |
| `scripts/gmsl_check.sh` | Health check without streaming, PASS/WARN/FAIL per layer | Debugging, any time |
| `scripts/gmsl_diag.sh` | Status of every stage while streaming | Debugging, next to `triple.sh` |
| `scripts/check_base_dtb.sh` | Checks the base DTB, test-applies an overlay | Before installing an overlay |
| `scripts/add_maxim_to_nv_makefile.sh` | Optional: builds the drivers inside `nvbuild.sh` | PC `kernel_out/Makefile` |
| `patches/maxim-drivers-r35.3.1-to-r36.5.0.diff` | All driver changes against the original R35 sources (6 files) | Reference / version control |

The shipped overlays contain one 1920x1080 mode per camera, with fixes 6, 10, 11, 12 and 13 from the table above. The 5-mode version is generated on the Jetson in Step 3, because its timing values come from NVIDIA's stock IMX219 overlay already in `/boot`.

One file is not in the archive: `nv_imx219.ko`. It comes from NVIDIA's `nvidia-oot` tree on the PC (Step 2).

## Prerequisites

Two machines are involved. Kernel versions must match exactly, or modules are rejected.

|  | PC (build machine) | Jetson |
| --- | --- | --- |
| Host | `jasminpoc@linuxserver` | `ji@ji-desktop` (172.21.10.52) |
| BSP | `~/testing_jetson_gmsl/Linux_for_Tegra` (R36.5.0) | Jetson Linux R36.5.0, flashed |
| Kernel | `source/kernel_out/kernel/kernel-jammy-src` | `5.15.185-tegra` |
| Toolchain | `~/testing_jetson_gmsl/aarch64--glibc--stable-2022.08-1` | native gcc |
| Used for | `nv_imx219.ko` (Step 2) | Maxim drivers, overlay, testing |

On the Jetson, install the tools once:

```
sudo apt install nvidia-l4t-kernel-headers device-tree-compiler i2c-tools v4l-utils
ls /lib/modules/$(uname -r)/build        # must exist
```

On the PC, check the kernel tree version before any NVIDIA module build. It must print `5.15.185-tegra`:

```
cd ~/testing_jetson_gmsl/Linux_for_Tegra/source
make -s -C kernel_out/kernel/kernel-jammy-src ARCH=arm64 kernelrelease
```

If it prints anything else (an earlier build produced `5.15.199`), fix the PC tree first. Modules from a different version fail with `disagrees about version of symbol module_layout`.

In every PC terminal used for building, set:

```
export CROSS_COMPILE=$HOME/testing_jetson_gmsl/aarch64--glibc--stable-2022.08-1/bin/aarch64-buildroot-linux-gnu-
export KERNEL_HEADERS=$PWD/kernel_out/kernel/kernel-jammy-src
```

Before you start, check that the Jetson's root filesystem is healthy: `mount | grep " / "` must show `rw`. An `EXT4-fs error ... aborted journal` in `dmesg` means files you copy will not be saved; repair the SD card with `e2fsck` first.

## Step 1: Build and install the Maxim drivers (Jetson)

Build on the Jetson itself, against its own headers. This guarantees the modules match the running kernel.

```
cd ~ && rm -rf gmsl-r36-final
tar xzf gmsl-r36-final.tar.gz
cd gmsl-r36-final/drivers/maxim-gmsl-r36
make KERNEL_SRC=/lib/modules/$(uname -r)/build
```

Always start from a freshly unpacked folder (`rm -rf` first). Unpacking over an old build can leave stale `.o` files that `make` won't rebuild, which mixes old and new code in one module.

Check the result before installing:

```
ls *.ko                                          # i2c-atr, max9296a, max96717, max96724, max_serdes_all
modinfo -F vermagic max96724.ko                  # 5.15.185-tegra SMP preempt mod_unload modversions aarch64
strings max96717.ko | grep -c "No serializer mapped"    # 1
```

Install:

```
sudo mkdir -p /lib/modules/$(uname -r)/updates/maxim-gmsl
sudo cp *.ko /lib/modules/$(uname -r)/updates/maxim-gmsl/
sudo depmod -a
```

`depmod` resolves the load order automatically: `i2c-atr`, then `max_serdes_all`, then the chip drivers. Don't reboot yet; finish Steps 2 and 3 first.

## Step 2: Sensor driver with NVIDIA's full mode table (PC, then Jetson)

`nv_imx219` must have exactly the same list of modes, in the same order, as the device tree. NVIDIA's camera framework pairs driver mode N with DT `modeN` by index. A mismatch means the sensor never starts streaming.

| Choice | Driver mode table | DT modes | Result |
| --- | --- | --- | --- |
| **Recommended** | NVIDIA stock R36 (5 modes) | 5 stock modes (Step 3) | Same as a direct-connected IMX219 |
| R35-compatible | ADI R35 (1920x1080 only, others `#if 0`) | 1 mode (shipped overlay as is) | Works, 1080p crop only |

For the recommended setup, restore the stock table and rebuild on the PC:

```
cd ~/testing_jetson_gmsl/Linux_for_Tegra/source
OOT=kernel_out/nvidia-oot/drivers/media/i2c
ls $OOT/imx219_mode_tbls.h.r36-orig && cp $OOT/imx219_mode_tbls.h.r36-orig $OOT/imx219_mode_tbls.h
./nvbuild.sh -m -o $PWD/kernel_out
modinfo -F vermagic $OOT/nv_imx219.ko       # must start with 5.15.185-tegra
scp $OOT/nv_imx219.ko ji@172.21.10.52:/tmp/
```

If `imx219_mode_tbls.h.r36-orig` doesn't exist, the file was never changed and is already the stock version.

Install on the Jetson, keeping the original as a backup:

```
P=$(modinfo -n nv_imx219)
sudo cp -n $P $P.r36-orig
sudo cp /tmp/nv_imx219.ko $P
sudo depmod -a
```

For the R35-compatible setup instead, copy `imx219_mode_tbls.h` from the R35.3.1 tree (`.../R35.3.1/Linux_for_Tegra/sources/kernel/nvidia/drivers/media/i2c/`) into `$OOT` and use the shipped overlay without Step 3's merge.

## Step 3: Device-tree overlay (Jetson)

The overlay describes the deserializer, serializers, sensors, NVCSI and VI for the CAM1 connector. The base DTB stays NVIDIA's `kernel_tegra234-p3768-0000+p3767-0005-nv-super.dtb`.

**3a. Merge NVIDIA's 5 stock modes** (recommended setup only; skip for R35-compatible):

```
cd ~/gmsl-r36-final
F=tegra234-p3767-camera-p3768-gmsl-max96724-imx219-quad-cam1
dtc -I dtb -O dts /boot/tegra234-p3767-camera-p3768-imx219-A.dtbo -o /tmp/stock-imx219.dts 2>/dev/null
python3 scripts/imx219_stock_modes.py overlay/$F.dts /tmp/stock-imx219.dts overlay/$F.dts
```

Expected output: `4 sensor(s) updated with 5 stock modes: mode0 3280x2464, mode1 3280x1848, mode2 1920x1080, mode3 1640x1232, mode4 1280x720`.

The script takes resolution, timing, exposure and gain from NVIDIA's file. It keeps each camera's GMSL link values: `vc_id` (0–3), `tegra_sinterface = "serial_c"`, `lane_polarity = "0"`, `discontinuous_clk = "no"` and `serdes_pix_clk_hz`. Check:

```
grep -c "mode[0-9] {" overlay/$F.dts                      # 20
grep -o 'vc_id = "[0-3]"' overlay/$F.dts | sort | uniq -c  # 5 x each of 0,1,2,3
grep -c 'serdes_pix_clk_hz = "500000000"' overlay/$F.dts   # 20
```

**3b. Compile and check against the base DTB:**

```
dtc -q -@ -I dts -O dtb -o overlay/$F.dtbo overlay/$F.dts
sh scripts/check_base_dtb.sh /boot/dtb/kernel_tegra234-p3768-0000+p3767-0005-nv-super.dtb overlay/$F.dtbo
```

The last line must read `RESULT: base DTB is compatible with the overlay`, with `deserializer: maxim,max96724 on cam_i2cmux/i2c@1 (CAM1)`.

**3c. Install and enable:**

```
sudo cp overlay/$F.dtbo /boot/
grep -n "FDT\|OVERLAYS" /boot/extlinux/extlinux.conf
```

Under `LABEL primary`, the two lines must be:

```
      FDT /boot/dtb/kernel_tegra234-p3768-0000+p3767-0005-nv-super.dtb
      OVERLAYS /boot/tegra234-p3767-camera-p3768-gmsl-max96724-imx219-quad-cam1.dtbo
```

Only one GMSL overlay may be listed: the CAM0 and CAM1 variants use the same deserializer address and NVCSI channels. Then:

```
cp scripts/triple.sh ~/CSI-Camera/triple.sh
sudo reboot
```

## Creating the device tree (.dtsi)

The overlay is seven building blocks wired together by `remote-endpoint` pairs. The fully commented reference is `overlay/gmsl-max96724-imx219-1cam-cam1.dtsi`: one camera on link A, verified property by property against the working 4-camera overlay. The 4-camera overlay repeats blocks 3–5 and 6–7 once per link.

Used on its own, the single-camera overlay also boots faster: no time is spent searching empty links B–D. With only link A described, the deserializer creates one ATR bus instead of four, so the sensor registers as `imx219 12-0010`; the `.dtsi` uses that `devname`.

**The building blocks**, from the Jetson outwards:

1. **I2C mux** `cam_i2cmux`: `mux-gpios = <&gpio_aon 19 0>` (AON GPIO CC.03) switches CAM I2C (`&cam_i2c`, i2c@3180000) between `i2c@0` (CAM0) and `i2c@1` (CAM1).
2. **Deserializer** `gmsl-deserializer@27` under `i2c@1`:
   - `i2c-alias-pool = <0x41 0x42 0x43 0x44>`: one alias per serializer.
   - `phy@1`: the CSI output PHY wired to the connector.
   - `channel@N` (video, link N): `port@0` = sink from the serializer, `port@1` = source to NVCSI with `clock-lanes`, `data-lanes`, `link-frequencies`.
   - `channel@4+N` (embedded data of link N): `maxim,embedded-data`, `port@0` only.
   - `i2c-atr { i2c@N }`: one I2C bus per GMSL link.
3. **Serializer** `gmsl-serializer@40` in `i2c-atr/i2c@N`:
   - `gpio-controller`: its MFP pins drive the sensor reset.
   - `i2c-alias-pool`: the sensor's alias, unique per link.
   - `pipe@0`: `maxim,stream-id = <N>`, RAW10 carried as 16 bit (`soft-bpp 10`, `bpp 16`, `dbl8`).
   - `channel@0` (video, `port@0` sink from sensor, `port@1` source to deserializer), `channel@1` (embedded data).
4. **Sensor bus** `i2c-atr/i2c@0` under the serializer: `reg = <0 0x3180000>` and `clock-frequency = <100000>`. Cell 1 is what NVIDIA's `sensor_common.c` needs.
5. **Sensor** `imx219@10`: `compatible = "sony,imx219"`, `reset-gpios = <&serN 0 0>` (MFP0), the `modeN` nodes, and one `port@0` endpoint with `port-index`, `data-lanes`, `clock-lanes`.
6. **VI and NVCSI**: `tegra-capture-vi/ports/port@N` (`vc-id`, `port-index`) and `nvcsi@15a00000/channel@N`; `num-channels` = number of cameras.
7. **Argus module** `tegra-camera-platform/modules/moduleN`: `badge`, `position`, `devname`, `proc-device-tree`.

**Mode properties.** Each `modeN` mixes two kinds of values. Link values describe the GMSL path and must be the same in every mode. Sensor values come from NVIDIA's stock IMX219 overlay.

| Property | Value (CAM1) | Kind | Why |
| --- | --- | --- | --- |
| `tegra_sinterface` | `serial_c` | link | NVCSI brick of the connector |
| `vc_id` | `N` for link N | link | VI selects the stream by virtual channel |
| `num_lanes` | `2` | link | deserializer output lanes |
| `discontinuous_clk` | `no` | link | MAX96724 clock lane is continuous |
| `lane_polarity` | `0` | link | board routing of CAM1 |
| `serdes_pix_clk_hz` | `500000000` | link | NVCSI timing for 2.5 Gbps/lane |
| `active_w/h`, `line_length`, `pix_clk_hz`, framerate, exposure, gain | from NVIDIA | sensor | must match the driver's mode table, same order |
| `embedded_metadata_height` | `2` | sensor | IMX219 metadata lines |

The `serdes_pix_clk_hz` value follows from the deserializer's output:

```latex
\text{serdes\_pix\_clk\_hz} = \frac{2 \times \text{link-frequency} \times \text{lanes}}{\text{bits per pixel}} = \frac{2 \times 1.25\,\text{GHz} \times 2}{10} = 500\,\text{MHz}
```

**Per-link values** when adding links B–D (the 4-camera overlay already has them):

| Value | Link A | Link B | Link C | Link D |
| --- | --- | --- | --- | --- |
| Deserializer ATR bus | `i2c@0` | `i2c@1` | `i2c@2` | `i2c@3` |
| Sensor alias (`i2c-alias-pool` on serializer) | `0x37` | `0x38` | `0x39` | `0x3a` |
| `pipe@0` `maxim,stream-id` | 0 | 1 | 2 | 3 |
| Deserializer channels (video, embedded) | 0, 4 | 1, 5 | 2, 6 | 3, 7 |
| `vc_id` / VI `vc-id` | 0 | 1 | 2 | 3 |
| VI port / NVCSI channel | 0 | 1 | 2 | 3 |
| `devname` (all cameras connected) | `imx219 15-0010` | `imx219 16-0010` | `imx219 17-0010` | `imx219 18-0010` |
| `position` | `topleft` | `topright` | `bottomleft` | `bottomright` |

**CAM0 instead of CAM1** changes four values: mux `i2c@0`, `tegra_sinterface = "serial_b"`, `port-index = <1>` (sensor, NVCSI and VI endpoints), and `lane_polarity = "6"`.

**Build the single-camera overlay** (on the Jetson):

```
cd ~/gmsl-r36-final/overlay
N=tegra234-p3767-camera-p3768-gmsl-max96724-imx219-1cam-cam1
# optional: NVIDIA's 5 modes (edits the .dtsi in place; needs the stock imx219_mode_tbls.h)
python3 ../scripts/imx219_stock_modes.py gmsl-max96724-imx219-1cam-cam1.dtsi /tmp/stock-imx219.dts gmsl-max96724-imx219-1cam-cam1.dtsi
dtc -@ -I dts -O dtb -o $N.dtbo $N.dts
sh ../scripts/check_base_dtb.sh /boot/dtb/kernel_tegra234-p3768-0000+p3767-0005-nv-super.dtb $N.dtbo
```

The `.dts` pulls in the `.dtsi` with dtc's own `/include/`, so no C preprocessor is needed. Install it like Step 3c, with the `-1cam-cam1.dtbo` name in `OVERLAYS`.

**Adapting to another sensor** (for example a different Sony part on the same SerDes):

1. Confirm its R36 driver and `compatible` string, and the order of its built-in mode table.
2. Copy the `modeN` nodes from the sensor's direct-connect overlay in `/boot` (decompile with `dtc -I dtb -O dts`). `imx219_stock_modes.py` matches `imx219` by name; change its two `imx219` patterns for another sensor.
3. In every mode, set the link values from the table above and recompute `serdes_pix_clk_hz` with the sensor's bit depth.
4. Match the serializer `pipe@0` `maxim,soft-bpp` to the sensor's bit depth, and the media-bus code in `triple.sh` (for example `SRGGB12_1X12` for RAW12).
5. Use the sensor's own ISP tuning part number in `badge`, or the vendor's `.isp` file in `/var/nvidia/nvcam/settings/`.
6. Wire reset or power-down to a serializer MFP with `reset-gpios = <&serN pin 0>`.
7. Verify with `gmsl_check.sh` and `gmsl_diag.sh` (next section).

## Step 4: Verify after reboot (Jetson)

Check from the bottom of the stack up. Each check names what a pass looks like.

```
# Overlay active (two-cell reg on the sensor bus)
xxd -p /proc/device-tree/cam_i2cmux/i2c@1/gmsl-deserializer@27/i2c-atr/i2c@0/gmsl-serializer@40/i2c-atr/i2c@0/reg
#   0000000003180000

# Modules loaded
lsmod | grep -E "max96|max_serdes|i2c_atr|nv_imx219"

# Probe log
sudo dmesg | grep -iE "No serializer mapped|imx219|tegra-capture"
#   one "No serializer mapped" per empty link, "imx219 15-0010 bound"

# Media graph
media-ctl -p | grep -E "entity|pad[01]|<-|->"
```

In `media-ctl -p`, a correct graph for camera 0 has:

| Entity | Must show |
| --- | --- |
| `vi-output, imx219 15-0010` | the video node `/dev/video0`; its name proves the VI walk reaches the sensor |
| `des_ch_0` | `pad0: Sink` ← `ser_0_ch_0`, `pad1: Source` → NVCSI, both `[ENABLED]` |
| `ser_0_ch_0` | `pad0: Sink` ← `imx219 15-0010`, `pad1: Source` → `des_ch_0` |
| `imx219 15-0010` | `3280x2464@1/21` (5-mode setup) or `1920x1080@1/30` (R35-compatible) |

Unconnected links show `des_ch_1..3` with `0 link`; that's expected.

For a full per-stage check while streaming, run `~/gmsl-r36-final/scripts/gmsl_diag.sh`. It finishes in about 10 seconds and saves `/tmp/gmsl_diag.txt`. A healthy result:

| Stage | Value | Healthy |
| --- | --- | --- |
| Sensor | `mode_select` | `0x01` |
| Sensor | frame count, 1 s apart | rises by \~30 (1080p) or \~21 (full res) |
| Sensor | CSI lanes `0x0114` | `0x01` (2 lanes) |
| Serializer | `pclkdet` / `phy_clk_cnt` | `1` / non-zero |
| Deserializer | `video_lock` (pipe 0) | `1` |
| Deserializer | `csi2_pkt_cnt` (PHY 1) | non-zero |

## Step 5: Capture and view (Jetson)

Run `triple.sh` once after every boot, before the first stream. It sets RAW10 (data type 0x2B) on the serializer and deserializer; the size it sets is informational only. The sensor's actual mode is chosen by Argus or the VI.

```
~/CSI-Camera/triple.sh                         # camera 0 only
CAMS="0 1 2 3" ~/CSI-Camera/triple.sh          # when four cameras are connected
```

**Quick Argus test** — must list the sensor modes and end with `Got EOS`:

```
gst-launch-1.0 nvarguscamerasrc sensor-id=0 num-buffers=60 \
  ! 'video/x-raw(memory:NVMM),width=1920,height=1080,framerate=30/1' ! fakesink
```

A `CANCELLED ... Argus Correctable Error Status` after `Got EOS` is normal teardown, not a failure.

**Best quality, same as direct connect** — read the full sensor and scale down:

```
export DISPLAY=:0
gst-launch-1.0 nvarguscamerasrc sensor-id=0 sensor-mode=0 \
  ! 'video/x-raw(memory:NVMM),width=3280,height=2464,framerate=21/1' \
  ! nvvidconv ! 'video/x-raw,width=1920,height=1080' ! xvimagesink
```

**Save a frame** (the last one has settled auto-exposure):

```
gst-launch-1.0 nvarguscamerasrc sensor-id=0 num-buffers=30 \
  ! 'video/x-raw(memory:NVMM),width=1920,height=1080,framerate=30/1' \
  ! nvjpegenc ! multifilesink location=/tmp/cam0_%02d.jpg
```

**Sensor modes** (5-mode setup) for `sensor-mode=`:

| Mode | Resolution | fps | Notes |
| --- | --- | --- | --- |
| 0 | 3280x2464 | 21 | Full sensor, best detail |
| 1 | 3280x1848 | 28 | Full width, 16:9 |
| 2 | 1920x1080 | 30 | Centre crop, narrower view |
| 3 | 1640x1232 | 30 | 2x2 binned, full view, low noise |
| 4 | 1280x720 | 60 | High frame rate |

**ISP tuning options** on `nvarguscamerasrc` (each 0–1 strength): `tnr-mode=2 tnr-strength=0.5` for temporal noise reduction, `ee-mode=2 ee-strength=0.5` for edge enhancement. Add them to the pipeline string in `simple_camera.py` the same way.

Over SSH, OpenCV windows need `export DISPLAY=:0` and a desktop session on the Jetson's monitor.

## Adding cameras 2–4

No rebuild is needed: the overlay already describes all four links. Connect the cameras to GMSL links B–D, then reboot.

1. Check the sensor names. Argus matches each module's `devname` against them:

   ```
   media-ctl -p | grep -o "imx219 [0-9]*-0010" | sort -u
   ```
2. The overlay expects `imx219 15-0010` to `imx219 18-0010` for links A–D. Bus numbers follow probe order, so with a link missing the numbers can shift. If a name differs, edit that module's `devname` in the `.dts`, recompile with `dtc`, copy to `/boot` and reboot.
3. Run `CAMS="0 1 2 3" ~/CSI-Camera/triple.sh` before streaming.
4. Use `sensor-id=0..3` in Argus and in `run_demo.sh`.

**Bandwidth.** All four cameras share the deserializer's PHY1 output: 2 lanes × 2.5 Gbps = 5 Gbps. Pick modes so the total stays below that, with margin:

| Mode | Data per camera | Cameras at once |
| --- | --- | --- |
| 0 · 3280x2464 @ 21 | 1.70 Gbps | up to 2 |
| 1 · 3280x1848 @ 28 | 1.70 Gbps | up to 2 |
| 2 · 1920x1080 @ 30 | 0.62 Gbps | 4 |
| 3 · 1640x1232 @ 30 | 0.61 Gbps | 4 (recommended for 4 cameras: full view) |
| 4 · 1280x720 @ 60 | 0.55 Gbps | 4 |

Values are RAW10 pixel data (width × height × 10 bits × fps), without blanking or embedded-data lines.

## Debugging guide

Debug from the bottom up. Each layer depends on the one below it, so the first layer that fails is where the problem is; everything above it fails as a consequence.

| # | Layer | Check | Pass |
| --- | --- | --- | --- |
| 1 | System | `mount \| grep " / "`, `uname -r` | `rw`, `5.15.185-tegra` |
| 2 | Modules | `gmsl_check.sh` section 2 | vermagic matches, all loaded |
| 3 | Device tree | `gmsl_check.sh` section 3 | 2-cell `reg`, `serdes_pix_clk_hz`, port order |
| 4 | I2C / ATR | `i2cdetect -l`, `i2cdetect -y -r 10` | `-atr-` buses exist, `0x27` = `UU` |
| 5 | Driver binding | `gmsl_check.sh` section 4 | `max96724`, `max96717`, `imx219` bound |
| 6 | Media graph | `media-ctl -p` | `vi-output, imx219 ...`, all links `[ENABLED]` |
| 7 | Sensor streams | `gmsl_diag.sh` | `mode_select 0x01`, frame count rising |
| 8 | Serializer input | `gmsl_diag.sh` | `pclkdet: 1`, `phy_clk_cnt` > 0 |
| 9 | GMSL link | `gmsl_diag.sh` | `video_lock: 1` on the camera's pipe |
| 10 | Deserializer CSI out | `gmsl_diag.sh` | `csi2_pkt_cnt` > 0 on PHY1 |
| 11 | NVCSI / VI | `v4l2-ctl --stream-mmap`, RTCPU trace | frames, no `uncorr_err` |
| 12 | Argus / ISP | `gst-launch-1.0 nvarguscamerasrc ...`, journal | `Got EOS`, no `findDevice` error |

**Two scripts cover layers 1–10.** `sudo ~/gmsl-r36-final/scripts/gmsl_check.sh` runs layers 1–6 without streaming and prints PASS/WARN/FAIL with a hint per line. `~/gmsl-r36-final/scripts/gmsl_diag.sh` streams for a few seconds and reports layers 7–10. It finds the sensor bus and subdevices itself, so it works with the single-camera and the 4-camera overlay.

**Kernel log.** The Maxim drivers print every register access. Filter those lines out, or keep only one chip:

```
sudo dmesg | grep -vE ": (read|write|update) [-0-9]+ 0x"      # everything except register traffic
sudo dmesg | grep "max96724 10-0027: "                        # deserializer only, in order
sudo dmesg | grep -iE "disagrees|Unknown symbol|exec format"   # module loading problems
```

**I2C and the address translators.** On the CAM I2C mux bus (bus 10 for CAM1), `UU` means a driver owns the address; a plain number means a device answers but no driver is bound. The ATR child buses (11 and up) also show physical-bus devices: that is the deserializer's passthrough working.

| Read | Command | Expected |
| --- | --- | --- |
| Deserializer address register | `sudo i2ctransfer -f -y 10 w2@0x27 0x00 0x00 r1` | `0x4e` (0x27 << 1) |
| Serializer device ID | `sudo i2ctransfer -f -y 11 w2@0x40 0x00 0x0d r1` | `0xbf` (MAX96717) |
| IMX219 chip ID | `sudo i2ctransfer -f -y 15 w2@0x10 0x00 0x00 r2` | `0x02 0x19` |
| IMX219 streaming | `... w2@0x10 0x01 0x00 r1` | `0x01` while streaming |
| IMX219 frame counter | `... w2@0x10 0x00 0x18 r1` | rises at the frame rate |
| IMX219 output size | `... w2@0x10 0x01 0x6c r4` | e.g. `0x07 0x80 0x04 0x38` = 1920x1080 |
| IMX219 CSI lanes | `... w2@0x10 0x01 0x14 r1` | `0x01` = 2 lanes |
| Sensor reset (serializer MFP0) | `sudo i2ctransfer -f -y 11 w2@0x40 0x02 0xbe r1` | bit 4 (`0x10`) set = out of reset |

Use bus 12 instead of 15 for the sensor with the single-camera overlay. The `-f` flag is needed because the drivers own these addresses.

**Driver status dumps.** The SerDes drivers print their full state on request: links, address translations, pipes, remaps and live counters.

```
sudo v4l2-ctl -d $(media-ctl -e des_ch_0) --log-status
sudo v4l2-ctl -d $(media-ctl -e ser_0_ch_0) --log-status
sudo dmesg | tail -150
```

Run these while a stream is active; the counters are only meaningful then. Look at `video_lock`, `pclkdet`, `phy_pkt_cnt`, `csi_pkt_cnt` and `csi2_pkt_cnt`.

**Live device tree.** Check what the board actually booted, not what you think you installed:

```
dtc -I fs -O dts /proc/device-tree 2>/dev/null > /tmp/live.dts
grep -n "devname\|badge\|serdes_pix_clk_hz\|tegra_sinterface" /tmp/live.dts
```

**NVCSI/VI trace (RTCPU).** When frames time out but layers 1–10 pass, NVIDIA's capture firmware trace shows whether a start-of-frame arrived and which error fired:

```
sudo su
cd /sys/kernel/debug/tracing
echo 1 > tracing_on
echo 30720 > buffer_size_kb
echo 1 > events/tegra_rtcpu/enable
echo 1 > events/freertos/enable
echo 2 > /sys/kernel/debug/camrtc/log-level
echo > trace
# run the capture in another terminal, then:
cat trace | head -100
```

Look for `sof`/`eof` events (frames arriving) and `chansel` or `csimux` errors (malformed frames). No events at all means nothing reached NVCSI: go back to layer 10.

**Argus logs.** The journal shows why Argus rejects a camera. For more detail, run the daemon in the foreground with logging enabled:

```
sudo journalctl -u nvargus-daemon -n 60 --no-pager
sudo systemctl stop nvargus-daemon
sudo enableCamPclLogs=5 enableCamScfLogs=5 nvargus-daemon      # Ctrl+C when done
sudo systemctl start nvargus-daemon
```

`findDevice()` errors point at `devname`; `waitCsiFrameEnd` and `corr_err` point at CSI timing (`serdes_pix_clk_hz`, lane polarity); `Could not map module to ISP config` points at the badge.

**When asking for help,** collect `/tmp/gmsl_diag.txt`, the output of `gmsl_check.sh`, `media-ctl -p` and the filtered `dmesg` in one go. That combination has been enough to place every failure so far.

## Troubleshooting

Each row is a symptom seen during this bring-up, with where to look.

| Symptom | Meaning | Fix |
| --- | --- | --- |
| `disagrees about version of symbol module_layout`, `Exec format error` | Module built for another kernel | Rebuild against `5.15.185-tegra` (Step 1 native build) |
| `0x27` on the mux bus shows a number, not `UU`; no `i2c-11..14` | Deserializer driver not loaded | `lsmod`, `dmesg` for load errors; re-run `depmod -a` |
| `No serializer found on link N at any rate` | No camera or no GMSL lock on that link | Expected for empty links; check cable/power if a camera is connected |
| `Retry 0..9 waiting for serializer` for `12/13/14-0040` | Old `max96717.ko` / `max_serdes_all.ko` | Clean rebuild from a fresh folder |
| `i2c bus regbase unavailable`, probe error -75 | Old overlay without the two-cell `reg` | Check `reg` with `xxd` (Step 4); reinstall the overlay |
| `client 0x37 not mapped`, `error during i2c read probe (-6)` | ATR passthrough missing | Current `max_serdes_all.ko` + `i2c-atr.ko` |
| `unable to request reset_gpio (-16)` after a manual bind | Earlier probe kept the GPIO | Reboot; don't re-bind by hand |
| Video node named `vi-output, des_ch_0` | Old pad order (drivers or overlay) | Install drivers **and** overlay from this package together |
| `uncorr_err: request timed out` and `mode_select = 0x00` | Sensor never started | Mode lists mismatch (Step 2) or old pad order |
| Argus `No cameras available`, `findDevice()` in the journal | `devname` doesn't match the sensor name | Compare `media-ctl -p` with `devname` |
| Argus `INVALID_SETTINGS`, `waitCsiFrameEnd` | NVCSI timing wrong | `serdes_pix_clk_hz = "500000000"` in every mode |
| `NvPclHwGetModuleList: Could not map module to ISP config` | No ISP tuning | Badge `..._RBP194` |
| Frames arrive but CSI errors (`corr_err`, CRC/ECC) | Lane polarity or deskew | Try `lane_polarity = "6"`; report `dmesg` |
| `EXT4-fs error ... aborted journal` | SD card filesystem error, now read-only | Reboot, `e2fsck -f -y` from the PC, replace the card if it repeats |

The driver log is very verbose: every register access prints a `read`/`write`/`update` line. Filter it with `sudo dmesg | grep -vE ": (read|write|update) [-0-9]+ 0x"`.

Open issue: raw V4L2 capture (`v4l2-ctl --stream-mmap`, no ISP) still timed out in the last test while Argus works. If you need raw Bayer frames, the next test is `--set-ctrl bypass_mode=0,sensor_mode=2` with the 5-mode setup.

## Rollback and backups

Back up the working state once everything streams. Commit it to version control next to the R35.3.1 tree.

```
mkdir -p ~/gmsl-backup && cd ~/gmsl-backup
cp /boot/tegra234-p3767-camera-p3768-gmsl-max96724-imx219-quad-cam1.dtbo .
cp ~/gmsl-r36-final/overlay/*-quad-cam1.dts .
cp /lib/modules/$(uname -r)/updates/maxim-gmsl/*.ko .
cp $(modinfo -n nv_imx219) .
cp /boot/extlinux/extlinux.conf ~/CSI-Camera/triple.sh .
```

To undo each part:

| Undo | Command |
| --- | --- |
| Disable the camera overlay | Remove the `OVERLAYS` line from `/boot/extlinux/extlinux.conf`, reboot |
| Restore the stock IMX219 driver | `P=$(modinfo -n nv_imx219); sudo cp $P.r36-orig $P; sudo depmod -a` |
| Remove the Maxim drivers | `sudo rm -r /lib/modules/$(uname -r)/updates/maxim-gmsl; sudo depmod -a` |
| Back to 1-mode (R35-compatible) | Use the overlay as shipped (without Step 3a) + the R35 `imx219_mode_tbls.h` build of `nv_imx219.ko` |

Driver and overlay versions belong together. The pad order in `max_des.h` / `max_ser.h` (sink = 0) must match the overlay's `port@0` (towards the sensor). Mixing this package with R35-era overlays or drivers breaks the graph.

If a camera is ever needed with R35's exact names (`cam_0`, `nvcsi0..3`) instead of `imx219 15-0010`, the alternative is to port ADI's R35 commits to R36's `nvidia-oot` (`1a75b76ca`, `c6a6f96aa`, `f22fc7cab`, `9d5f63d9b`, `217b6dbb6`, `b2630ec49` and related) and keep the original pad order.
