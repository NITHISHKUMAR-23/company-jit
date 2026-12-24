# GMSL2 (MAX96724 + MAX96717 + IMX219) on Jetson Orin Nano, L4T R36.5.0

drivers/maxim-gmsl-r36/   Maxim SerDes + I2C ATR driver sources (build on the Jetson)
overlay/                  Device-tree overlays: -quad-cam1 = CAM1/J21 (in use), -quad = CAM0
overlay/gmsl-max96724-imx219-1cam-cam1.dtsi  Commented single-camera device tree (reference + usable)
overlay/...-1cam-cam1.dts/.dtbo              Wrapper for the single-camera .dtsi (link A only)
scripts/triple.sh         Sets RAW10 format on SerDes pads before streaming (CAMS="0 1 2 3")
scripts/imx219_stock_modes.py  Merges NVIDIA's 5 stock IMX219 modes into the overlay
scripts/patch_tegracam_label.py  Patches NVIDIA tegracam_v4l2.c: sensors named by DT label (cam_<link>)
scripts/devname_to_label.py     Sets overlay devname = cam_<link> (needs the label patch)
scripts/transport_10bit.py      Converts an overlay to 10-bit RAW10 without embedded data (3 and 6 Gbps)
scripts/gmsl_check.sh     Health check without streaming: modules, overlay, I2C, media graph, Argus
scripts/gmsl_diag.sh      Per-stage status while streaming, per link: LINK=2 ./gmsl_diag.sh
scripts/check_base_dtb.sh Checks a base DTB and test-applies the overlay
scripts/add_maxim_to_nv_makefile.sh  Optional: hook the drivers into NVIDIA's nvbuild.sh flow
patches/                  Diff of all Maxim driver changes vs. the original R35.3.1 sources

Shipped overlays have one 1920x1080 mode per camera. For the same modes as a
direct-connected IMX219 (5 modes), run imx219_stock_modes.py on the Jetson
together with NVIDIA's stock imx219_mode_tbls.h (see the bring-up guide, Steps 2-3).

Shipped overlays use devname = "cam_<link>". They require tegra-camera.ko built with
scripts/patch_tegracam_label.py (stable names whatever cameras are connected).
