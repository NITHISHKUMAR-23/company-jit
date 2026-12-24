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
| `overlay/...-quad-cam1.dts` / `.dtbo` | Overlay for the **CAM1 / J21** connector (in use) | `/boot/` + `OVERLAYS` line in `extlinux.conf` |
| `overlay/...-quad.dts` / `.dtbo` | Same overlay for the CAM0 connector | Only if you move to CAM0 |
| `scripts/triple.sh` | Sets RAW10 on the SerDes pads before streaming | `~/CSI-Camera/` |
| `scripts/imx219_stock_modes.py` | Merges NVIDIA's 5 stock IMX219 modes into the overlay | Run once on the Jetson (Step 3) |
| `scripts/gmsl_diag.sh` | Status of every stage while streaming | Any folder, next to `triple.sh` |
| `scripts/check_base_dtb.sh` | Checks the base DTB, test-applies the overlay | Run before installing an overlay |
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
